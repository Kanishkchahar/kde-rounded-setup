#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
EFFECT=0
WINDOW_SETTINGS=''
MOTION=0
RADIUS=medium
ACCENT=system
FINISH=solid
TRANSPARENCY=16
WITH_KCM=0
BUILD_EFFECT=0
SYNC_COLORS=0
CHECK=0
usage() {
  cat <<'EOF'
Usage: ./install.sh [options]
  --radius small|medium|large            Popup corner size
  --accent system|lavender|blue|neutral|#RRGGBB
  --glass                               Translucent popups when supported
  --transparency 0..100                 Popup transparency percent (enables glass)
  --minimal-motion                       Set KDE animation speed to 0.75x
  --normal-motion                        Set KDE animation speed to 1.0x
  --window-settings JSON                 Validate and apply advanced window settings
  --effect                               Write KWin rounding settings
  --with-kcm                             Build and install the System Settings module
  --build-effect                         Build the bundled KWin effect (does not install it)
  --sync-colors                          Enable the optional KDE color watcher
  --check                                Report dependencies without changing settings
  --help                                 Show this help
EOF
}
while (( $# )); do
  case "$1" in
    --glass) FINISH=glass ;;
    --transparency) TRANSPARENCY="${2:?Missing transparency}"; FINISH=glass; shift ;;
    --window-settings) WINDOW_SETTINGS="${2:?Missing window settings}"; EFFECT=1; shift ;;
    --effect) EFFECT=1 ;;
    --minimal-motion) MOTION=1 ;;
    --normal-motion) MOTION=2 ;;
    --with-kcm) WITH_KCM=1 ;;
    --build-effect) BUILD_EFFECT=1 ;;
    --sync-colors) SYNC_COLORS=1 ;;
    --check) CHECK=1 ;;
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
case "$RADIUS" in small|medium|large) ;; *) echo "Invalid radius" >&2; exit 2 ;; esac
if [[ ! "$ACCENT" =~ ^(system|lavender|blue|neutral|#[[:xdigit:]]{6})$ ]]; then
  echo "Invalid accent" >&2
  exit 2
fi
if (( CHECK )); then
  missing=0
  for cmd in plasmashell plasma-apply-desktoptheme python3 kreadconfig6 kwriteconfig6; do
    if command -v "$cmd" >/dev/null; then echo "Found: $cmd"; else echo "Missing: $cmd"; missing=1; fi
  done
  for cmd in cmake c++ systemctl qdbus6; do
    if command -v "$cmd" >/dev/null; then echo "Optional: $cmd available"; else echo "Optional: $cmd missing"; fi
  done
  if command -v python3 >/dev/null; then
    python3 "$ROOT/scripts/compatibility.py"
    python3 "$ROOT/scripts/check-theme.py" || missing=1
  fi
  if python3 -c "import PySide6" >/dev/null 2>&1; then
    echo "Optional: PySide6 available"
  else
    echo "Optional: PySide6 missing (only needed for ./settings.py and preview rendering)"
  fi
  if (( WITH_KCM || BUILD_EFFECT )); then
    for cmd in cmake c++; do
      if ! command -v "$cmd" >/dev/null; then
        echo "Required for selected build: $cmd" >&2
        missing=1
      fi
    done
  fi
  if (( (WITH_KCM || BUILD_EFFECT) && !missing )); then
    probe="$(mktemp -d)"
    trap 'rm -rf -- "$probe"' EXIT
    if (( WITH_KCM )); then
      cmake -S "$ROOT/kcm" -B "$probe/kcm" || missing=1
    fi
    if (( BUILD_EFFECT )); then
      cmake -S "$ROOT/vendor/KDE-Rounded-Corners" -B "$probe/effect" || missing=1
    fi
  fi
  if (( SYNC_COLORS )); then
    if ! command -v systemctl >/dev/null; then
      echo "Required for color sync: systemctl" >&2
      missing=1
    fi
  fi
  echo "Building also requires matching Qt, KDE Frameworks, ECM and KWin development packages."
  exit "$missing"
fi
for cmd in plasmashell plasma-apply-desktoptheme python3 kreadconfig6; do
  command -v "$cmd" >/dev/null || { echo "Missing dependency: $cmd" >&2; exit 1; }
done
VERSION="$(plasmashell --version)"
if [[ ! "$VERSION" =~ ([0-9]+)\.([0-9]+) ]] || (( BASH_REMATCH[1] < 6 )); then
  echo "This theme requires Plasma 6 or newer. Detected: $VERSION" >&2
  exit 1
fi
if (( EFFECT || MOTION )) || [[ "$FINISH" == glass ]]; then
  command -v kwriteconfig6 >/dev/null || { echo "Missing kwriteconfig6" >&2; exit 1; }
  command -v kreadconfig6 >/dev/null
fi
if (( SYNC_COLORS )); then
  command -v systemctl >/dev/null || { echo "Missing systemctl" >&2; exit 1; }
fi
if (( WITH_KCM || BUILD_EFFECT )); then
  for cmd in cmake c++; do
    command -v "$cmd" >/dev/null || { echo "Missing build dependency: $cmd" >&2; exit 1; }
  done
fi
if (( EFFECT )); then
  case "$RADIUS" in small) SIZE=12 ;; medium) SIZE=18 ;; large) SIZE=24 ;; esac
  if [[ -z "$WINDOW_SETTINGS" ]]; then
    WINDOW_SETTINGS="{\"activeRadius\":$SIZE,\"inactiveRadius\":$SIZE}"
  fi
  python3 "$ROOT/scripts/effect-controls.py" validate "$WINDOW_SETTINGS"
fi
# Build optional components before changing the active desktop theme.
if (( BUILD_EFFECT )); then
  "$ROOT/build-effect.sh"
fi
if (( WITH_KCM )); then
  "$ROOT/install-kcm.sh"
fi
SAVE_OPTIONS=()
if (( EFFECT )); then SAVE_OPTIONS+=(effect); fi
if (( MOTION )); then SAVE_OPTIONS+=(motion); fi
if [[ "$FINISH" == glass ]]; then SAVE_OPTIONS+=(glass); fi
python3 "$ROOT/scripts/state.py" save "${SAVE_OPTIONS[@]}"
DATA="${XDG_DATA_HOME:-$HOME/.local/share}"
CONFIG="${XDG_CONFIG_HOME:-$HOME/.config}"
STATE="${XDG_STATE_HOME:-$HOME/.local/state}/kde-rounded-setup"
BACKUPS="$STATE/backups"
STAMP="$(date +%Y%m%d-%H%M%S-%N)"
DEST="$DATA/plasma/desktoptheme/Default-Rounded-Popups"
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
STAGING="$(mktemp -d)"
trap 'python3 -c "import shutil,sys; shutil.rmtree(sys.argv[1], ignore_errors=True)" "$STAGING"' EXIT
python3 "$ROOT/scripts/stage-theme.py" "$STAGING/theme"
python3 "$ROOT/scripts/adapt-colors.py" "$STAGING/theme" "$RADIUS" "$ACCENT" "$FINISH" "$TRANSPARENCY"
python3 "$ROOT/scripts/check-theme.py" --theme "$STAGING/theme" --assets-only --dialogs-only
PREVIOUS_STYLE="$(LC_ALL=C plasma-apply-desktoptheme --list-themes | sed -n 's/^[[:space:]]*\*[[:space:]]*\([^[:space:]]*\) (current theme for this Plasma session).*/\1/p')"
PREVIOUS_STYLE="${PREVIOUS_STYLE:-default}"
if [[ -e "$DEST" ]]; then
  mv "$DEST" "$STAGING/previous"
fi
if ! cp -a "$STAGING/theme" "$DEST"; then
  echo "Copy failed. Restore the theme from $BACKUPS/Default-Rounded-Popups.$STAMP" >&2
  python3 -c 'import shutil,sys; shutil.rmtree(sys.argv[1], ignore_errors=True)' "$DEST"
  if [[ -e "$STAGING/previous" ]]; then mv "$STAGING/previous" "$DEST"; fi
  exit 1
fi
if ! plasma-apply-desktoptheme Default-Rounded-Popups; then
  echo "Theme activation failed. Restoring the previous copy." >&2
  python3 -c 'import shutil,sys; shutil.rmtree(sys.argv[1], ignore_errors=True)' "$DEST"
  if [[ -e "$STAGING/previous" ]]; then mv "$STAGING/previous" "$DEST"; fi
  plasma-apply-desktoptheme "$PREVIOUS_STYLE" || true
  exit 1
fi
python3 "$ROOT/scripts/sync.py" record "$RADIUS" "$ACCENT" "$FINISH" "$TRANSPARENCY"
if [[ "$FINISH" == glass ]]; then
  kwriteconfig6 --file "$CONFIG/kwinrc" --group Plugins --key blurEnabled true
  if command -v qdbus6 >/dev/null; then
    qdbus6 org.kde.KWin /KWin org.kde.KWin.reconfigure >/dev/null 2>&1 || \
      echo "Blur enabled in settings; KWin could not reload it in this session." >&2
    if [[ "$(qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.isEffectLoaded blur 2>/dev/null || true)" != true ]] &&
       [[ "$(qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect blur 2>/dev/null || true)" != true ]]; then
      echo "Blur enabled in settings, but KWin could not load it; check compositor support." >&2
    fi
  else
    echo "Blur enabled in settings; start a new session to load it."
  fi
fi
if (( EFFECT )); then
  command -v kwriteconfig6 >/dev/null
  python3 "$ROOT/scripts/effect-controls.py" apply "$WINDOW_SETTINGS"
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
echo "Rounded Plasma theme installed."
if (( BUILD_EFFECT )); then
  echo 'Install the built effect with: sudo cmake --install "${XDG_CACHE_HOME:-$HOME/.cache}/kde-rounded-setup/kwin-effect-build"'
fi
