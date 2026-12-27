#!/usr/bin/env python3
"""Render one notification variant using a built applet and a GPU Qt backend.

Run separately for image, text, actions, critical, and job. Requires PySide6,
Plasma QML modules and an OpenGL-capable offscreen platform.
Use --click-close with the rounded theme active to test close-button input.
Use --click-preview to verify that a thumbnail click opens only the image.
Use --fade-in to check entrance opacity, including when KDE animations are off.
Use --expire to check that an idle text popup signals expiration exactly once.
"""
import ctypes
import json
import os
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
options = sys.argv[2:]
click_close = "--click-close" in options
click_preview = "--click-preview" in options
fade_in = "--fade-in" in options
expire = "--expire" in options
input_test = click_close or click_preview or fade_in or expire
os.environ.setdefault("QT_QUICK_BACKEND", "software" if input_test else "opengl")
from PySide6.QtCore import QObject, QTimer, QUrl, Slot, QCoreApplication, QEvent, QPointF, Qt
from PySide6.QtWidgets import QApplication
from PySide6.QtQml import QQmlApplicationEngine
from PySide6.QtQuick import QQuickWindow
from PySide6.QtTest import QTest
from shiboken6 import getCppPointer, wrapInstance

app = QApplication([])
plugin = ctypes.CDLL(str(Path(sys.argv[1]).resolve()))
variant = next((arg for arg in options if not arg.startswith("--")), "image")
if click_preview and variant != "image":
    sys.exit("--click-preview requires the image variant")
fixture = (Path(__file__).resolve().parents[1] / "docs/screenshots/window-dark.png").as_uri()
extra = {
    "image": f"urls: [{json.dumps(fixture)}]",
    "text": "",
    "actions": 'actionNames: ["open"]; actionLabels: ["Open"]',
    "critical": "urgency: NotificationManager.Notifications.CriticalUrgency",
    "job": "notificationType: NotificationManager.Notifications.JobType; percentage: 50; jobState: NotificationManager.Notifications.JobStateRunning",
}[variant]


class Translations(QObject):
    @Slot(str, result=str)
    @Slot(str, str, result=str)
    def i18nd(self, *args):
        return args[-1]

    @Slot(str, result=str)
    def i18n(self, text):
        return text


translations = Translations()
engine = QQmlApplicationEngine()
engine.rootContext().setContextObject(translations)
engine.loadData(('''
import QtQuick
import org.kde.notificationmanager as NotificationManager
import plasma.applet.org.kde.plasma.notifications
NotificationPopup {
    id: popup
    property int imageClicks: 0
    property int defaultClicks: 0
    property int expirations: 0
    onExpired: expirations++
    popupWidth: 324
    modelTimeout: 60000
    showPopupTimeout: true
    visible: true
    modelInterface {
        applicationName: "Popup test"
        applicationIconSource: "spectacle"
        summary: "Test notification"
        body: "Corner clipping and aligned progress bar"
        configurable: true
        onOpenUrl: url => popup.imageClicks++
        onDefaultActionInvoked: popup.defaultClicks++
        EXTRA
        CLICK_TEST
    }
}
'''.replace("EXTRA", extra).replace("CLICK_TEST", "hasDefaultAction: true; onCloseClicked: popup.hide()" if input_test else "")).encode(),
                QUrl("file:///tmp/RoundedPopupTest.qml"))
if not engine.rootObjects():
    sys.exit("Could not load the notification popup")


def items(item):
    yield item
    for child in item.childItems():
        yield from items(child)


def check_preview_clicks(window):
    preview = next(item for item in items(window.contentItem()) if item.isVisible() and item.property("dragUrl"))
    for count, fraction in enumerate((0.5, 0.025, 0.975), 1):
        point = preview.mapToScene(QPointF(preview.width() * fraction, preview.height() * 0.6)).toPoint()
        QTest.mouseClick(window, Qt.LeftButton, Qt.NoModifier, point)
        assert window.property("imageClicks") == count, ("Thumbnail did not open", point)
        assert window.property("defaultClicks") == 0, ("Thumbnail also triggered the default action", point)

    body = next(item for item in items(window.contentItem())
                if item.isVisible() and "Corner clipping and aligned progress bar" in str(item.property("text")))
    point = body.mapToScene(QPointF(body.width() * 0.3, body.height() / 2)).toPoint()
    QTest.mouseClick(window, Qt.LeftButton, Qt.NoModifier, point)
    assert window.property("defaultClicks") == 1 and window.property("imageClicks") == 3

    point = preview.mapToScene(QPointF(preview.width() / 2, preview.height() * 0.6)).toPoint()
    QTest.mouseClick(window, Qt.MiddleButton, Qt.NoModifier, point)
    assert not window.isVisible(), "Middle click did not dismiss the popup"
    print("image: preview, body and middle-click actions passed")


def check_fade_in(window):
    content = window.contentItem()
    samples = []

    def sample_opacity():
        samples.append(content.opacity())

    content.opacityChanged.connect(sample_opacity)
    window.hide()
    window.show()
    duration = window.property("fadeInDuration")
    assert duration is not None, "The notification applet has no fade-in"
    expected = os.environ.get("ROUNDED_EXPECT_FADE_MS")
    if expected is not None:
        assert duration == int(expected), ("Unexpected fade duration", duration, expected)
    if duration <= 1:
        assert content.opacity() == 1, "The popup faded in with KDE animations off"
    else:
        assert content.opacity() == 0, "A newly shown popup did not start transparent"
        QTest.qWait(duration + 100)
        assert content.opacity() == 1, "The fade did not finish at full opacity"
        if duration >= 32:
            assert any(0 < opacity < 1 for opacity in samples), "The popup skipped intermediate opacity"

    # A reused window should fade again and still accept a close click immediately.
    window.hide()
    window.show()
    assert content.opacity() == (0 if duration > 1 else 1)
    button = next(item for item in items(content) if item.property("text") == "Close" and item.isVisible())
    point = button.mapToScene(QPointF(button.width() / 2, button.height() / 2)).toPoint()
    QTest.mouseClick(window, Qt.LeftButton, Qt.NoModifier, point)
    assert not window.isVisible(), "Close did not dismiss the popup during its fade"
    assert content.opacity() == 1, "Hiding the popup did not reset its opacity"
    print(f"{variant}: fade-in respects KDE's {duration} ms duration and close stays responsive")


def check():
    try:
        window = wrapInstance(getCppPointer(engine.rootObjects()[0])[0], QQuickWindow)
        expected_frame = os.environ.get("ROUNDED_EXPECT_FRAME")
        if expected_frame:
            assert window.property("frameImagePath") == expected_frame, window.property("frameImagePath")
        if expire:
            assert window.isVisible() and window.property("expirations") == 0
            assert window.setProperty("modelTimeout", 400)
            QTest.qWait(200)
            assert window.property("expirations") == 0, "Notification expired early"
            QTest.qWait(850)
            assert window.property("expirations") == 1, "Expected one popup expiration"
            print(f"{variant}: idle popup signalled expiration once")
            app.exit(0)
            return
        if fade_in:
            check_fade_in(window)
            app.exit(0)
            return
        if click_preview:
            check_preview_clicks(window)
            app.exit(0)
            return
        if click_close:
            assert window.property("frameImagePath") == "dialogs/rounded-notification", "Activate the rounded theme first"
            button = next(item for item in items(window.contentItem()) if item.property("text") == "Close" and item.isVisible())
            for offset in (button.width() / 2, 2, button.width() - 2):
                point = button.mapToScene(QPointF(offset, button.height() / 2)).toPoint()
                QTest.mouseClick(window, Qt.LeftButton, Qt.NoModifier, point)
                assert not window.isVisible(), (variant, "Close did not hide popup", point)
                window.show()
                QCoreApplication.processEvents()
            print(f"{variant}: close button dismissed the popup across its width")
            app.exit(0)
            return
        image = window.grabWindow()
        assert not image.isNull()
        live_theme = os.environ.pop("ROUNDED_LIVE_REFRESH_THEME", None)
        if live_theme:
            assert image.pixelColor(0, 0).alpha() == 0
            import importlib.util
            spec = importlib.util.spec_from_file_location("surface_style", Path(__file__).resolve().parents[1] / "scripts/surface-style.py")
            surface = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(surface)
            surface.render(Path(live_theme), "notifications", dict(radius="square", glass=False, transparency=16))
            QCoreApplication.sendEvent(app, QEvent(QEvent.ApplicationPaletteChange))
            os.environ["ROUNDED_EXPECT_SQUARE"] = "1"
            QTimer.singleShot(600, check)
            return
        if os.environ.get("ROUNDED_NOTIFICATION_SCREENSHOT"):
            image.save(os.environ["ROUNDED_NOTIFICATION_SCREENSHOT"])
        for x, y in [(0, 0), (image.width()-1, 0), (0, image.height()-1),
                     (image.width()-1, image.height()-1)]:
            alpha = image.pixelColor(x, y).alpha()
            assert (alpha > 0 if os.environ.get("ROUNDED_EXPECT_SQUARE") else alpha == 0), (variant, x, y, alpha)
        # Look away from the application icon and text, at the timer's blue fill.
        rows = []
        for y in range(min(50, image.height())):
            color = image.pixelColor(200, y)
            if color.blue() > color.red()+40 and color.green() > color.red()+30:
                rows.append(y)
        if variant != "critical":
            assert len(rows) == 1, (variant, rows)
            track = image.pixelColor(image.width()-3, rows[0])
            above = image.pixelColor(image.width()-3, rows[0]-1)
            assert track != above, (variant, "track not aligned")
        else:
            assert not rows, (variant, "critical timeout should be hidden")
        assert image.pixelColor(100, 50).alpha() > 0
        print(f"{variant}: {'square' if os.environ.get('ROUNDED_EXPECT_SQUARE') else 'transparent'} corners and aligned divider passed")
        app.exit(0)
    except Exception as error:
        print(error, file=sys.stderr)
        app.exit(1)


QTimer.singleShot(2500, check)
QTimer.singleShot(10000, lambda: app.exit(2))
sys.exit(app.exec())
