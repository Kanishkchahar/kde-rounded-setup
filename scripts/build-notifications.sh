#!/usr/bin/env bash
# Build only the notification applet against installed Plasma libraries.
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
if (( $# < 1 || $# > 2 )); then
    echo "Usage: bash scripts/build-notifications.sh /path/to/matching/plasma-workspace [--user]" >&2
    exit 2
fi
SOURCE="$(realpath "$1")"
MODE="${2:-}"
[[ -z "$MODE" || "$MODE" == --user ]] || { echo "Unknown option: $MODE" >&2; exit 2; }
BUILD="${XDG_CACHE_HOME:-$HOME/.cache}/kde-rounded-setup/notifications-build"
# Work on a private copy, leaving the supplied sources untouched.
mkdir -p "$BUILD/source/applets"
rm -rf -- "$BUILD/source/applets/notifications"
cp -a "$SOURCE/applets/notifications" "$BUILD/source/applets/notifications"
patch --batch -d "$BUILD/source" -p1 < "$ROOT/notifications/patches/plasma-workspace-notification-corners.patch"
patch --batch -d "$BUILD/source" -p1 < "$ROOT/notifications/patches/plasma-workspace-notification-timeout-offset.patch"
patch --batch -d "$BUILD/source" -p1 < "$ROOT/notifications/patches/plasma-workspace-notification-separate-style.patch"
patch --batch -d "$BUILD/source" -p1 < "$ROOT/notifications/patches/plasma-workspace-notification-preview-input.patch"
patch --batch -d "$BUILD/source" -p1 < "$ROOT/notifications/patches/plasma-workspace-notification-fade-in.patch"
patch --batch -d "$BUILD/source" -p1 < "$ROOT/notifications/patches/plasma-workspace-notification-master.patch"
source "$ROOT/scripts/build-paths.sh"
cmake --fresh -S "$ROOT/notifications" -B "$BUILD/build" \
    -DPLASMA_WORKSPACE_SOURCE="$BUILD/source" -DBUILD_TESTING=OFF
cmake --build "$BUILD/build" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-3}"
if [[ "$MODE" == --user ]]; then
    python3 "$ROOT/scripts/user-notifications.py" "$BUILD/build/bin/plasma/applets/org.kde.plasma.notifications.so"
fi
