#!/usr/bin/env bash
# Check that Kitty is blurred inside the frame and clear beyond each corner.
set -euo pipefail
export build
export scale="${2:-1}"
case "$scale" in
    1|1.25|1.5|1.75|2) ;;
    *) echo "Expected a scale of 1, 1.25, 1.5, 1.75 or 2." >&2; exit 2 ;;
esac
if [[ "$scale" != 1 ]]; then command -v kscreen-doctor >/dev/null; fi
build=$(realpath "${1:-${XDG_CACHE_HOME:-$HOME/.cache}/kde-rounded-setup/kwin-effect-build}")
test -f "$build/bin/kwin/effects/plugins/kwin4_effect_shapecorners.so"
for tool in dbus-run-session kwin_wayland qdbus6 spectacle kitty kwriteconfig6 python3; do command -v "$tool" >/dev/null; done
python3 -c 'import PySide6.QtGui, PIL.Image'
export work
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
c++ -std=c++20 "$(dirname -- "${BASH_SOURCE[0]}")/plasma-blur-client.cpp" \
    $(pkg-config --cflags --libs KF6WindowSystem KWaylandClient Qt6Gui) -o "$work/blur-client"
unset WAYLAND_DISPLAY DISPLAY DBUS_SESSION_BUS_ADDRESS
export HOME="$work" XDG_RUNTIME_DIR="$work/run" QT_PLUGIN_PATH="$build/bin"
export XDG_CONFIG_HOME="$HOME/.config" XDG_DATA_HOME="$HOME/.local/share" XDG_CACHE_HOME="$HOME/.cache" XDG_STATE_HOME="$HOME/.local/state"
export QT_NO_XDG_DESKTOP_PORTAL=1 QT_QPA_PLATFORMTHEME=generic QSG_RHI_BACKEND=opengl
mkdir -p "$XDG_DATA_HOME/kwin" "$XDG_CONFIG_HOME"
mkdir -m700 "$XDG_RUNTIME_DIR"
ln -s "$build/src/shaders" "$XDG_DATA_HOME/kwin/shaders"
cat > "$XDG_CONFIG_HOME/kwinrc" <<'CONFIG'
[Plugins]
blurEnabled=true
kwin4_effect_shapecornersEnabled=true
[Effect-blur]
BlurStrength=8
[Round-Corners]
Size=16
InactiveCornerRadius=16
UseSquircleShape=false
DisableRoundFullScreen=true
DisableRoundTile=false
DisableOutlineTile=false
MarkWindowsTranslucent=true
OutlineThickness=3
InactiveOutlineThickness=3
ActiveOutlineAlpha=204
ActiveOutlineUsePalette=true
ActiveOutlinePalette=12
InactiveOutlineAlpha=51
SecondOutlineThickness=0
OuterOutlineThickness=0
CONFIG
# Give Kitty a red highlight against a blue desktop accent to catch palette mixups.
mkdir -p "$XDG_DATA_HOME/color-schemes"
printf '[Colors:Selection]\nBackgroundNormal=240,30,35\n' > "$XDG_DATA_HOME/color-schemes/TerminalTest.colors"
printf '[Colors:Selection]\nBackgroundNormal=20,50,230\n' > "$XDG_CONFIG_HOME/kdeglobals"
cat > "$XDG_CONFIG_HOME/kwinrulesrc" <<'CONFIG'
[General]
count=3
rules=1,2,3
[1]
wmclass=kitty
wmclassmatch=1
decocolor=TerminalTest
decocolorrule=2
[2]
wmclass=lefttest
wmclassmatch=1
position=0,0
positionrule=2
size=640,800
sizerule=2
[3]
wmclass=righttest
wmclassmatch=1
position=640,0
positionrule=2
size=640,800
sizerule=2
CONFIG
cat > "$work/window.py" <<'PY'
import sys
from PySide6.QtGui import QGuiApplication, QWindow, QBackingStore, QPainter, QColor
from pathlib import Path
from PySide6.QtCore import Qt, QRect, QTimer

class Sample(QWindow):
    stage = 0
    patch = QRect(144, 89, 18, 23)

    def exposeEvent(self, _):
        if self.isExposed():
            self.store.resize(self.size())
            self.draw(QRect(0, 0, self.width(), self.height()))

    def draw(self, rect):
        self.store.beginPaint(rect)
        painter = QPainter(self.store.paintDevice())
        painter.setClipRect(rect)
        painter.fillRect(rect, QColor("#53d5fb"))
        for x in range(0, self.width(), 4):
            painter.fillRect(QRect(x, 0, 2, self.height()), QColor("#fe95a2"))
        if self.stage:
            painter.fillRect(self.patch, QColor("#101010"))
        painter.end()
        self.store.endPaint()
        self.store.flush(rect)

    def update_patch(self):
        # Draw the same pixels with small damage, then force full damage.
        if self.stage == 0 and Path("patch").exists():
            self.stage = 1
            self.draw(self.patch)
        elif self.stage == 1 and Path("redraw").exists():
            self.stage = 2
            self.draw(QRect(0, 0, self.width(), self.height()))

app = QGuiApplication(sys.argv)
app.setDesktopFileName("stripedtest")
window = Sample()
window.setTitle("stripedtest")
window.setFlags(Qt.Window | Qt.FramelessWindowHint)
window.store = QBackingStore(window)
window.showFullScreen()
timer = QTimer()
timer.timeout.connect(window.update_patch)
timer.start(50)
app.exec()
PY
export readyCheck="$(realpath "$(dirname -- "$0")/wait-for-kwin.sh")"
dbus-run-session --config-file="$(dirname -- "${BASH_SOURCE[0]}")/virtual-session.conf" -- bash -eu <<'SESSION'
width=$(python3 -c "print(round(1280*$scale))")
height=$(python3 -c "print(round(800*$scale))")
QT_FORCE_STDERR_LOGGING=1 kwin_wayland --virtual --width "$width" --height "$height" --no-lockscreen --socket rounded-test &
pid=$!
trap 'kill "$pid" 2>/dev/null || true; wait "$pid" || true' EXIT
export WAYLAND_DISPLAY=rounded-test QT_QPA_PLATFORM=wayland XDG_SESSION_TYPE=wayland
source "$readyCheck"
if [[ "$scale" != 1 ]]; then
    kscreen-doctor "output.1.scale.$scale"
    sleep 1
fi
for effect in blur kwin4_effect_shapecorners; do
    qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.isEffectLoaded "$effect" | grep -Fx true
done
qdbus6 org.kde.KWin /ShapeCornersEffect org.kde.kwin.ShapeCorners.WindowManager.supportsBlurRadius | grep -Fx true
(cd "$work" && exec python3 "$work/window.py") &
sleep 1
timeout 8 spectacle -b -n -f -o "$work/before.png"
kitty --config NONE -o linux_display_server=wayland -o background_opacity=0.84 -o background_blur=1 \
    -o hide_window_decorations=yes -o background='#141414' -o window_padding_width=12 -o remember_window_size=no \
    -o initial_window_width=600 -o initial_window_height=380 /usr/bin/sleep 20 &
terminal=$!
sleep 2
timeout 8 spectacle -b -n -f -o "$work/after.png"
# Stationary windows still round with animation rounding disabled.
kwriteconfig6 --file kwinrc --group Round-Corners --key RoundDuringAnimations false
for mode in square disabled restored; do
    normal=true
    if [[ "$mode" == disabled ]]; then normal=false; fi
    kwriteconfig6 --file kwinrc --group Round-Corners --key RoundNormalWindows "$normal"
    rules='{}'
    if [[ "$mode" == square ]]; then rules='{"kitty":{"radius":0}}'; fi
    kwriteconfig6 --file kwinrc --group Round-Corners --key AppRules "$rules"
    qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.reconfigureEffect kwin4_effect_shapecorners
    sleep 0.5
    timeout 8 spectacle -b -n -f -o "$work/$mode.png"
done
# Exercise tile-specific styling and the fast path without tile overrides.
if [[ "$scale" == 1 ]]; then
    tiles=()
    for app in lefttest righttest; do
        kitty --class "$app" --config NONE -o linux_display_server=wayland \
            -o hide_window_decorations=yes -o background='#141414' -o window_padding_width=12 /usr/bin/sleep 12 &
        tiles+=("$!")
    done
    sleep 1.5
    for radius in 0 -1; do
        kwriteconfig6 --file kwinrc --group Round-Corners --key TiledRadius -- "$radius"
        qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.reconfigureEffect kwin4_effect_shapecorners
        sleep 0.5
        timeout 8 spectacle -b -n -f -o "$work/tile-$radius.png"
    done
    kill "${tiles[@]}"
    sleep 0.7
fi
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.unloadEffect kwin4_effect_shapecorners
sleep 0.5
timeout 8 spectacle -b -n -f -o "$work/unloaded.png"
kill "$terminal"
kwriteconfig6 --file kwinrc --group Plugins --key blurEnabled false
kwriteconfig6 --file kwinrc --group Round-Corners --key PlasmaOnlyBlur true
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.unloadEffect blur
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_shapecorners | grep -Fx true
qdbus6 org.kde.KWin /ShapeCornersEffect org.kde.kwin.ShapeCorners.WindowManager.supportsPlasmaBlur | grep -Fx true
sleep 0.6
kitty --config NONE -o linux_display_server=wayland -o background_opacity=0.84 -o background_blur=1 \
    -o hide_window_decorations=yes -o background='#141414' -o remember_window_size=no \
    -o initial_window_width=600 -o initial_window_height=380 /usr/bin/sleep 12 &
terminal=$!
sleep 1.5
timeout 8 spectacle -b -n -f -o "$work/clear.png"
kill "$terminal"
sleep 0.6
"$work/blur-client" &
client=$!
sleep 1.5
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.isEffectLoaded blur | grep -Fx false
timeout 8 spectacle -b -n -f -o "$work/plasma.png"
if [[ "$scale" == 1 ]]; then
    for state in false true; do
        kwriteconfig6 --file kwinrc --group Round-Corners --key PlasmaOnlyBlur "$state"
        qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.reconfigureEffect kwin4_effect_shapecorners
        sleep 0.6
        timeout 8 spectacle -b -n -f -o "$work/toggle-$state.png"
    done
fi
for stage in patch redraw; do
    touch "$work/$stage"
    sleep 0.45
    timeout 8 spectacle -b -n -f -o "$work/$stage.png"
done
kill "$client"
SESSION
python3 - <<'PY'
import os
from pathlib import Path
from statistics import median
from PIL import Image

base = Path(os.environ["work"])
scale = float(os.environ["scale"])
before = Image.open(base / "before.png").convert("RGB")
if scale == 1:
    for radius in (0, -1):
        frame = Image.open(base / f"tile-{radius}.png").convert("RGB")
        for x in (0, 639, 640, 1279):
            for y in (0, 799):
                pixel = frame.getpixel((x, y))
                background = before.getpixel((x, y))
                difference = max(abs(a - b) for a, b in zip(pixel, background))
                assert (difference < 12 if radius == -1 else difference > 45), (radius, x, y, pixel)
    print("Both tiles changed from square to the ordinary rounded style")
for name in ("after", "square", "disabled", "restored", "unloaded"):
    image = Image.open(base / f"{name}.png").convert("RGB")
    box = image.convert("L").point(lambda v: 255 if v < 120 else 0).getbbox()
    assert box, f"{name}: missing terminal"
    x, y, r, b = box
    assert abs(r - x - 600 * scale) < 4 and abs(b - y - 380 * scale) < 4, box

    # A transparent window with blur disabled would retain the stripe pattern.
    def contrast(frame):
        row = (y + b) // 2
        return median(abs(frame.getpixel((i, row))[0] - frame.getpixel((i + round(2 * scale), row))[0])
                      for i in range(x + 50, x + 150))

    assert contrast(before) > 120 and contrast(image) < 4, (name, contrast(before), contrast(image))
    assert 30 < image.getpixel((x + 100, y + 100))[0] < 65, f"{name}: expected transparency"
    if scale == 1 and name in ("after", "restored"):
        col, row = (x + r) // 2, (y + b) // 2
        for px, py, dx, dy in ((x, row, 1, 0), (r-1, row, -1, 0), (col, y, 0, 1), (col, b-1, 0, -1)):
            inside = image.getpixel((px + 3*dx, py + 3*dy))
            fill = image.getpixel((px + 8*dx, py + 8*dy))
            assert max(abs(a - b) for a, b in zip(inside, fill)) < 5, "outline wider than 3 px"
            # Applying alpha twice would mute the red channel by about 38 levels.
            expected = [round(.8 * a + .2 * b) for a, b in zip((240, 30, 35), fill)]
            for offset in range(3):
                edge = image.getpixel((px + offset*dx, py + offset*dy))
                assert max(abs(a - b) for a, b in zip(edge, expected)) < 8, (name, edge, expected)
    for left, dx in ((x, 1), (r - 1, -1)):
        for top, dy in ((y, 1), (b - 1, -1)):
            for i in range(round(3 * scale)):
                pos = left + dx * i, top + dy * i
                pixel = image.getpixel(pos)
                if name in ("after", "restored"):
                    diff = max(abs(a - b) for a, b in zip(pixel, before.getpixel(pos)))
                    assert diff < 12, (name, pos, pixel, before.getpixel(pos))
                else:
                    # Both the red border and dark fill cover the bright striped background.
                    assert max(pixel[1:]) < 120, (name, pos, pixel)
    print(f"Kitty {name} at {scale:g}x passed with blur and all four corners checked")
clear = Image.open(base / "clear.png").convert("RGB")
x, y, r, b = clear.convert("L").point(lambda v: 255 if v < 120 else 0).getbbox()
assert abs(r - x - 600 * scale) < 4 and contrast(clear) > 14, (x, r, contrast(clear))
print("Plasma only: Kitty stays transparent with sharp stripes despite requesting blur")
# Compare the entire panel, including the border around the small update.
from PIL import ImageChops
def panel(name):
    image = Image.open(base / f"{name}.png").convert("RGB")
    return image.crop(tuple(round(v * scale) for v in (103, 54, 296, 166)))
patch = panel("patch")
def difference(left, right):
    return max(high for low, high in ImageChops.difference(left, right).getextrema())
assert difference(patch, panel("plasma")) > 12, "Panel did not update after background damage"
delta = difference(patch, panel("redraw"))
assert delta <= 3, ("Partial blur differs from a full redraw", delta)
print(f"Partial panel blur matches full redraw at {scale:g}x (max delta {delta})")

frames = [("plasma", True)]
if scale == 1:
    frames += [("toggle-false", False), ("toggle-true", True)]
for frame, enabled in frames:
    plasma = Image.open(base / f"{frame}.png").convert("RGB")
    for index, role in enumerate(("panel", "applet", "notification")):
        x, y = round((50 + 400 * index) * scale), round(110 * scale)
        def stripes(offset):
            start = x + round(offset * scale)
            return median(abs(plasma.getpixel((i, y))[0] - plasma.getpixel((i + round(2 * scale), y))[0])
                          for i in range(start, start + round(24 * scale)))
        assert stripes(12) > 60 and (stripes(110) < 5 if enabled else stripes(110) > 60) and stripes(264) > 60, (role, stripes(12), stripes(110), stripes(264))
        print(f"{frame}: checked {role} mask at {scale:g}x")
PY
