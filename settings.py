#!/usr/bin/env python3
"""KDE Rounded Setup control center. Requires PySide6."""
import json
import os
from pathlib import Path
import subprocess
import sys

from scripts.compatibility import status as effect_status
from scripts.looks import load_file

from PySide6.QtCore import Qt, QProcess, QRectF
from PySide6.QtGui import QColor, QPainter, QPen
from PySide6.QtWidgets import (QApplication, QCheckBox, QColorDialog, QComboBox, QFormLayout,
    QDialog, QDoubleSpinBox, QHBoxLayout, QInputDialog, QLabel, QLineEdit, QMainWindow, QMessageBox, QPushButton, QSpinBox,
    QScrollArea, QTabWidget, QVBoxLayout, QWidget)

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
        self.profiles = load_file(PROFILES)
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
        delete = QPushButton("Delete profile")
        delete.clicked.connect(self.delete_profile)
        row.addWidget(save)
        row.addWidget(load)
        row.addWidget(delete)
        layout.addLayout(row)
        self.motion = QCheckBox("Subtle motion")
        self.effect = QCheckBox("Write KWin rounding settings")
        self.kwin_status = effect_status()
        try:
            motion = subprocess.run(["kreadconfig6", "--file", "kdeglobals", "--group", "KDE",
                "--key", "AnimationDurationFactor", "--default", "1"], capture_output=True, text=True)
            self.motion.setChecked(motion.stdout.strip() == "0.75")
            enabled = subprocess.run(["kreadconfig6", "--file", "kwinrc", "--group", "Plugins",
                "--key", "kwin4_effect_shapecornersEnabled", "--default", "auto"], capture_output=True, text=True)
            self.effect.setChecked(enabled.stdout.strip() == "true" or (
                enabled.stdout.strip() == "auto" and self.kwin_status.endswith("running")))
        except FileNotFoundError:
            pass
        self.sync = QCheckBox("Sync KDE colors and check for compatibility after updates")
        config = Path(os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config"))
        self.sync.setChecked((config / "systemd/user/default.target.wants/kde-rounded-colors.path").exists())
        self.initial_motion = self.motion.isChecked()
        preset = STATE / "preset.json"
        if preset.exists():
            saved = load_file(preset)
            self.radius.setCurrentText(saved.get("radius", "medium"))
            self.accent.setCurrentText(saved.get("accent", "system"))
        for item in (self.motion, self.effect, self.sync):
            layout.addWidget(item)
        self.advanced = self.read_advanced()
        advanced_button = QPushButton("Window effect controls…")
        advanced_button.clicked.connect(self.edit_advanced)
        layout.addWidget(advanced_button)
        self.status = QLabel()
        self.status.setWordWrap(True)
        self.status.setTextFormat(Qt.PlainText)
        layout.addWidget(self.status)
        self.apply = QPushButton("Apply settings")
        self.apply.clicked.connect(self.install)
        layout.addWidget(self.apply)
        restore = QPushButton("Restore previous settings")
        restore.clicked.connect(self.restore)
        layout.addWidget(restore)
        self.radius.currentTextChanged.connect(self.update_preview)
        self.radius.activated.connect(lambda index: self.sync_radius_preset())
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
                    sync=self.sync.isChecked(), advanced=self.advanced.copy())

    def read_advanced(self):
        result = subprocess.run([sys.executable, str(ROOT / "scripts/effect-controls.py"), "read"],
                                capture_output=True, text=True)
        return json.loads(result.stdout) if result.returncode == 0 else {}

    def edit_advanced(self):
        dialog = QDialog(self)
        dialog.setWindowTitle("Window effect")
        dialog.resize(440, 560)
        layout = QVBoxLayout(dialog)
        tabs = QTabWidget()
        layout.addWidget(tabs)
        basic = QWidget()
        form = QFormLayout(basic)
        tabs.addTab(basic, "Corners")
        widgets = {}
        specs = [
            ("squircle", "Use squircle corners", None),
            ("squircleness", "Squircle strength", 1),
            ("activeRadius", "Active radius (px)", 100),
            ("inactiveRadius", "Inactive radius (px)", 100),
            ("duration", "Window transition (ms)", 2000),
            ("outline", "Active outline (px)", 20),
            ("inactiveOutline", "Inactive outline (px)", 20),
            ("nativeShadows", "Use native decoration shadows", None),
            ("shadow", "Active shadow size", 200),
            ("inactiveShadow", "Inactive shadow size", 200),
            ("skipTiled", "Skip tiled windows", None),
            ("skipMaximized", "Skip maximized windows", None),
            ("skipFullscreen", "Skip fullscreen windows", None)]
        for key, label, maximum in specs:
            value = self.advanced.get(key, False if maximum is None else 0)
            if maximum is None:
                widget = QCheckBox()
                widget.setChecked(bool(value))
            elif key in ("squircleness", "outline", "inactiveOutline"):
                widget = QDoubleSpinBox()
                widget.setDecimals(2)
                widget.setSingleStep(0.05)
                widget.setRange(0, maximum)
                widget.setValue(value)
            else:
                widget = QSpinBox()
                widget.setRange(0, maximum)
                widget.setValue(value)
            widgets[key] = widget
            form.addRow(label, widget)
        fields = json.loads(subprocess.check_output(
            [sys.executable, str(ROOT / "scripts/effect-controls.py"), "fields"], text=True))
        advanced_page = QWidget()
        advanced_form = QFormLayout(advanced_page)
        scroll = QScrollArea()
        scroll.setWidgetResizable(True)
        scroll.setWidget(advanced_page)
        tabs.addTab(scroll, "Colors & details")
        extra_widgets = {}
        for field in fields:
            key, kind = field["name"], field["kind"]
            value = self.advanced.get(key)
            if kind == "bool":
                widget = QCheckBox()
                widget.setChecked(bool(value))
            elif kind == "color":
                widget = QPushButton(value or "#000000")
                widget.setProperty("colorValue", value or "#000000")
                def choose_color(checked=False, button=widget):
                    color = QColorDialog.getColor(QColor(button.property("colorValue")), dialog)
                    if color.isValid():
                        button.setProperty("colorValue", color.name())
                        button.setText(color.name())
                widget.clicked.connect(choose_color)
            elif kind == "text":
                widget = QLineEdit(value or "")
            elif kind == "role":
                widget = QComboBox()
                widget.addItems(["Window text", "Button", "Light", "Midlight", "Dark", "Mid",
                    "Text", "Bright text", "Button text", "Base", "Window", "Shadow",
                    "Highlight", "Highlighted text", "Link", "Visited link", "Alternate base",
                    "No role", "Tooltip base", "Tooltip text", "Placeholder text"])
                widget.setCurrentIndex(value or 0)
            else:
                widget = QDoubleSpinBox() if kind == "decimal" else QSpinBox()
                widget.setRange(0, field["maximum"])
                if kind == "decimal":
                    widget.setDecimals(2)
                widget.setValue(value or 0)
            extra_widgets[key] = (kind, widget)
            advanced_form.addRow(field["label"], widget)
        buttons = QHBoxLayout()
        accept = QPushButton("Save controls")
        accept.clicked.connect(dialog.accept)
        cancel = QPushButton("Cancel")
        cancel.clicked.connect(dialog.reject)
        buttons.addWidget(accept)
        buttons.addWidget(cancel)
        layout.addLayout(buttons)
        if dialog.exec() == QDialog.Accepted:
            self.advanced.update({key: (widget.isChecked() if isinstance(widget, QCheckBox)
                                   else widget.value()) for key, widget in widgets.items()})
            for key, (kind, widget) in extra_widgets.items():
                self.advanced[key] = (widget.isChecked() if kind == "bool" else
                                      widget.property("colorValue") if kind == "color" else
                                      widget.text() if kind == "text" else
                                      widget.currentIndex() if kind == "role" else widget.value())
            self.effect.setChecked(True)

    def sync_radius_preset(self):
        px = {"small": 12, "medium": 18, "large": 24}[self.radius.currentText()]
        self.advanced.update(activeRadius=px, inactiveRadius=px)

    def save_profile(self):
        name, ok = QInputDialog.getText(self, "Save profile", "Profile name")
        if ok and name.strip():
            key = name.strip()
            if key in self.profiles and QMessageBox.question(
                self, "Overwrite profile", f"Overwrite existing profile '{key}'?"
            ) != QMessageBox.Yes:
                return
            self.profiles[key] = self.values()
            self.write_profiles()
            self.refresh_profiles()
            self.profile.setCurrentText(key)

    def delete_profile(self):
        key = self.profile.currentText()
        if not key or key not in self.profiles:
            return
        if QMessageBox.question(
            self, "Delete profile", f"Delete profile '{key}'?"
        ) != QMessageBox.Yes:
            return
        del self.profiles[key]
        self.write_profiles()
        self.refresh_profiles()

    def write_profiles(self):
        STATE.mkdir(parents=True, exist_ok=True)
        temp = PROFILES.with_suffix(".tmp")
        temp.write_text(json.dumps(self.profiles, indent=2))
        temp.replace(PROFILES)

    def load_profile(self):
        values = self.profiles.get(self.profile.currentText())
        if values:
            self.radius.setCurrentText(values["radius"])
            self.accent.setCurrentText(values["accent"])
            for key in ("motion", "effect", "sync"):
                getattr(self, key).setChecked(values.get(key, False))
            self.advanced = values.get("advanced", self.advanced)

    def update_preview(self):
        self.preview.radius = {"small": 12, "medium": 18, "large": 24}[self.radius.currentText()]
        self.preview.accent = QColor({"system": "#9985bb", "lavender": "#c4a7e7",
            "blue": "#64a0eb", "neutral": "#969696"}[self.accent.currentText()])
        self.preview.update()

    def health(self):
        import shutil
        missing = [x for x in ("plasmashell", "plasma-apply-desktoptheme", "kreadconfig6", "kwriteconfig6")
                   if not shutil.which(x)]
        details = []
        if not missing:
            version = subprocess.run(["plasmashell", "--version"], capture_output=True, text=True)
            details.append(version.stdout.strip() or "Plasma version unknown")
        details.append(self.kwin_status)
        self.status.setText("Missing: " + ", ".join(missing) if missing else " · ".join(details))
        self.apply.setEnabled(not missing)

    def install(self):
        v = self.values()
        args = ["--radius", v["radius"], "--accent", v["accent"]]
        if v["effect"]:
            args.extend(["--window-settings", json.dumps(v["advanced"])])
        if v["motion"]:
            args.append("--minimal-motion")
        elif self.initial_motion:
            args.append("--normal-motion")
        self.run_script("install.sh", args, v)

    def run_script(self, script, args, values=None):
        if self.process:
            self.process.deleteLater()
        self.process = QProcess(self)
        self.process.finished.connect(lambda code, status: self.finished(
            code if status == QProcess.NormalExit else 1, values))
        self.process.errorOccurred.connect(self.process_error)
        self.centralWidget().setEnabled(False)
        self.status.setText("Applying settings…" if values else "Restoring settings…")
        self.process.start(str(ROOT / script), args)

    def process_error(self, error):
        if error == QProcess.FailedToStart:
            self.centralWidget().setEnabled(True)
            self.status.setText(self.process.errorString())

    def finished(self, code, values):
        self.centralWidget().setEnabled(True)
        if values is None:
            self.status.setText("Previous settings restored." if code == 0 else
                bytes(self.process.readAllStandardError()).decode(errors="replace") or "Restore failed.")
            return
        if code:
            self.status.setText(bytes(self.process.readAllStandardError()).decode(errors="replace") or "Install failed.")
            return
        self.initial_motion = values["motion"]
        warning = bytes(self.process.readAllStandardError()).decode(errors="replace").strip()
        try:
            subprocess.run([sys.executable, str(ROOT / "scripts/sync-service.py"),
                            "enable" if values["sync"] else "disable"], check=True, capture_output=True)
            self.status.setText(warning or "Settings applied.")
        except subprocess.CalledProcessError:
            self.status.setText("Settings applied. Color sync service could not be changed.")

    def restore(self):
        if QMessageBox.question(self, "Restore settings",
                "Restore the settings saved before installation?") != QMessageBox.Yes:
            return
        self.run_script("uninstall.sh", [])


app = QApplication(sys.argv)
window = Settings()
window.show()
sys.exit(app.exec())
