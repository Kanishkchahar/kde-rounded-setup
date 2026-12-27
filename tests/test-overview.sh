#!/usr/bin/env bash
# Test Overview and Present Windows with an isolated bus, home and display.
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
DisableRoundFullScreen=true
DisableOutlineFullScreen=true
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
            if sys.argv[1] == "detailtest":
                for x in range(100, 500):
                    painter.fillRect(QRect(x, 100, 1, 180), QColor("white" if x % 2 else "black"))
            painter.end()
            self.store.endPaint()
            self.store.flush(rect)

app = QGuiApplication(sys.argv)
app.setDesktopFileName(sys.argv[1])
window = Sample()
window.setTitle(sys.argv[1])
window.setFlags(Qt.Window | Qt.FramelessWindowHint)
size = (601, 401) if sys.argv[1] == "detailtest" else (740, 440)
window.resize(*size)
window.store = QBackingStore(window)
if sys.argv[1] == "fulltest":
    window.showFullScreen()
else:
    window.show()
app.exec()
PY
dbus-run-session -- bash -eu <<'SESSION'
QT_FORCE_STDERR_LOGGING=1 kwin_wayland --virtual --width 1280 --height 800 --no-lockscreen --socket rounded-test &
pid=$!
trap 'kill "$pid" 2>/dev/null || true; wait "$pid" || true' EXIT
export WAYLAND_DISPLAY=rounded-test QT_QPA_PLATFORM=wayland
capture_view() {
    local shortcut=$1 effect=$2 name=$3
    qdbus6 org.kde.kglobalaccel /component/kwin invokeShortcut "$shortcut"
    sleep 1
    qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.activeEffects | grep -Fx "$effect"
    timeout 8 spectacle -b -n -f -o "$work/$name.png"
    qdbus6 org.kde.kglobalaccel /component/kwin invokeShortcut "$shortcut"
    sleep 1
}
sleep 2
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadedEffects | grep -Fx kwin4_effect_shapecorners
qdbus6 org.kde.KWin /ShapeCornersEffect org.kde.kwin.ShapeCorners.WindowManager.thumbnailEffects | grep -Fx windowview
python3 "$work/window.py" fulltest '#34bde1' &
sample=$!
sleep 1
timeout 8 spectacle -b -n -f -o "$work/fullscreen.png"
kill "$sample"
wait "$sample" || true
python3 "$work/window.py" detailtest '#34bde1' &
sample=$!
sleep 1
capture_view Overview overview detail
capture_view Expose windowview detail-current
capture_view ExposeAll windowview detail-all
kill "$sample"
wait "$sample" || true
python3 "$work/window.py" roundtest '#34bde1' &
python3 "$work/window.py" squaretest '#ef8329' &
sleep 2
capture_view Overview overview overview1
capture_view Overview overview overview2
python3 "$work/window.py" fulltest '#83e345' &
full=$!
sleep 1
capture_view Expose windowview current
capture_view ExposeAll windowview all
capture_view Overview overview mixed
timeout 8 spectacle -b -n -f -o "$work/after.png"
kill "$full"
wait "$full" || true
SESSION
python3 - "$work" <<'PY'
import sys
from PIL import Image, ImageChops
for name, expected in [("fullscreen", (52, 189, 225)), ("after", (131, 227, 69))]:
    full = Image.open(f"{sys.argv[1]}/{name}.png").convert("RGB")
    for x in (0, full.width - 1):
        for y in (0, full.height - 1):
            assert full.getpixel((x, y)) == expected, ("Clipped fullscreen corner", name, x, y)
print("Fullscreen corners passed before and after window switching")
for i in ("overview1", "overview2", "current", "all", "mixed"):
    image = Image.open(f"{sys.argv[1]}/{i}.png").convert("RGB")
    if i not in ("current", "all"):
        # Exclude the strip of miniature desktops at the top of Overview.
        image = image.crop((0, image.height // 4, image.width, image.height))
    cases = [("#34bde1", True), ("#ef8329", False)]
    if i in ("current", "all", "mixed"):
        cases.append(("#83e345", True))
    for color, rounded in cases:
        diff = ImageChops.difference(image, Image.new("RGB", image.size, color))
        mask = diff.convert("L").point(lambda value: 255 if value < 8 else 0)
        bounds = mask.getbbox()
        assert bounds, f"Missing {color} thumbnail"
        card = mask.crop(bounds)
        w, h = card.size
        assert w > 160 and h > 100 and card.getpixel((w//2, h//2)), (i, color, bounds)
        # A circular arc crosses the diagonal at r * (1 - 1/sqrt(2)).
        # Check both sides so a fixed-size mask that cuts into a reduced
        # window's own border fails even when all four corners look round.
        source = (1280, 800) if color == "#83e345" else (740, 440)
        radius = 36 * min(1, w / source[0], h / source[1]) if rounded else 0
        diagonal = radius * (1 - 2 ** -0.5)
        for x, dx in ((0, 1), (w - 1, -1)):
            for y, dy in ((0, 1), (h - 1, -1)):
                inset = next((n for n in range(16) if card.getpixel((x + dx*n, y + dy*n))), None)
                assert inset is not None and abs(inset - diagonal) <= (1.5 if rounded else 0), (i, color, bounds, x, y, inset, diagonal)
    print(i, "thumbnail corners and square app rule passed")
# A single small window stays near native size. Alternating one-pixel lines
# reveal any filtering of text-sized features inside the rounded frame.
for view in ("detail", "detail-current", "detail-all"):
    image = Image.open(f"{sys.argv[1]}/{view}.png").convert("RGB")
    image = image.crop((0, image.height // 4, image.width, image.height))
    diff = ImageChops.difference(image, Image.new("RGB", image.size, "#34bde1"))
    mask = diff.convert("L").point(lambda value: 255 if value < 8 else 0)
    bounds = mask.getbbox()
    assert bounds, "Missing detail thumbnail"
    card = image.crop(bounds).convert("L")
    w, h = card.size
    print(view, "thumbnail", bounds, w, h)
    row = [card.getpixel((x, h//2)) for x in range(w//2-100, w//2+100)]
    contrast = sum(abs(a-b) for a,b in zip(row,row[1:]))/(len(row)-1)
    print("One-pixel stripe contrast", contrast)
    assert abs(w / 601 - 1) <= 0.02 and abs(h / 401 - 1) <= 0.02, (view, bounds)
    assert contrast > 220, "Overview blurred the native-size thumbnail"
PY
