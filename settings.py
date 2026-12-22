#!/usr/bin/env python3
"""KDE Rounded Setup control center. Requires PySide6."""
import json
import os
from pathlib import Path
import subprocess
import sys

from PySide6.QtCore import Qt, QProcess, QRectF
from PySide6.QtGui import QColor, QPainter, QPen
from PySide6.QtWidgets import (QApplication, QCheckBox, QComboBox, QFormLayout,
    QHBoxLayout, QInputDialog, QLabel, QMainWindow, QMessageBox, QPushButton,
    QVBoxLayout, QWidget)

ROOT = Path(__file__).resolve().parent
STATE = Path(os.environ.get("XDG_STATE_HOME", Path.home() / ".local/state")) / "kde-rounded-setup"
PROFILES = STATE / "profiles.json"


class Preview(QWidget):
    def __init__(self):
        super().__init__()
        self.radius = 16
        self.accent = QColor("#9985bb")
        self.setMinimumHeight(150)

    def paintEvent(self, event):
        p = QPainter(self)
        p.setRenderHint(QPainter.Antialiasing)
        r = QRectF(12, 12, self.width()-24, self.height()-24)
        p.setPen(QPen(self.accent, 1))
        p.setBrush(QColor("#292932"))
        p.drawRoundedRect(r, self.radius, self.radius)
        p.setPen(Qt.NoPen)
        p.setBrush(self.accent)
        p.drawRoundedRect(QRectF(r.x()+12, r.y()+12, 78, 20), 8, 8)
        p.setPen(QColor("#eeeeef"))
        p.drawText(QRectF(r.x()+16, r.y()+40, r.width()-32, 24),
                   Qt.AlignLeft | Qt.AlignVCenter, "Rounded popup preview")
        p.setPen(QColor("#bbbbc5"))
        p.drawText(QRectF(r.x()+16, r.y()+66, r.width()-32, 24),
                   Qt.AlignLeft | Qt.AlignVCenter, "Accent and corner shape")


class Settings(QMainWindow):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("KDE Rounded Setup")
        self.resize(520, 510)
        self.process = None
        self.profiles = json.loads(PROFILES.read_text()) if PROFILES.exists() else {}
        body = QWidget()
        layout = QVBoxLayout(body)
        layout.setContentsMargins(20, 20, 20, 20)
        title = QLabel("Rounded appearance")
        title.setStyleSheet("font-size: 20px; font-weight: 600")
        layout.addWidget(title)
        self.preview = Preview()
        layout.addWidget(self.preview)
        form = QFormLayout()
        self.radius = QComboBox()
        self.radius.addItems(["medium", "small", "large"])
        self.accent = QComboBox()
        self.accent.addItems(["system", "lavender", "blue", "neutral"])
        form.addRow("Corners", self.radius)
        form.addRow("Accent", self.accent)
        self.profile = QComboBox()
        self.refresh_profiles()
        form.addRow("Profile", self.profile)
        layout.addLayout(form)
        row = QHBoxLayout()
        save = QPushButton("Save profile")
        save.clicked.connect(self.save_profile)
        load = QPushButton("Load profile")
        load.clicked.connect(self.load_profile)
        row.addWidget(save)
        row.addWidget(load)
        layout.addLayout(row)
        self.motion = QCheckBox("Subtle motion")
        self.effect = QCheckBox("Write KWin rounding settings")
        self.sync = QCheckBox("Automatically sync KDE colors")
        for item in (self.motion, self.effect, self.sync):
            layout.addWidget(item)
        self.status = QLabel()
        self.status.setWordWrap(True)
        layout.addWidget(self.status)
        self.apply = QPushButton("Apply settings")
        self.apply.clicked.connect(self.install)
        layout.addWidget(self.apply)
        restore = QPushButton("Restore previous settings")
        restore.clicked.connect(self.restore)
        layout.addWidget(restore)
        self.radius.currentTextChanged.connect(self.update_preview)
        self.accent.currentTextChanged.connect(self.update_preview)
        self.update_preview()
        self.health()
        self.setCentralWidget(body)

    def refresh_profiles(self):
        self.profile.clear()
        self.profile.addItems(list(self.profiles))

    def values(self):
        return dict(radius=self.radius.currentText(), accent=self.accent.currentText(),
                    motion=self.motion.isChecked(), effect=self.effect.isChecked(),
                    sync=self.sync.isChecked())

    def save_profile(self):
        name, ok = QInputDialog.getText(self, "Save profile", "Profile name")
        if ok and name.strip():
            self.profiles[name.strip()] = self.values()
            STATE.mkdir(parents=True, exist_ok=True)
            PROFILES.write_text(json.dumps(self.profiles, indent=2))
            self.refresh_profiles()

    def load_profile(self):
        values = self.profiles.get(self.profile.currentText())
        if values:
            self.radius.setCurrentText(values["radius"])
            self.accent.setCurrentText(values["accent"])
            for key in ("motion", "effect", "sync"):
                getattr(self, key).setChecked(values[key])

    def update_preview(self):
        self.preview.radius = {"small": 12, "medium": 18, "large": 20}[self.radius.currentText()]
        self.preview.accent = QColor({"system": "#9985bb", "lavender": "#c4a7e7",
            "blue": "#64a0eb", "neutral": "#969696"}[self.accent.currentText()])
        self.preview.update()

    def health(self):
        import shutil
        missing = [x for x in ("plasmashell", "plasma-apply-desktoptheme", "kreadconfig6")
                   if not shutil.which(x)]
        details = []
        if not missing:
            version = subprocess.run(["plasmashell", "--version"], capture_output=True, text=True)
            details.append(version.stdout.strip() or "Plasma version unknown")
        if shutil.which("qdbus6"):
            effect = subprocess.run(["qdbus6", "org.kde.KWin", "/Effects",
                "org.kde.kwin.Effects.isEffectSupported", "shapecorners"],
                capture_output=True, text=True)
            details.append("ShapeCorners supported" if effect.stdout.strip() == "true"
                           else "ShapeCorners unavailable or unsupported")
        self.status.setText("Missing: " + ", ".join(missing) if missing else " · ".join(details))
        self.apply.setEnabled(not missing)

    def install(self):
        v = self.values()
        args = ["--radius", v["radius"], "--accent", v["accent"]]
        if v["motion"]:
            args.append("--minimal-motion")
        if v["effect"]:
            args.append("--effect")
        self.process = QProcess(self)
        self.process.finished.connect(lambda code, status: self.finished(code, v["sync"]))
        self.process.errorOccurred.connect(lambda error: self.status.setText(self.process.errorString()))
        self.apply.setEnabled(False)
        self.status.setText("Applying settings…")
        self.process.start(str(ROOT / "install.sh"), args)

    def finished(self, code, sync):
        self.apply.setEnabled(True)
        if code:
            self.status.setText(bytes(self.process.readAllStandardError()).decode(errors="replace") or "Install failed.")
            return
        try:
            subprocess.run([sys.executable, str(ROOT / "scripts/sync-service.py"),
                            "enable" if sync else "disable"], check=True, capture_output=True)
            self.status.setText("Settings applied.")
        except subprocess.CalledProcessError:
            self.status.setText("Settings applied. Color sync service could not be changed.")

    def restore(self):
        if QMessageBox.question(self, "Restore settings",
                "Restore the settings saved before installation?") != QMessageBox.Yes:
            return
        self.process = QProcess(self)
        self.process.finished.connect(lambda code, status: self.status.setText(
            "Previous settings restored." if code == 0 else
            bytes(self.process.readAllStandardError()).decode(errors="replace") or "Restore failed."))
        self.process.start(str(ROOT / "uninstall.sh"))


app = QApplication(sys.argv)
window = Settings()
window.show()
sys.exit(app.exec())
