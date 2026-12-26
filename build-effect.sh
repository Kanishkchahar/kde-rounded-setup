#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
BUILD="${XDG_CACHE_HOME:-$HOME/.cache}/kde-rounded-setup/kwin-effect-build"
PREFIX=/usr
X11=OFF
INSTALL=0
USER_EFFECT=0
TESTS=OFF
while (( $# )); do
  case "$1" in
    --x11) X11=ON ;;
    --prefix) PREFIX="${2:?Missing install prefix}"; shift ;;
    --install) INSTALL=1 ;;
    --test) TESTS=ON ;;
    --user) USER_EFFECT=1 ;;
    --remove-user) exec python3 "$ROOT/scripts/user-effect.py" --remove ;;
    --help) echo "Usage: ./build-effect.sh [--x11] [--prefix PATH] [--install | --user | --remove-user] [--test]"; exit 0 ;;
    *) echo "Unknown option: $1" >&2; exit 2 ;;
  esac
  shift
done
if [[ "$X11" == ON && ( "$TESTS" == ON || "$USER_EFFECT" == 1 ) ]]; then
  echo "User installation and the combined settings test require the Wayland build." >&2
  exit 2
fi
if (( USER_EFFECT && INSTALL )); then
  echo "Choose one installation target." >&2
  exit 2
fi
command -v cmake >/dev/null || { echo "Missing cmake" >&2; exit 1; }
cmake -S "$ROOT/vendor/KDE-Rounded-Corners" -B "$BUILD" \
  -DCMAKE_INSTALL_PREFIX="$PREFIX" -DKWIN_X11="$X11" -DBUILD_SHARED_LIBS=ON \
  -DROUNDED_SETUP_ROOT="$ROOT" -DROUNDED_SETUP_TESTS="$TESTS"
cmake --build "$BUILD" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-3}"
if [[ "$TESTS" == ON ]]; then
  "$BUILD/bin/test_transition"
  "$BUILD/bin/test_breeze_config"
  "$BUILD/bin/test_preview"
  "$BUILD/bin/test_surfaces"
  QT_PLUGIN_PATH="$BUILD/bin" "$BUILD/bin/test_setup"
fi
if (( USER_EFFECT )); then
  python3 "$ROOT/scripts/user-effect.py" "$BUILD"
  # Make the user-local plugin discoverable in the next Plasma session.
  python3 "$ROOT/scripts/plugin-path.py"
  python3 "$ROOT/scripts/migrate-panel.py"
elif (( INSTALL )); then
  cmake --install "$BUILD"
else
  echo "Built in $BUILD"
  echo "Install with: cmake --install \"$BUILD\""
  echo "Installing to system paths may require administrator privileges."
fi
