"""Exercise the standalone settings window using an isolated Qt session."""
import os
from pathlib import Path
import sys
import tempfile

from PySide6.QtCore import QTimer
from PySide6.QtGui import QPalette

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
with tempfile.TemporaryDirectory() as tmp:
    os.environ.update(QT_QPA_PLATFORM="offscreen", XDG_CONFIG_HOME=tmp, XDG_STATE_HOME=tmp,
                      DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent", XDG_CACHE_HOME=tmp)
    import settings

    app = settings.QApplication([])
    dark = QPalette(settings.QColor("#282830"))
    for role in (QPalette.WindowText, QPalette.Text, QPalette.ButtonText):
        dark.setColor(role, settings.QColor("#efeff3"))
    dark.setColor(QPalette.Base, settings.QColor("#34343e"))
    dark.setColor(QPalette.Highlight, settings.QColor("#c4a7e7"))
    dark.setColor(QPalette.HighlightedText, settings.QColor("#282830"))
    for palette in (app.palette(), dark):
        app.setPalette(palette)
        window = settings.Settings()
        window.show()
        app.processEvents()
        assert window.preview.palette().base().color() == palette.base().color()
        for name, look in settings.LOOKS.items():
            window.use_look(look)
            for mode in range(3):
                window.mode.setCurrentIndex(mode)
                for before in (True, False):
                    window.before.setChecked(before)
                    assert not window.grab().isNull()
            window.profiles[name] = window.values()
    window.write_profiles()
    window.refresh_profiles()
    window.profile.setCurrentText("Soft")
    window.load_profile()
    assert window.values()["accent"] == "lavender"
    window.mode.setCurrentIndex(0)
    app.processEvents()
    if len(sys.argv) > 1:
        assert window.grab().save(sys.argv[1])
    window.glass.setChecked(True)
    window.transparency.setValue(63)
    assert window.values()["transparency"] == window.preview.transparency == 63
    window.profiles["Custom transparency"] = window.values()
    window.write_profiles()
    window.refresh_profiles()
    window.transparency.setValue(5)
    window.profile.setCurrentText("Custom transparency")
    window.load_profile()
    assert window.transparency.value() == 63
    window.reset_defaults()
    assert window.transparency.value() == 16 and window.transparency.isEnabled()
    assert window.values()["accent"] == "system" and window.values()["radius"] == "large"
    assert window.values()["effect"] and window.values()["glass"] and window.values()["motion"]
    assert window.advanced == settings.LOOKS["Glass"]["advanced"]
    assert "nativeShadows" not in window.advanced and window.advanced["markTranslucent"]
    QTimer.singleShot(100, lambda: app.activeModalWidget().accept())
    window.edit_advanced()
    assert window.advanced["includePopups"] is False
    print("48 preview renders, profile, defaults and advanced controls passed")
