#!/usr/bin/env bash
# Build with -DROUNDED_PROFILE_PREVIEWS=ON. No access to the desktop bus.
set -euo pipefail
build=$(realpath "${1:?Pass a profiling build directory}")
test -f "$build/bin/kwin/effects/plugins/kwin4_effect_shapecorners.so"
export count=${2:-12} repeats=${3:-2}
export modes="both windows previews neither"
if [[ -n ${4:-} ]]; then
    case "$4" in
        both|windows|previews|neither|covered) modes=$4 ;;
        compare) modes="both covered both" ;;
        *) echo 'Expected both, windows, previews, neither, covered or compare.' >&2; exit 2 ;;
    esac
fi
[[ $count =~ ^[1-9][0-9]?$ && $repeats =~ ^[1-9][0-9]?$ ]] || exit 2
desktops=${ROUNDED_PROFILE_DESKTOPS:-1}
[[ $desktops =~ ^[1-9][0-9]?$ ]] || exit 2
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
unset WAYLAND_DISPLAY DISPLAY DBUS_SESSION_BUS_ADDRESS
export HOME="$work" XDG_RUNTIME_DIR="$work/run" QT_PLUGIN_PATH="$build/bin"
export XDG_CONFIG_HOME="$HOME/.config" XDG_DATA_HOME="$HOME/.local/share" XDG_CACHE_HOME="$HOME/.cache" XDG_STATE_HOME="$HOME/.local/state"
export QT_NO_XDG_DESKTOP_PORTAL=1 QT_QPA_PLATFORMTHEME=generic QSG_RHI_BACKEND=opengl
mkdir -p "$XDG_DATA_HOME/kwin" "$XDG_CONFIG_HOME"
mkdir -m700 "$XDG_RUNTIME_DIR"
ln -s "$build/src/shaders" "$XDG_DATA_HOME/kwin/shaders"
cat > "$XDG_CONFIG_HOME/kwinrc" <<CONFIG
[Desktops]
Number=$desktops
Rows=1
[Plugins]
kwin4_effect_shapecornersEnabled=true
blurEnabled=false
[Round-Corners]
Size=24
InactiveCornerRadius=24
AnimationDuration=0
CONFIG
cat > "$work/samples.py" <<'PY'
import os
from PySide6.QtWidgets import QApplication, QLabel
from PySide6.QtCore import Qt
app = QApplication([])
windows = []
for i in range(int(os.environ['count'])):
    window = QLabel(f"Window {i}")
    window.setWindowFlags(Qt.Window | Qt.FramelessWindowHint)
    window.resize(640, 420)
    window.show()
    windows.append(window)
app.exec()
PY
export readyCheck="$(realpath "$(dirname -- "$0")/wait-for-kwin.sh")"
dbus-run-session --config-file="$(dirname -- "$0")/virtual-session.conf" -- bash -eu <<'SESSION'
QT_FORCE_STDERR_LOGGING=1 kwin_wayland --virtual --width 1280 --height 800 --no-lockscreen --socket preview-bench >"$HOME/log" 2>&1 &
pid=$!
trap 'kill "$pid" 2>/dev/null || true; wait "$pid" || true' EXIT
export WAYLAND_DISPLAY=preview-bench QT_QPA_PLATFORM=wayland
# Keep the pre-sample settling interval identical across benchmark builds.
sleep 2
source "$readyCheck"
python3 "$HOME/samples.py" &
sleep 1
echo 'mode shortcut trial first_us discovery_us cards redirected_draws frames_300ms max_gap_us attach_us items_visited pooled_cards unchanged_cards native_captures native_allocations clipped_draws'
n=0
for mode in $modes; do
    normal=false
    previews=false
    covered=false
    if [[ $mode == covered ]]; then normal=true; previews=true; covered=true; fi
    if [[ $mode == both || $mode == windows ]]; then normal=true; fi
    if [[ $mode == both || $mode == previews ]]; then previews=true; fi
    set_key() { kwriteconfig6 --file kwinrc --group Round-Corners --key "$1" "$2"; }
    set_key RoundNormalWindows "$normal"
    set_key RoundOverviewPreviews "$previews"
    set_key RoundDesktopGrid "$previews"
    set_key RoundPresentWindows "$previews"
    set_key SkipCoveredWindows "$covered"
    qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.reconfigureEffect kwin4_effect_shapecorners
    sleep 0.25
    before=$(grep -c "No QSGTexture" "$HOME/log" || true)
    for shortcut in Overview ExposeAll 'Grid View'; do
        for ((i=1; i<=repeats; i++)); do
            for direction in in out; do
                qdbus6 org.kde.kglobalaccel /component/kwin invokeShortcut "$shortcut" >/dev/null
                sleep 0.65
            done
            n=$((n+1))
            row=$(awk -v n="$n" '/^RoundedProbe / && ++i == n {print $2,$3,$4,$5,$6,$7,$8,$9,$10,$11,$12,$13,$14}' "$HOME/log")
            if [[ -z $row ]]; then tail -30 "$HOME/log" >&2; exit 1; fi
            echo "$mode ${shortcut// /} $i $row"
            clipped=${row##* }
            if [[ ! $clipped =~ ^[0-9]+$ || ($covered == true && $clipped == 0) || ($covered == false && $clipped != 0) ]]; then
                echo "Unexpected clipped draw count for $mode / $shortcut: $clipped" >&2
                exit 1
            fi
        done
    done
    after=$(grep -c "No QSGTexture" "$HOME/log" || true)
    if (( after > before )); then echo "$mode: $((after-before)) missing texture warnings" >&2; fi
done
SESSION
