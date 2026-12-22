#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
PREFIX="$HOME/.local"
BUILD="${XDG_CACHE_HOME:-$HOME/.cache}/kde-rounded-setup/kcm-build"
CONFIG="${XDG_CONFIG_HOME:-$HOME/.config}"
cmake -S "$ROOT/kcm" -B "$BUILD" -DCMAKE_INSTALL_PREFIX="$PREFIX" -DKDE_INSTALL_PLUGINDIR=lib/qt6/plugins
cmake --build "$BUILD"
cmake --install "$BUILD"
mkdir -p "$CONFIG/environment.d"
printf 'QT_PLUGIN_PATH=%s\n' "$PREFIX/lib/qt6/plugins${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}" > "$CONFIG/environment.d/kde-rounded-setup.conf"
echo "Installed Rounded Setup in System Settings. Log out and back in to refresh the session."
