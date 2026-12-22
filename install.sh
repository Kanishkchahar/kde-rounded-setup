#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
for arg in "$@"; do
  case "$arg" in
    --effect|--minimal-motion|--glass) ;;
    --help) echo "Usage: ./install.sh [--effect] [--minimal-motion] [--glass]"; exit 0 ;;
    *) echo "Unknown option: $arg" >&2; exit 2 ;;
  esac
done
EFFECT=0
MOTION=0
GLASS=0
for arg in "$@"; do
  case "$arg" in
    --effect) EFFECT=1 ;;
    --minimal-motion) MOTION=1 ;;
    --glass) GLASS=1 ;;
  esac
done
for cmd in plasmashell plasma-apply-desktoptheme python3 kreadconfig6; do
  command -v "$cmd" >/dev/null || { echo "Missing dependency: $cmd" >&2; exit 1; }
done
VERSION="$(plasmashell --version)"
if [[ ! "$VERSION" =~ ([0-9]+)\.([0-9]+) ]] || (( BASH_REMATCH[1] < 6 )); then
  echo "This theme requires Plasma 6 or newer. Detected: $VERSION" >&2
  exit 1
fi
if (( EFFECT || MOTION || GLASS )); then
  command -v kwriteconfig6 >/dev/null || { echo "Missing kwriteconfig6" >&2; exit 1; }
  command -v kreadconfig6 >/dev/null
fi
DATA="${XDG_DATA_HOME:-$HOME/.local/share}"
CONFIG="${XDG_CONFIG_HOME:-$HOME/.config}"
STAMP="$(date +%Y%m%d-%H%M%S)"
DEST="$DATA/plasma/desktoptheme/Default-Rounded-Popups"
mkdir -p "$DATA/plasma/desktoptheme" "$CONFIG"
if [[ -e "$DEST" ]]; then
  cp -a "$DEST" "$DEST.backup-$STAMP"
fi
if [[ -f "$CONFIG/kwinrc" ]]; then
  cp -a "$CONFIG/kwinrc" "$CONFIG/kwinrc.rounded-backup-$STAMP"
fi
STAGING="$(mktemp -d)"
trap 'python3 -c "import shutil,sys; shutil.rmtree(sys.argv[1], ignore_errors=True)" "$STAGING"' EXIT
cp -a "$ROOT/plasma/Default-Rounded-Popups" "$STAGING/theme"
python3 "$ROOT/scripts/adapt-colors.py" "$STAGING/theme"
if [[ -e "$DEST" ]]; then
  mv "$DEST" "$STAGING/previous"
fi
if ! cp -a "$STAGING/theme" "$DEST"; then
  echo "Copy failed. Restore the theme from $DEST.backup-$STAMP" >&2
  if [[ -e "$STAGING/previous" ]]; then mv "$STAGING/previous" "$DEST"; fi
  exit 1
fi
plasma-apply-desktoptheme Default-Rounded-Popups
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
  echo "Effect settings saved. Install the matching KWin effect and enable it in Desktop Effects."
fi
if (( MOTION )); then
  if [[ -f "$CONFIG/kdeglobals" ]]; then
    cp -a "$CONFIG/kdeglobals" "$CONFIG/kdeglobals.rounded-backup-$STAMP"
  fi
  kwriteconfig6 --file "$CONFIG/kdeglobals" --group KDE --key AnimationDurationFactor 0.75
  echo "Minimal animation speed saved. Some applications may require a new session."
fi
if (( GLASS )); then
  if [[ -f "$CONFIG/kwinrc" ]]; then
    cp -a "$CONFIG/kwinrc" "$CONFIG/kwinrc.glass-backup-$STAMP"
  fi
  kwriteconfig6 --file "$CONFIG/kwinrc" --group Plugins --key blurEnabled true
  if command -v qdbus6 >/dev/null && qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect blur 2>/dev/null | grep -q true; then
    echo "KWin blur enabled."
  else
    echo "Blur saved. Enable Blur in Desktop Effects if it is not active."
  fi
fi
