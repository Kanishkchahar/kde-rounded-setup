#!/usr/bin/env python3
"""Open the combined native panel; preview classes below support rendering tests."""
import json
import os
from pathlib import Path
import subprocess
import sys

if __name__ == "__main__":
    import shutil
    launcher = shutil.which("kcmshell6")
    if not launcher:
        sys.exit("Missing kcmshell6. Install KDE's settings tools first.")
    plugin_path = str(Path.home() / ".local/lib/qt6/plugins")
    os.environ["QT_PLUGIN_PATH"] = plugin_path + (":" + os.environ["QT_PLUGIN_PATH"] if os.environ.get("QT_PLUGIN_PATH") else "")
    os.execv(launcher, [launcher, "--caption", "Rounded Setup",
                       "kwin/effects/configs/kwin_shapecorners_config"])

from scripts.compatibility import status as effect_status
from scripts.looks import ACCENTS, LOOKS, RADII, load_file

from PySide6.QtCore import Qt, QProcess, QRectF
from PySide6.QtGui import QColor, QPainter, QPen
from PySide6.QtWidgets import (QApplication, QCheckBox, QColorDialog, QComboBox, QFormLayout,
    QDialog, QDoubleSpinBox, QHBoxLayout, QInputDialog, QLabel, QLineEdit, QMainWindow, QMessageBox, QPushButton, QSpinBox,
    QScrollArea, QSlider, QTabWidget, QVBoxLayout, QWidget)

ROOT = Path(__file__).resolve().parent
STATE = Path(os.environ.get("XDG_STATE_HOME", Path.home() / ".local/state")) / "kde-rounded-setup"
PROFILES = STATE / "profiles.json"


class PresetBox(QComboBox):
    def paintEvent(self, event):
        super().paintEvent(event)
        painter = QPainter(self)
        painter.setRenderHint(QPainter.Antialiasing)
        painter.setPen(QPen(self.palette().text().color(), 1.5))
        x = 15 if self.isRightToLeft() else self.width() - 15
        y = self.height() // 2
        painter.drawLine(x-4, y-2, x, y+2)
        painter.drawLine(x, y+2, x+4, y-2)


class Preview(QWidget):
    def __init__(self):
        super().__init__()
        self.radius = 16
        self.accent = None
        self.mode = "Popup"
        self.glass = False
        self.transparency = 16
        self.level = 68
        self.setFixedHeight(144)

    def mousePressEvent(self, event):
        if self.mode == "Popup":
            width = min(350, self.width() - 40) - 40
            self.level = max(0, min(100, round(50 + (event.position().x()-self.width()/2)*100/width)))
            self.update()

    mouseMoveEvent = mousePressEvent

    def paintEvent(self, event):
        p = QPainter(self)
        p.setRenderHint(QPainter.Antialiasing)
        palette = self.palette()
        accent = self.accent or palette.highlight().color()
        ink = palette.text().color()
        tint = QColor(accent)
        tint.setAlpha(36)
        line = QColor(ink)
        line.setAlpha(36)
        p.setPen(Qt.NoPen)
        p.setBrush(tint)
        p.drawRoundedRect(self.rect(), 24, 24)
        width = min(350, self.width() - 40)
        p.translate((self.width() - width) / 2, 20)
        for offset, alpha in ((6, 8), (3, 13)):
            p.setBrush(QColor(0, 0, 0, alpha))
            p.drawRoundedRect(QRectF(-offset, 0, width+offset*2, 104+offset*2), self.radius+offset, self.radius+offset)
        fill = palette.base().color()
        fill.setAlpha(round(255 * (100 - self.transparency) / 100) if self.glass else 255)
        p.setBrush(fill)
        p.setPen(QPen(line, 1))
        p.drawRoundedRect(QRectF(0, 0, width, 104), self.radius, self.radius)
        p.setPen(ink)
        font = p.font()
        font.setBold(True)
        p.setFont(font)
        if self.mode != "Popup":
            notification = self.mode == "Notification"
            p.drawText(QRectF(22, 12, width-44, 32), Qt.AlignVCenter,
                       "Download complete" if notification else "Documents")
            font.setBold(False)
            p.setFont(font)
            p.setPen(Qt.NoPen)
            p.setBrush(accent)
            if notification:
                p.drawEllipse(QRectF(22, 62, 12, 12))
            else:
                for x in (width-70, width-52, width-34):
                    p.drawEllipse(QRectF(x, 22, 10, 10))
                p.fillRect(QRectF(0, 48, width, 1), line)
            p.setPen(ink)
            p.drawText(QRectF(44 if notification else 22, 53, width-66, 32),
                       Qt.AlignVCenter, "Wallpaper.png" if notification else "Home   /   Documents")
            return
        p.drawText(QRectF(20, 14, width-40, 32), Qt.AlignVCenter, "Volume")
        font.setBold(False)
        p.setFont(font)
        p.drawText(QRectF(20, 14, width-40, 32), Qt.AlignRight | Qt.AlignVCenter, f"{self.level}%")
        p.setPen(Qt.NoPen)
        p.setBrush(line)
        p.drawRoundedRect(QRectF(20, 64, width-40, 8), 4, 4)
        p.setBrush(accent)
        level = (width-40) * self.level / 100
        p.drawRoundedRect(QRectF(20, 64, level, 8), 4, 4)
        p.drawEllipse(QRectF(11+level, 59, 18, 18))


class Settings(QMainWindow):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("KDE Rounded Setup")
        self.resize(560, 780)
        self.process = None
        self.profiles = load_file(PROFILES)
        body = QWidget()
        layout = QVBoxLayout(body)
        layout.setContentsMargins(20, 20, 20, 20)
        title = QLabel("Rounded appearance")
        title.setStyleSheet("font-size: 20px; font-weight: 600")
        top = QHBoxLayout()
        top.addWidget(title, 1)
        reset = QPushButton("Reset defaults")
        reset.clicked.connect(self.reset_defaults)
        top.addWidget(reset)
        layout.addLayout(top)
        choices = QHBoxLayout()
        for name in LOOKS:
            button = QPushButton(name)
            button.clicked.connect(lambda checked, key=name: self.use_look(LOOKS[key]))
            choices.addWidget(button)
        layout.addLayout(choices)
        modes = QHBoxLayout()
        self.mode = PresetBox()
        self.mode.addItems(["Popup", "Window", "Notification"])
        self.before = QCheckBox("Show before")
        self.before.setToolTip("Compare with settings at startup or the most recent successful apply")
        modes.addWidget(self.mode, 1)
        modes.addWidget(self.before)
        layout.addLayout(modes)
        self.preview = Preview()
        layout.addWidget(self.preview)
        form = QFormLayout()
        self.radius = PresetBox()
        self.radius.addItems(["small", "medium", "large"])
        self.radius.setCurrentText("large")
        self.accent = PresetBox()
        self.accent.addItems(list(ACCENTS))
        form.addRow("Corners", self.radius)
        colors = QHBoxLayout()
        colors.addWidget(self.accent, 1)
        picker = QPushButton("Choose color…")
        picker.clicked.connect(self.choose_accent)
        colors.addWidget(picker)
        form.addRow("Accent", colors)
        self.glass = QCheckBox("Glass popups")
        self.glass.setChecked(True)
        form.addRow("", self.glass)
        self.transparency = QSlider(Qt.Horizontal)
        self.transparency.setRange(0, 100)
        self.transparency.setValue(16)
        self.transparency.setEnabled(True)
        amount = QLabel("16%")
        transparency_row = QHBoxLayout()
        transparency_row.addWidget(self.transparency, 1)
        transparency_row.addWidget(amount)
        form.addRow("Transparency", transparency_row)
        self.transparency.setToolTip("0% = solid background; 100% = transparent background. Text stays visible.")
        self.transparency.valueChanged.connect(lambda value: amount.setText(f"{value}%"))
        self.glass.toggled.connect(self.transparency.setEnabled)
        self.profile = PresetBox()
        self.profile.setPlaceholderText("No profile selected")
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
            self.set_accent(saved.get("accent", "system"))
            self.glass.setChecked(saved.get("finish") == "glass")
            self.transparency.setValue(saved.get("transparency", 16))
        card = QWidget()
        card.setObjectName("options")
        options = QVBoxLayout(card)
        options.setContentsMargins(14, 10, 14, 10)
        for item in (self.motion, self.effect, self.sync):
            options.addWidget(item)
        layout.addWidget(card)
        self.advanced = self.read_advanced()
        if not preset.exists():
            self.advanced.update(LOOKS["Glass"]["advanced"])
            self.effect.setChecked(True)
            self.motion.setChecked(True)
        advanced_button = QPushButton("Window effect controls…")
        advanced_button.clicked.connect(self.edit_advanced)
        layout.addWidget(advanced_button)
        self.status = QLabel()
        self.status.setWordWrap(True)
        self.status.setTextFormat(Qt.PlainText)
        layout.addWidget(self.status)
        self.apply = QPushButton("Apply settings")
        self.apply.clicked.connect(self.install)
        actions = QHBoxLayout()
        self.restore_button = QPushButton("Restore previous settings")
        self.restore_button.clicked.connect(self.restore)
        actions.addWidget(self.restore_button)
        actions.addWidget(self.apply)
        layout.addLayout(actions)
        body.setStyleSheet("""
            QWidget#options { border: 1px solid palette(mid); border-radius: 16px; }
            QPushButton, QComboBox {
                background: palette(base); border: 1px solid palette(mid);
                border-radius: 10px; padding: 7px 10px;
            }
            PresetBox::drop-down { border: none; width: 28px; }
            QPushButton:hover, QPushButton:focus, QComboBox:focus { border-color: palette(highlight); }
            QPushButton:pressed { background: palette(mid); }
        """)
        self.apply.setStyleSheet("QPushButton:enabled {background: palette(highlight); color: palette(highlighted-text);}")
        self.initial = self.values()
        self.before.toggled.connect(self.update_preview)
        self.glass.toggled.connect(self.update_preview)
        self.transparency.valueChanged.connect(self.update_preview)
        self.mode.currentTextChanged.connect(self.update_preview)
        self.radius.currentTextChanged.connect(self.update_preview)
        self.radius.activated.connect(lambda index: self.sync_radius_preset())
        self.accent.currentTextChanged.connect(self.update_preview)
        self.update_preview()
        self.health()
        scroll = QScrollArea()
        scroll.setFrameShape(QScrollArea.NoFrame)
        scroll.setWidgetResizable(True)
        scroll.setWidget(body)
        self.setCentralWidget(scroll)

    def set_accent(self, name):
        if self.accent.findText(name) < 0:
            self.accent.addItem(name)
        self.accent.setCurrentText(name)

    def choose_accent(self):
        color = QColorDialog.getColor(self.preview.accent or self.palette().highlight().color(), self)
        if color.isValid():
            self.set_accent(color.name())

    def use_look(self, look):
        self.before.setChecked(False)
        self.radius.setCurrentText(look["radius"])
        self.set_accent(look["accent"])
        self.glass.setChecked(look["glass"])
        self.transparency.setValue(look.get("transparency", 16))
        self.advanced.update(look["advanced"])
        self.update_preview()

    def reset_defaults(self):
        self.advanced = json.loads(subprocess.check_output(
            [sys.executable, ROOT / "scripts/effect-controls.py", "defaults"], text=True))
        self.use_look(LOOKS["Glass"])
        self.motion.setChecked(True)
        self.sync.setChecked(False)
        self.effect.setChecked(True)
        self.status.setText("Glass and lightweight rounding selected. Apply to save.")

    def refresh_profiles(self):
        self.profile.clear()
        self.profile.addItems(list(self.profiles))
        if self.profiles:
            self.profile.setCurrentIndex(0)

    def values(self):
        return dict(radius=self.radius.currentText(), accent=self.accent.currentText(),
                    motion=self.motion.isChecked(), effect=self.effect.isChecked(),
                    glass=self.glass.isChecked(), transparency=self.transparency.value(), sync=self.sync.isChecked(), advanced=self.advanced.copy())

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
            self.update_preview()

    def sync_radius_preset(self):
        px = RADII[self.radius.currentText()]
        self.advanced.update(activeRadius=px, inactiveRadius=px)
        self.update_preview()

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
        if not values:
            return
        advanced = values.get("advanced") or {}
        if advanced:
            result = subprocess.run([sys.executable, ROOT / "scripts/effect-controls.py",
                                     "validate", json.dumps(advanced)], capture_output=True, text=True)
            if result.returncode:
                self.status.setText(result.stderr.strip())
                return
        self.use_look(dict(values, advanced=advanced, glass=values.get("glass", False)))
        for key in ("motion", "effect", "sync"):
            getattr(self, key).setChecked(values.get(key, False))

    def update_preview(self):
        v = self.initial if self.before.isChecked() else self.values()
        self.preview.mode = self.mode.currentText()
        self.preview.radius = RADII[v["radius"]]
        if self.preview.mode == "Window":
            self.preview.radius = v["advanced"].get("activeRadius", self.preview.radius)
        self.preview.transparency = v.get("transparency", 16)
        self.preview.glass = v["glass"] and self.preview.mode != "Window"
        color = ACCENTS.get(v["accent"], v["accent"])
        self.preview.accent = QColor(color) if color else None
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
        args = ["--no-build-effect", "--keep-motion", "--theme-only", "--solid", "--radius", v["radius"], "--accent", v["accent"]]
        if v["glass"]:
            args.extend(["--transparency", str(v["transparency"])])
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
        self.initial = values
        self.before.setChecked(False)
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
