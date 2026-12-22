#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
EFFECT=0
MOTION=0
RADIUS=medium
ACCENT=system
WITH_KCM=0
BUILD_EFFECT=0
SYNC_COLORS=0
CHECK=0
usage() {
  cat <<'EOF'
Usage: ./install.sh [options]
  --radius small|medium|large            Popup corner size
  --accent system|lavender|blue|neutral   Popup accent
  --minimal-motion                       Set KDE animation speed to 0.75x
  --normal-motion                        Set KDE animation speed to 1.0x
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
case "$RADIUS" in small|medium|large) ;; *) echo "Invalid radius" >&2; exit 2 ;; esac
case "$ACCENT" in system|lavender|blue|neutral) ;; *) echo "Invalid accent" >&2; exit 2 ;; esac
if (( CHECK )); then
  missing=0
  for cmd in plasmashell plasma-apply-desktoptheme python3 kreadconfig6 kwriteconfig6; do
    if command -v "$cmd" >/dev/null; then echo "Found: $cmd"; else echo "Missing: $cmd"; missing=1; fi
  done
  for cmd in cmake c++ systemctl qdbus6; do
    if command -v "$cmd" >/dev/null; then echo "Optional: $cmd available"; else echo "Optional: $cmd missing"; fi
  done
  if command -v qdbus6 >/dev/null; then
    if [[ "$(qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.isEffectSupported shapecorners 2>/dev/null)" == "true" ]]; then
      echo "Optional: ShapeCorners KWin effect supported"
    else
      echo "Optional: ShapeCorners KWin effect unavailable or unsupported"
    fi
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
if (( EFFECT || MOTION )); then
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
# Build optional components before changing the active desktop theme.
if (( BUILD_EFFECT )); then
  "$ROOT/build-effect.sh"
fi
if (( WITH_KCM )); then
  "$ROOT/install-kcm.sh"
fi
python3 "$ROOT/scripts/state.py" save
DATA="${XDG_DATA_HOME:-$HOME/.local/share}"
CONFIG="${XDG_CONFIG_HOME:-$HOME/.config}"
STATE="${XDG_STATE_HOME:-$HOME/.local/state}/kde-rounded-setup"
BACKUPS="$STATE/backups"
STAMP="$(date +%Y%m%d-%H%M%S)"
DEST="$DATA/plasma/desktoptheme/Default-Rounded-Popups"
mkdir -p "$DATA/plasma/desktoptheme" "$CONFIG" "$BACKUPS"
prune_backups() {
  local pattern="$1"
  local keep=3
  mapfile -t matches < <(ls -1dt $pattern 2>/dev/null || true)
  if (( ${#matches[@]} > keep )); then
    rm -rf -- "${matches[@]:keep}"
  fi
}
if [[ -e "$DEST" ]]; then
  cp -a "$DEST" "$BACKUPS/Default-Rounded-Popups.$STAMP"
  prune_backups "$BACKUPS/Default-Rounded-Popups.*"
fi
if [[ -f "$CONFIG/kwinrc" ]]; then
  cp -a "$CONFIG/kwinrc" "$BACKUPS/kwinrc.$STAMP"
  prune_backups "$BACKUPS/kwinrc.*"
fi
STAGING="$(mktemp -d)"
trap 'python3 -c "import shutil,sys; shutil.rmtree(sys.argv[1], ignore_errors=True)" "$STAGING"' EXIT
cp -a "$ROOT/plasma/Default-Rounded-Popups" "$STAGING/theme"
python3 "$ROOT/scripts/adapt-colors.py" "$STAGING/theme" "$RADIUS" "$ACCENT"
python3 "$ROOT/scripts/check-theme.py" --theme "$STAGING/theme" --assets-only
PREVIOUS_STYLE="$(plasma-apply-desktoptheme --list-themes | sed -n 's/^[[:space:]]*\*[[:space:]]*\([^[:space:]]*\) (current theme for this Plasma session).*/\1/p')"
PREVIOUS_STYLE="${PREVIOUS_STYLE:-default}"
if [[ -e "$DEST" ]]; then
  mv "$DEST" "$STAGING/previous"
fi
if ! cp -a "$STAGING/theme" "$DEST"; then
  echo "Copy failed. Restore the theme from $BACKUPS/Default-Rounded-Popups.$STAMP" >&2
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
python3 "$ROOT/scripts/sync.py" record "$RADIUS" "$ACCENT"
if (( EFFECT )); then
  command -v kwriteconfig6 >/dev/null
  python3 - "$ROOT/kwin-effect.ini" "$CONFIG/kwinrc" <<'PYCODE'
import configparser, subprocess, sys
cfg = configparser.ConfigParser(interpolation=None)
cfg.optionxform = str
cfg.read(sys.argv[1])
for group in cfg.sections():
    for key, value in cfg[group].items():
        subprocess.run(["kwriteconfig6", "--file", sys.argv[2], "--group", group, "--key", key, value], check=True)
subprocess.run(["kwriteconfig6", "--file", sys.argv[2], "--group", "Plugins", "--key", "shapecornersEnabled", "true"], check=True)
PYCODE
  case "$RADIUS" in small) SIZE=12 ;; medium) SIZE=18 ;; large) SIZE=20 ;; esac
  kwriteconfig6 --file "$CONFIG/kwinrc" --group Round-Corners --key Size "$SIZE"
  kwriteconfig6 --file "$CONFIG/kwinrc" --group Round-Corners --key InactiveCornerRadius "$SIZE"
  echo "Effect settings saved. Install the matching KWin effect and enable it in Desktop Effects."
fi
if (( MOTION )); then
  if [[ -f "$CONFIG/kdeglobals" ]]; then
    cp -a "$CONFIG/kdeglobals" "$BACKUPS/kdeglobals.$STAMP"
    prune_backups "$BACKUPS/kdeglobals.*"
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
