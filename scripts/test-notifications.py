#!/usr/bin/env python3
"""Render one notification variant using a built applet and a GPU Qt backend.

Run separately for image, text, actions, critical, and job. Requires PySide6,
Plasma QML modules and an OpenGL-capable offscreen platform.
"""
import ctypes
import json
import os
from pathlib import Path
import sys

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
os.environ.setdefault("QT_QUICK_BACKEND", "opengl")
from PySide6.QtCore import QObject, QTimer, QUrl, Slot, QCoreApplication, QEvent
from PySide6.QtWidgets import QApplication
from PySide6.QtQml import QQmlApplicationEngine
from PySide6.QtQuick import QQuickWindow
from shiboken6 import getCppPointer, wrapInstance

app = QApplication([])
plugin = ctypes.CDLL(str(Path(sys.argv[1]).resolve()))
variant = sys.argv[2] if len(sys.argv) > 2 else "image"
fixture = (Path(__file__).resolve().parents[1] / "screenshots/window-dark.png").as_uri()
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
        EXTRA
    }
}
'''.replace("EXTRA", extra)).encode(), QUrl("file:///tmp/RoundedPopupTest.qml"))
if not engine.rootObjects():
    sys.exit("Could not load the notification popup")


def check():
    try:
        window = wrapInstance(getCppPointer(engine.rootObjects()[0])[0], QQuickWindow)
        image = window.grabWindow()
        assert not image.isNull()
        live_theme = os.environ.pop("ROUNDED_LIVE_REFRESH_THEME", None)
        if live_theme:
            assert image.pixelColor(0, 0).alpha() == 0
            import importlib.util
            spec = importlib.util.spec_from_file_location("surface_style", Path(__file__).with_name("surface-style.py"))
            surface = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(surface)
            surface.render(Path(live_theme), "notifications", dict(radius="square", glass=False, transparency=16))
            QCoreApplication.sendEvent(app, QEvent(QEvent.ApplicationPaletteChange))
            os.environ["ROUNDED_EXPECT_SQUARE"] = "1"
            QTimer.singleShot(600, check)
            return
        expected_frame = os.environ.get("ROUNDED_EXPECT_FRAME")
        if expected_frame:
            assert window.property("frameImagePath") == expected_frame, window.property("frameImagePath")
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
