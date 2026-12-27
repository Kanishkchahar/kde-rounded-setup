# Optional locally extracted development packages used for offline builds.
# Let an explicit CMAKE_PREFIX_PATH take precedence.
for package in build-deps vulkan-packages; do
  prefix="${XDG_CACHE_HOME:-$HOME/.cache}/kde-rounded-setup/$package/extracted/usr"
  if [[ -d "$prefix" ]]; then
    export CMAKE_PREFIX_PATH="${CMAKE_PREFIX_PATH:+$CMAKE_PREFIX_PATH:}$prefix"
  fi
done
unset package prefix
