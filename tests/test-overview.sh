#!/usr/bin/env bash
# Smoke-test the real Overview scene with an isolated bus, home and display.
set -euo pipefail
export build
build=$(realpath "${1:-${XDG_CACHE_HOME:-$HOME/.cache}/kde-rounded-setup/kwin-effect-build}")
test -f "$build/bin/kwin/effects/plugins/kwin4_effect_shapecorners.so"
for tool in dbus-run-session kwin_wayland qdbus6 spectacle python3; do command -v "$tool" >/dev/null; done
python3 -c 'import PySide6.QtGui, PIL.Image'
export work
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
unset WAYLAND_DISPLAY DISPLAY DBUS_SESSION_BUS_ADDRESS
export HOME="$work" XDG_RUNTIME_DIR="$work/run" QT_PLUGIN_PATH="$build/bin"
export XDG_CONFIG_HOME="$HOME/.config" XDG_DATA_HOME="$HOME/.local/share" XDG_CACHE_HOME="$HOME/.cache" XDG_STATE_HOME="$HOME/.local/state"
export QT_NO_XDG_DESKTOP_PORTAL=1 QT_QPA_PLATFORMTHEME=generic QSG_RHI_BACKEND=opengl
mkdir -p "$XDG_DATA_HOME/kwin" "$XDG_CONFIG_HOME"
mkdir -m700 "$XDG_RUNTIME_DIR"
ln -s "$build/src/shaders" "$XDG_DATA_HOME/kwin/shaders"
cat > "$XDG_CONFIG_HOME/kwinrc" <<'CONFIG'
[Round-Corners]
Size=36
InactiveCornerRadius=36
AppRules={"squaretest":{"radius":0}}
CONFIG
cat > "$work/window.py" <<'PY'
import sys
from PySide6.QtGui import QGuiApplication, QWindow, QBackingStore, QPainter, QColor
from PySide6.QtCore import Qt, QRect

class Sample(QWindow):
    def exposeEvent(self, _):
        if self.isExposed():
            self.store.resize(self.size())
            rect = QRect(0, 0, self.width(), self.height())
            self.store.beginPaint(rect)
            painter = QPainter(self.store.paintDevice())
            painter.fillRect(rect, QColor(sys.argv[2]))
            painter.end()
            self.store.endPaint()
            self.store.flush(rect)

app = QGuiApplication(sys.argv)
app.setDesktopFileName(sys.argv[1])
window = Sample()
window.setTitle(sys.argv[1])
window.setFlags(Qt.Window | Qt.FramelessWindowHint)
window.resize(740, 440)
window.store = QBackingStore(window)
window.show()
app.exec()
PY
dbus-run-session -- bash -eu <<'SESSION'
QT_FORCE_STDERR_LOGGING=1 kwin_wayland --virtual --width 1280 --height 800 --no-lockscreen --socket rounded-test &
pid=$!
trap 'kill "$pid" 2>/dev/null || true; wait "$pid" || true' EXIT
export WAYLAND_DISPLAY=rounded-test QT_QPA_PLATFORM=wayland
sleep 2
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadedEffects | grep -Fx kwin4_effect_shapecorners
python3 "$work/window.py" roundtest '#34bde1' &
python3 "$work/window.py" squaretest '#ef8329' &
sleep 2
for pass in 1 2; do
    qdbus6 org.kde.kglobalaccel /component/kwin invokeShortcut Overview
    sleep 1
    qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.activeEffects | grep -Fx overview
    timeout 8 spectacle -b -n -f -o "$work/overview$pass.png"
    qdbus6 org.kde.kglobalaccel /component/kwin invokeShortcut Overview
    sleep 1
done
SESSION
python3 - "$work" <<'PY'
import sys
from PIL import Image, ImageChops
for i in (1, 2):
    image = Image.open(f"{sys.argv[1]}/overview{i}.png").convert("RGB")
    # Exclude the strip of miniature desktops at the top.
    image = image.crop((0, image.height // 4, image.width, image.height))
    for color, rounded in [("#34bde1", True), ("#ef8329", False)]:
        diff = ImageChops.difference(image, Image.new("RGB", image.size, color))
        mask = diff.convert("L").point(lambda value: 255 if value < 8 else 0)
        bounds = mask.getbbox()
        assert bounds, f"Missing {color} thumbnail"
        card = mask.crop(bounds)
        w, h = card.size
        assert w > 160 and h > 100 and card.getpixel((w//2, h//2))
        for x in (4, w - 5):
            for y in (4, h - 5):
                assert bool(card.getpixel((x, y))) != rounded, (i, color, bounds, x, y)
print("Overview thumbnails and square app rule passed twice")
PY
