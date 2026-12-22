#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
BUILD="${XDG_CACHE_HOME:-$HOME/.cache}/kde-rounded-setup/kwin-effect-build"
PREFIX=/usr
X11=OFF
INSTALL=0
while (( $# )); do
  case "$1" in
    --x11) X11=ON ;;
    --prefix) PREFIX="${2:?Missing install prefix}"; shift ;;
    --install) INSTALL=1 ;;
    --help) echo "Usage: ./build-effect.sh [--x11] [--prefix PATH] [--install]"; exit 0 ;;
    *) echo "Unknown option: $1" >&2; exit 2 ;;
  esac
  shift
done
command -v cmake >/dev/null || { echo "Missing cmake" >&2; exit 1; }
cmake -S "$ROOT/vendor/KDE-Rounded-Corners" -B "$BUILD" \
  -DCMAKE_INSTALL_PREFIX="$PREFIX" -DKWIN_X11="$X11" -DBUILD_SHARED_LIBS=ON \
  -DROUNDED_SETUP_ROOT="$ROOT"
cmake --build "$BUILD" --parallel
if (( INSTALL )); then
  cmake --install "$BUILD"
else
  echo "Built in $BUILD"
  echo "Install with: cmake --install \"$BUILD\""
  echo "Installing to system paths may require administrator privileges."
fi
