#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
SOURCE="$ROOT/vendor/KDE-Rounded-Corners"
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
    --help) echo "Usage: bash scripts/build-effect.sh [--x11] [--prefix PATH] [--install | --user | --remove-user] [--test]"; exit 0 ;;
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
source "$ROOT/scripts/build-paths.sh"
if [[ -f "$BUILD/CMakeCache.txt" ]]; then
  cached_source="$(sed -n 's/^CMAKE_HOME_DIRECTORY:INTERNAL=//p' "$BUILD/CMakeCache.txt")"
  if [[ -n "$cached_source" && ! "$cached_source/CMakeLists.txt" -ef "$SOURCE/CMakeLists.txt" ]]; then
    echo "Resetting CMake cache for the moved KWin effect source."
    rm -rf -- "$BUILD/CMakeFiles"
    rm -f -- "$BUILD/CMakeCache.txt"
  fi
fi
cmake -S "$SOURCE" -B "$BUILD" \
  -DCMAKE_INSTALL_PREFIX="$PREFIX" -DKWIN_X11="$X11" -DBUILD_SHARED_LIBS=ON \
  -DROUNDED_PROFILE_PREVIEWS=OFF -DROUNDED_SETUP_ROOT="$ROOT" -DROUNDED_SETUP_TESTS="$TESTS" \
  -DROUNDED_REQUIRE_PLASMA_BLUR="${ROUNDED_REQUIRE_PLASMA_BLUR:-OFF}"
# Release archives normalize timestamps. An in-place package upgrade can
# otherwise leave older objects looking newer than the new sources.
build_options=()
if [[ -f "$ROOT/VERSION" ]] && ! cmp -s "$ROOT/VERSION" "$BUILD/rounded-version"; then
  build_options+=(--clean-first)
fi
cmake --build "$BUILD" "${build_options[@]}" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-3}"
if [[ -f "$ROOT/VERSION" ]]; then
  cp "$ROOT/VERSION" "$BUILD/rounded-version"
fi
if [[ "$TESTS" == ON ]]; then
  "$BUILD/bin/test_transition"
  "$BUILD/bin/test_blur_passes"
  "$BUILD/bin/test_breeze_config"
  "$BUILD/bin/test_preview"
  "$BUILD/bin/test_surfaces"
  for scale in 1 1.25 1.5 1.75 2; do
    QT_SCALE_FACTOR="$scale" QT_PLUGIN_PATH="$BUILD/bin" "$BUILD/bin/test_setup"
  done
fi
if (( USER_EFFECT )); then
  python3 "$ROOT/scripts/user-effect.py" "$BUILD"
  python3 "$ROOT/scripts/migrate-panel.py"
  # Migrate an existing watcher without opting anyone into background sync.
  if [[ -L "${XDG_CONFIG_HOME:-$HOME/.config}/systemd/user/default.target.wants/kde-rounded-colors.path" ]]; then
    python3 "$ROOT/scripts/sync-service.py" enable
  fi
elif (( INSTALL )); then
  cmake --install "$BUILD"
else
  echo "Built in $BUILD"
  echo "Install with: cmake --install \"$BUILD\""
  echo "Installing to system paths may require administrator privileges."
fi
