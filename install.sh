#!/usr/bin/env bash
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
EFFECT=1
LIGHTWEIGHT_EFFECT=0
WINDOW_SETTINGS=''
MOTION=1
BLUR=0
RADIUS=large
TOOLTIP=follow
ACCENT=system
FINISH=glass
TRANSPARENCY=16
BUILD_EFFECT=auto
SYNC_COLORS=0
UPGRADE=0
NOTIFICATIONS_SOURCE=""
CHECK=0
STATE="${XDG_STATE_HOME:-$HOME/.local/state}/kde-rounded-setup"
PENDING="$STATE/setup-incomplete"
usage() {
  cat <<'EOF'
Usage: bash install.sh [options]
  --setup                                Install defaults or upgrade an existing user effect, preserving its settings
  --repair-popups                        Activate rounded popups and clear their blur without changing KWin blur
  --diagnose                             Print a local desktop and plugin report
  --tooltip-radius follow|small|medium|large|square   Tooltip corner size
  --radius small|medium|large|square            Popup corner size
  --accent system|lavender|blue|neutral|#RRGGBB
  --glass                               Translucent popups (default, 16%)
  --blur                                Enable background blur (default: off)
  --plasma-blur                         Blur only Plasma panels, popups and notifications (KWin 6.8 Wayland)
  --window-blur                         Enable KWin blur and keep popup blur off
  --no-blur                             Disable background blur
  --keep-blur                           Preserve KWin blur and any saved rounded popup blur choice
  --keep-motion                         Leave global animation speed unchanged
  --solid                               Opaque popup backgrounds
  --theme-only                          Skip effect installation and window settings
  --transparency 0..100                 Popup transparency percent (enables glass)
  --minimal-motion                       Set KDE animation speed to 0.75x
  --normal-motion                        Set KDE animation speed to 1.0x
  --window-settings JSON                 Validate and apply advanced window settings
  --lightweight-effect                   Enable rounding with reduced extra effects
  --effect                               Write KWin rounding settings
  --with-kcm                             Alias for --build-effect (one combined panel)
  --build-effect                         Build and install the bundled effect for your user (default)
  --no-build-effect                      Use an already installed effect; only apply settings
  --restore                              Restore your previous appearance, keep the plugins
  --uninstall                            Restore and remove the user-installed plugins
  --upgrade                              Update the installed plugins and helpers without changing appearance
  --notifications-source DIR             Also build the optional applet from matching plasma-workspace sources
  --sync-colors                          Sync colors and recover rounded popups after Breeze resets
  --check                                Report dependencies without changing settings
  --help                                 Show this help
EOF
}
if [[ "${1:-}" == --setup || "${1:-}" == --diagnose || "${1:-}" == --repair-popups ]]; then
  (( $# == 1 )) || { echo "Use $1 on its own." >&2; exit 2; }
  if [[ "$1" == --repair-popups ]]; then
    exec python3 "$ROOT/scripts/surface-style.py" repair
  fi
  if [[ "$1" == --diagnose ]]; then
    exec python3 "$ROOT/scripts/diagnostics.py"
  fi
  # A plugin manifest can exist before the theme has been activated.
  # An intentional --restore also keeps the plugin, but has no pending flag.
  if [[ -f "$STATE/user-effect.json" && ! -f "$PENDING" ]]; then
    UPGRADE=1
  fi
  shift
fi
# Restoration also works from the installed copy, without any build tools.
if [[ "${1:-}" == --restore || "${1:-}" == --uninstall ]]; then
  (( $# == 1 )) || { echo "Use $1 on its own." >&2; exit 2; }
  if [[ -f "$STATE/schedule.json" ]]; then python3 "$ROOT/scripts/profiles.py" disable; fi
  if [[ "$1" == --restore || -f "$STATE/settings.json" ]]; then
    python3 "$ROOT/scripts/state.py" restore
  fi
  if command -v systemctl >/dev/null && systemctl --user is-enabled kde-rounded-colors.path >/dev/null 2>&1; then
    python3 "$ROOT/scripts/sync-service.py" disable
  fi
  if [[ "$1" == --uninstall ]]; then
    if [[ -f "$STATE/user-notifications.json" ]]; then
      python3 "$ROOT/scripts/user-notifications.py" --remove
    fi
    if [[ -f "$STATE/user-effect.json" ]]; then
      python3 "$ROOT/scripts/user-effect.py" --remove
    fi
  fi
  rm -f -- "$PENDING"
  exit 0
fi
while (( $# )); do
  case "$1" in
    --glass) FINISH=glass ;;
    --solid) FINISH=solid ;;
    --blur) BLUR=1 ;;
    --plasma-blur) BLUR=plasma ;;
    --window-blur) BLUR=windows ;;
    --no-blur) BLUR=0 ;;
    --keep-blur) BLUR=keep ;;
    --keep-motion) MOTION=0 ;;
    --theme-only) EFFECT=0 ;;
    --transparency) TRANSPARENCY="${2:?Missing transparency}"; FINISH=glass; shift ;;
    --window-settings) WINDOW_SETTINGS="${2:?Missing window settings}"; EFFECT=1; shift ;;
    --effect) EFFECT=1 ;;
    --lightweight-effect) EFFECT=1; LIGHTWEIGHT_EFFECT=1 ;;
    --minimal-motion) MOTION=1 ;;
    --normal-motion) MOTION=2 ;;
    --with-kcm) BUILD_EFFECT=1 ;;
    --build-effect) BUILD_EFFECT=1 ;;
    --no-build-effect) BUILD_EFFECT=0 ;;
    --upgrade) UPGRADE=1 ;;
    --notifications-source) NOTIFICATIONS_SOURCE="${2:?Missing plasma-workspace source directory}"; shift ;;
    --sync-colors) SYNC_COLORS=1 ;;
    --check) CHECK=1 ;;
    --tooltip-radius) TOOLTIP="${2:?Missing tooltip preset}"; shift ;;
    --radius) RADIUS="${2:?Missing radius preset}"; shift ;;
    --accent) ACCENT="${2:?Missing accent preset}"; shift ;;
    --help|-h) usage; exit 0 ;;
    *) echo "Unknown option: $1" >&2; exit 2 ;;
  esac
  shift
done
if [[ ! "$TRANSPARENCY" =~ ^(0|[1-9][0-9]?|100)$ ]]; then
  echo "Transparency must be an integer from 0 to 100." >&2
  exit 2
fi
case "$TOOLTIP" in follow|small|medium|large|square) ;; *) echo "Invalid tooltip radius" >&2; exit 2 ;; esac
case "$RADIUS" in small|medium|large|square) ;; *) echo "Invalid radius" >&2; exit 2 ;; esac
if [[ ! "$ACCENT" =~ ^(system|lavender|blue|neutral|#[[:xdigit:]]{6})$ ]]; then
  echo "Invalid accent" >&2
  exit 2
fi
if [[ "$BUILD_EFFECT" == auto ]]; then BUILD_EFFECT="$EFFECT"; fi
if (( UPGRADE && !BUILD_EFFECT )); then
  echo "--upgrade requires the bundled effect build." >&2
  exit 2
fi
if [[ -n "$NOTIFICATIONS_SOURCE" ]]; then
  if (( !BUILD_EFFECT )) || [[ ! -f "$NOTIFICATIONS_SOURCE/applets/notifications/CMakeLists.txt" ]]; then
    echo "Use --notifications-source with the bundled effect and a matching plasma-workspace source directory." >&2
    exit 2
  fi
  command -v patch >/dev/null || { echo "Missing patch" >&2; exit 1; }
fi
QDBUS=qdbus6
if command -v python3 >/dev/null; then
  QDBUS="$(python3 "$ROOT/scripts/compatibility.py" client)"
fi
if [[ "$BLUR" == plasma ]]; then
  if (( UPGRADE )); then
    echo "Use --plasma-blur separately after upgrading." >&2
    exit 2
  fi
  if (( !BUILD_EFFECT )) && [[ "$("$QDBUS" org.kde.KWin /ShapeCornersEffect \
      org.kde.kwin.ShapeCorners.WindowManager.supportsPlasmaBlur 2>/dev/null || true)" != true ]]; then
    echo "Plasma-only blur requires the updated Rounded Setup effect running on KWin 6.8 Wayland. Enable it or sign out and back in after updating." >&2
    exit 1
  fi
  export ROUNDED_REQUIRE_PLASMA_BLUR=ON
fi
if (( CHECK )); then
  missing=0
  for cmd in plasmashell plasma-apply-desktoptheme python3 kreadconfig6 kwriteconfig6; do
    if command -v "$cmd" >/dev/null; then echo "Found: $cmd"; else echo "Missing: $cmd"; missing=1; fi
  done
  if ! python3 -c 'import sys; sys.exit(sys.version_info < (3, 9))' 2>/dev/null; then
    echo "Python 3.9 or later is required." >&2
    missing=1
  fi
  for cmd in systemctl "$QDBUS"; do
    if command -v "$cmd" >/dev/null; then echo "Optional: $cmd available"; else echo "Optional: $cmd missing"; fi
  done
  if (( !missing )); then
    python3 "$ROOT/scripts/compatibility.py"
    python3 "$ROOT/scripts/check-theme.py" || missing=1
  fi
  if python3 -c "import PySide6" >/dev/null 2>&1; then
    echo "Optional: PySide6 available"
  else
    echo "Optional: PySide6 missing (only needed for preview rendering tests)"
  fi
  if (( BUILD_EFFECT )); then
    for cmd in cmake c++ msgfmt; do
      if ! command -v "$cmd" >/dev/null; then
        echo "Required for selected build: $cmd" >&2
        missing=1
      fi
    done
  fi
  if (( BUILD_EFFECT && !missing )); then
    probe="$(mktemp -d)"
    trap 'rm -rf -- "$probe"' EXIT
    source "$ROOT/scripts/build-paths.sh"
    cmake -S "$ROOT/vendor/KDE-Rounded-Corners" -B "$probe/effect" \
      -DROUNDED_SETUP_ROOT="$ROOT" -DBUILD_SHARED_LIBS=ON \
      -DROUNDED_REQUIRE_PLASMA_BLUR="${ROUNDED_REQUIRE_PLASMA_BLUR:-OFF}" || missing=1
  fi
  if (( SYNC_COLORS )); then
    if ! command -v systemctl >/dev/null; then
      echo "Required for color sync: systemctl" >&2
      missing=1
    fi
  fi
  if (( BUILD_EFFECT )); then
    command -v "$QDBUS" >/dev/null || echo "Live changes require the Qt 6 D-Bus client (qdbus6 or qdbus-qt6)."
    if [[ "${XDG_SESSION_TYPE:-wayland}" != wayland ]]; then
      echo "The bundled user effect targets Plasma Wayland. Use --theme-only on other sessions." >&2
      missing=1
    fi
    if (( missing )); then
      echo "See docs/setup.md for Arch, Fedora and Ubuntu dependencies. For popups alone, try --theme-only --check." >&2
    elif [[ "$BLUR" == plasma ]]; then
      echo "Plasma-only blur build configuration passed. Use --plasma-blur for a fresh install or --setup to upgrade."
    else
      echo "KWin build configuration passed. Use --setup to build and install."
    fi
  fi
  exit "$missing"
fi
for cmd in plasmashell plasma-apply-desktoptheme python3 kreadconfig6 kwriteconfig6; do
  command -v "$cmd" >/dev/null || { echo "Missing dependency: $cmd" >&2; exit 1; }
done
VERSION="$(plasmashell --version)"
if [[ ! "$VERSION" =~ ([0-9]+)\.([0-9]+) ]] || (( BASH_REMATCH[1] < 6 )); then
  echo "This theme requires Plasma 6 or newer. Detected: $VERSION" >&2
  exit 1
fi
if (( SYNC_COLORS )); then
  command -v systemctl >/dev/null || { echo "Missing systemctl" >&2; exit 1; }
fi
if (( BUILD_EFFECT )); then
  for cmd in cmake c++ msgfmt; do
    command -v "$cmd" >/dev/null || { echo "Missing build dependency: $cmd" >&2; exit 1; }
  done
fi
if (( BUILD_EFFECT )) && [[ "${XDG_SESSION_TYPE:-wayland}" != wayland ]]; then
  echo "The bundled user effect requires Plasma Wayland. Use --theme-only for the Plasma style alone." >&2
  exit 1
fi
if (( UPGRADE )) && [[ -f "$PENDING" ]]; then
  echo "An installation was interrupted. Run bash install.sh --setup to finish it." >&2
  exit 1
fi
if (( UPGRADE )) && [[ ! -f "$STATE/user-effect.json" ]]; then
  echo "No user effect installation found. Run ./install.sh first." >&2
  exit 1
fi
if (( EFFECT && !UPGRADE )); then
  case "$RADIUS" in small) SIZE=12 ;; medium) SIZE=18 ;; large) SIZE=24 ;; square) SIZE=0 ;; esac
  if [[ -z "$WINDOW_SETTINGS" ]]; then
    WINDOW_SETTINGS="$(python3 - "$ROOT/assets/profiles/default.json" "$SIZE" <<'PYDEFAULT'
import json
from pathlib import Path
import sys
values = json.loads(Path(sys.argv[1]).read_text())["advanced"]
values.update(activeRadius=int(sys.argv[2]), inactiveRadius=int(sys.argv[2]))
print(json.dumps(values))
PYDEFAULT
)"
  fi
  python3 "$ROOT/scripts/effect-controls.py" validate "$WINDOW_SETTINGS"
  if (( LIGHTWEIGHT_EFFECT )); then
    WINDOW_SETTINGS="$(python3 - "$ROOT/assets/profiles/lightweight-effect.json" "$WINDOW_SETTINGS" <<'PYPROFILE'
import json
from pathlib import Path
import sys
values = json.loads(sys.argv[2])
values.update(json.loads(Path(sys.argv[1]).read_text()))
print(json.dumps(values))
PYPROFILE
)"
    python3 "$ROOT/scripts/effect-controls.py" validate "$WINDOW_SETTINGS"
  fi
fi
# Build and install the bundled effect before changing the active desktop theme.
if [[ -n "$NOTIFICATIONS_SOURCE" ]]; then
  bash "$ROOT/scripts/build-notifications.sh" "$NOTIFICATIONS_SOURCE"
fi
if (( BUILD_EFFECT )); then
  ROUNDED_FIRST_SETUP="$(( EFFECT && !UPGRADE ))" bash "$ROOT/scripts/build-effect.sh" --user
fi
if [[ -n "$NOTIFICATIONS_SOURCE" ]]; then
  python3 "$ROOT/scripts/user-notifications.py" \
    "${XDG_CACHE_HOME:-$HOME/.cache}/kde-rounded-setup/notifications-build/build/bin/plasma/applets/org.kde.plasma.notifications.so"
fi
if (( UPGRADE )); then
  echo "Rounded Setup updated. Your appearance and profiles are unchanged."
  exit 0
fi
SAVE_OPTIONS=()
WINDOW_KEYS='[]'
if (( EFFECT )); then SAVE_OPTIONS+=(effect); fi
if (( MOTION )); then SAVE_OPTIONS+=(motion); fi
if [[ "$BLUR" != keep ]]; then SAVE_OPTIONS+=(glass); fi
if (( EFFECT )); then WINDOW_KEYS="$(python3 "$ROOT/scripts/effect-controls.py" keys "$WINDOW_SETTINGS")"; fi
DATA="${XDG_DATA_HOME:-$HOME/.local/share}"
CONFIG="${XDG_CONFIG_HOME:-$HOME/.config}"
BACKUPS="$STATE/backups"
STAMP="$(date +%Y%m%d-%H%M%S-%N)"
DEST="$DATA/plasma/desktoptheme/Default-Rounded-Popups"
STAGING="$(mktemp -d)"
SNAPSHOT_READY=0
THEME_COPY_STARTED=0
ACTIVATION_ATTEMPTED=0
cleanup() {
  local status=$?
  local rollback_failed=0
  if (( status != 0 && SNAPSHOT_READY )); then
    if [[ -f "$PENDING" ]]; then
      echo "Setup incomplete. Retry your original install command or use --uninstall to remove the plugin." >&2
    fi
    echo "Installation failed. Restoring the previous appearance and settings." >&2
    if (( THEME_COPY_STARTED )); then
      rm -rf -- "$DEST" || rollback_failed=1
    fi
    if [[ -e "$STAGING/previous" ]]; then
      if (( !rollback_failed )); then
        mv -- "$STAGING/previous" "$DEST" || rollback_failed=1
      fi
    fi
    if (( ACTIVATION_ATTEMPTED && !rollback_failed )) && [[ "$(current_style)" != "$PREVIOUS_STYLE" ]]; then
      plasma-apply-desktoptheme "$PREVIOUS_STYLE" || rollback_failed=1
    fi
    python3 "$ROOT/scripts/state.py" rollback-install "$STAGING/settings" || rollback_failed=1
  fi
  if (( rollback_failed )); then
    echo "Restore was incomplete. Recovery files are in $STAGING." >&2
  else
    rm -rf -- "$STAGING"
  fi
  exit "$status"
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
python3 "$ROOT/scripts/state.py" snapshot-install "$STAGING/settings" "$WINDOW_KEYS" "${SAVE_OPTIONS[@]}"
SNAPSHOT_READY=1
if [[ ! -e "$STATE/settings.json" ]]; then
  # Older restores could leave the independent surface settings behind.
  rm -f -- "$STATE/surfaces.json"
fi
python3 "$ROOT/scripts/state.py" save "${SAVE_OPTIONS[@]}"
mkdir -p "$DATA/plasma/desktoptheme" "$CONFIG" "$BACKUPS"
prune_backups() {
  local pattern="$1"
  local keep=3
  local -a matches
  mapfile -t matches < <(ls -1dt -- "$pattern"* 2>/dev/null || true)
  if (( ${#matches[@]} > keep )); then
    rm -rf -- "${matches[@]:keep}"
  fi
}
if [[ -e "$DEST" ]]; then
  cp -a "$DEST" "$BACKUPS/Default-Rounded-Popups.$STAMP"
  prune_backups "$BACKUPS/Default-Rounded-Popups."
fi
if [[ -f "$CONFIG/kwinrc" ]]; then
  cp -a "$CONFIG/kwinrc" "$BACKUPS/kwinrc.$STAMP"
  prune_backups "$BACKUPS/kwinrc."
fi
python3 "$ROOT/scripts/stage-theme.py" "$STAGING/theme"
# The KWin blur effect can be enabled again by a Global Theme. Plasma's
# own blur request must also be off to prevent color outside the SVG arc.
popup_blur() {
  kreadconfig6 --file "$1/plasmarc" --group BlurBehindEffect --key enabled --default "$2"
}
PREVIOUS_POPUP_BLUR="$(popup_blur "$DEST" true)"
case "$BLUR" in
  1|plasma) POPUP_BLUR=true ;;
  0|windows) POPUP_BLUR=false ;;
  keep) POPUP_BLUR="$(popup_blur "$DEST" false)" ;;
esac
kwriteconfig6 --file "$STAGING/theme/plasmarc" --group BlurBehindEffect --key enabled "$POPUP_BLUR"
python3 "$ROOT/scripts/adapt-colors.py" "$STAGING/theme" "$RADIUS" "$ACCENT" "$FINISH" "$TRANSPARENCY" "$TOOLTIP"
python3 "$ROOT/scripts/surface-style.py" install-overlay "$STAGING/theme"
python3 "$ROOT/scripts/check-theme.py" --theme "$STAGING/theme" --assets-only --dialogs-only
current_style() {
  python3 "$ROOT/scripts/state.py" current-style
}
PREVIOUS_STYLE="$(current_style)"
if [[ -e "$DEST" ]]; then
  mv "$DEST" "$STAGING/previous"
fi
THEME_COPY_STARTED=1
cp -a "$STAGING/theme" "$DEST"
ACTIVATION_ATTEMPTED=1
# Reapplying the current name leaves Plasma's cached blur request alive.
if [[ "$PREVIOUS_STYLE" == Default-Rounded-Popups && "$PREVIOUS_POPUP_BLUR" != "$POPUP_BLUR" ]]; then
  plasma-apply-desktoptheme default
fi
plasma-apply-desktoptheme Default-Rounded-Popups
if [[ "$(current_style)" != Default-Rounded-Popups ]]; then
  echo "Plasma did not activate Default Rounded Popups. Check the current session and retry." >&2
  exit 1
fi
python3 "$ROOT/scripts/sync.py" record "$RADIUS" "$ACCENT" "$FINISH" "$TRANSPARENCY" "$TOOLTIP"
if [[ "$BLUR" != keep ]]; then
  plasma_only=false
  if [[ "$BLUR" == plasma ]]; then plasma_only=true; fi
  kwriteconfig6 --file "$CONFIG/kwinrc" --group Round-Corners --key PlasmaOnlyBlur "$plasma_only"
fi
if [[ "$BLUR" == 1 || "$BLUR" == windows ]]; then
  kwriteconfig6 --file "$CONFIG/kwinrc" --group Plugins --key blurEnabled true
  if command -v "$QDBUS" >/dev/null; then
    "$QDBUS" org.kde.KWin /KWin org.kde.KWin.reconfigure >/dev/null 2>&1 || \
      echo "Blur enabled in settings; KWin could not reload it in this session." >&2
    if [[ "$("$QDBUS" org.kde.KWin /Effects org.kde.kwin.Effects.isEffectLoaded blur 2>/dev/null || true)" != true ]] &&
       [[ "$("$QDBUS" org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect blur 2>/dev/null || true)" != true ]]; then
      echo "Blur enabled in settings, but KWin could not load it; check compositor support." >&2
    fi
  else
    echo "Blur enabled in settings; start a new session to load it."
  fi
elif [[ "$BLUR" == 0 || "$BLUR" == plasma ]]; then
  kwriteconfig6 --file "$CONFIG/kwinrc" --group Plugins --key blurEnabled false
  if command -v "$QDBUS" >/dev/null; then
    "$QDBUS" org.kde.KWin /Effects org.kde.kwin.Effects.unloadEffect blur >/dev/null 2>&1 || \
      echo "Blur disabled in settings; KWin could not unload it in this session." >&2
    if [[ "$BLUR" == plasma && "$("$QDBUS" org.kde.KWin /Effects org.kde.kwin.Effects.isEffectLoaded blur 2>/dev/null || true)" == true ]]; then
      echo "KWin Blur is still active. Could not restrict blur to Plasma." >&2
      exit 1
    fi
    if (( !EFFECT )); then
      "$QDBUS" org.kde.KWin /Effects org.kde.kwin.Effects.reconfigureEffect kwin4_effect_shapecorners >/dev/null 2>&1 || \
        echo "Blur scope saved. Sign out and back in to refresh Rounded Setup." >&2
    fi
  fi
fi
if (( EFFECT )); then
  command -v kwriteconfig6 >/dev/null
  python3 "$ROOT/scripts/effect-controls.py" install "$WINDOW_SETTINGS"
fi
if (( MOTION )); then
  if [[ -f "$CONFIG/kdeglobals" ]]; then
    cp -a "$CONFIG/kdeglobals" "$BACKUPS/kdeglobals.$STAMP"
    prune_backups "$BACKUPS/kdeglobals."
  fi
  FACTOR=0.75
  if (( MOTION == 2 )); then FACTOR=1.0; fi
  kwriteconfig6 --file "$CONFIG/kdeglobals" --group KDE --key AnimationDurationFactor "$FACTOR"
  echo "Animation speed saved. Some applications may require a new session."
fi
if (( SYNC_COLORS )); then
  python3 "$ROOT/scripts/sync-service.py" enable
fi
if [[ "$BLUR" == plasma ]] && (( BUILD_EFFECT )) && [[ "$("$QDBUS" org.kde.KWin /ShapeCornersEffect \
    org.kde.kwin.ShapeCorners.WindowManager.supportsPlasmaBlur 2>/dev/null || true)" != true ]]; then
  echo "Plasma-only blur saved. Sign out and back in to load the updated effect."
fi
if (( EFFECT && BUILD_EFFECT )); then rm -f -- "$PENDING"; fi
SNAPSHOT_READY=0
echo "Rounded Plasma theme installed."
