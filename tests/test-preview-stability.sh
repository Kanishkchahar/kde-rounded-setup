#!/usr/bin/env bash
# Exercise two virtual outputs and actual PipeWire screen and window streams.
set -euo pipefail
build=$(realpath "${1:?Pass the KWin effect build directory}")
test -f "$build/bin/kwin/effects/plugins/kwin4_effect_shapecorners.so"
grep -qx 'ROUNDED_PROFILE_PREVIEWS:BOOL=ON' "$build/CMakeCache.txt" || {
    echo "Build with -DROUNDED_PROFILE_PREVIEWS=ON first" >&2
    exit 1
}
for tool in pipewire wireplumber pw-link pw-dump spectacle ffmpeg ffprobe kwin_wayland qdbus6 kwriteconfig6; do
    command -v "$tool" >/dev/null
done
python3 -c 'import numpy, PIL.Image'
tests=$(realpath "$(dirname "$0")")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
c++ -fPIC -std=c++20 "$tests/preview-stability-client.cpp" -o "$work/client" \
    $(pkg-config --cflags --libs KWaylandClient Qt6Widgets libpipewire-0.3) \
    -I/usr/include/KPipeWire -lKPipeWire -lKPipeWireDmaBuf -lLayerShellQtInterface
unset WAYLAND_DISPLAY WAYLAND_SOCKET DISPLAY DBUS_SESSION_BUS_ADDRESS PIPEWIRE_REMOTE PIPEWIRE_CORE
export HOME="$work" XDG_RUNTIME_DIR="$work/run" QT_PLUGIN_PATH="$build/bin"
export PIPEWIRE_RUNTIME_DIR="$XDG_RUNTIME_DIR"
export XDG_CONFIG_HOME="$HOME/.config" XDG_DATA_HOME="$HOME/.local/share" XDG_CACHE_HOME="$HOME/.cache" XDG_STATE_HOME="$HOME/.local/state"
export QT_NO_XDG_DESKTOP_PORTAL=1 QT_QPA_PLATFORMTHEME=generic QSG_RHI_BACKEND=opengl QT_FORCE_STDERR_LOGGING=1
mkdir -p "$XDG_DATA_HOME/kwin" "$XDG_CONFIG_HOME"
mkdir -m700 "$XDG_RUNTIME_DIR"
ln -s "$build/src/shaders" "$XDG_DATA_HOME/kwin/shaders"
cat > "$XDG_CONFIG_HOME/kwinrc" <<'CONFIG'
[Desktops]
Number=4
Rows=2
[Plugins]
kwin4_effect_shapecornersEnabled=true
[Round-Corners]
SkipCoveredWindows=false
CONFIG
cat > "$XDG_CONFIG_HOME/kwinrulesrc" <<'RULES'
[General]
count=2
rules=1,2
[1]
wmclass=sample-left
wmclassmatch=1
position=110,95
positionrule=2
[2]
wmclass=sample-right
wmclassmatch=1
position=1070,95
positionrule=2
RULES
export readyCheck="$tests/wait-for-kwin.sh"
dbus-run-session --config-file="$tests/virtual-session.conf" -- bash -eu <<'SESSION'
cd "$HOME"
cleanup() {
    code=$?
    if (( code )); then tail -n 12 kwin.log recording.log wireplumber.log || true; fi
    for job in $(jobs -pr); do kill "$job" 2>/dev/null || true; done
    wait || true
}
trap cleanup EXIT
pipewire >pipewire.log 2>&1 &
for i in {1..100}; do [[ -S "$XDG_RUNTIME_DIR/pipewire-0" ]] && break; sleep .05; done
test -S "$XDG_RUNTIME_DIR/pipewire-0"
wireplumber -p policy >wireplumber.log 2>&1 &
kwin_wayland --virtual --width 960 --height 640 --output-count 2 --no-lockscreen --socket rounded-stability >kwin.log 2>&1 &
pid=$!
export WAYLAND_DISPLAY=rounded-stability QT_QPA_PLATFORM=wayland
source "$readyCheck"
./client background &
sleep .5
./client left &
./client right &
sleep 1
capture() { timeout 8 spectacle -i -b -n -f -o "$HOME/$1.png" 2>>recording.log; }
toggle() { qdbus6 org.kde.kglobalaccel /component/kwin invokeShortcut "$1"; }
active() { qdbus6 org.kde.KWin /Effects org.freedesktop.DBus.Properties.Get org.kde.kwin.Effects activeEffects; }
capture base
for target in screen-left screen-right window-right; do
    echo "Recording $target"
    timeout 60 spectacle -b -n -R "${target%-*}" -o "$HOME/$target.webm" >>recording.log 2>&1 &
    recorder=$!
    sleep .8
    ./client "select-${target#*-}"
    for attempt in {1..100}; do
        if pw-link -l | grep -q 'spectacle:input'; then break; fi
        sleep .05
    done
    pw-link -l | grep 'spectacle:input'
    sleep .6
    for enabled in false true; do
        kwriteconfig6 --file kwinrc --group Round-Corners --key SkipCoveredWindows --type bool "$enabled"
        qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.reconfigureEffect kwin4_effect_shapecorners
        sleep .3
        if [[ $enabled == true ]]; then
            serial=$(pw-dump | python3 -c '
import json, sys
props = (node.get("info", {}).get("props", {}) for node in json.load(sys.stdin))
serial, = (p["object.serial"] for p in props if p.get("node.name") == "kwin_wayland"
           and p.get("media.class") == "Stream/Output/Video")
print(serial)')
            ./client "view-$serial" > "$target.raw" 2>>recording.log &
            viewer=$!
        fi
        for shortcut in Overview 'Grid View' Expose ExposeAll; do
            echo "$target $enabled $shortcut"
            effect=overview
            if [[ $shortcut == Expose* ]]; then effect=windowview; fi
            toggle "$shortcut"
            sleep .75
            active | grep -qx "$effect"
            capture "$target-$enabled-${shortcut// /}"
            toggle "$shortcut"
            sleep .65
            if active | grep -Eq '^(overview|windowview)$'; then exit 1; fi
        done
        capture "$target-$enabled-closed"
        if [[ $enabled == true ]]; then wait "$viewer"; fi
    done
    timeout 8 spectacle -R "${target%-*}" >>recording.log 2>&1
    wait "$recorder"
    test -s "$target.webm"
done
kill -0 "$pid"
SESSION
python3 "$tests/check-preview-streams.py" "$work"
