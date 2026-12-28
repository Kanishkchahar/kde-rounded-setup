#!/usr/bin/env bash
# Stage a clean source tree. The streaming tour stays on GitHub Pages.
set -euo pipefail
archive="${1:-${XDG_CACHE_HOME:-$HOME/.cache}/kde-rounded-setup/kde-rounded-setup.tar.gz}"
mkdir -p -- "$(dirname -- "$archive")"
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
stage="$(mktemp -d)"
trap 'rm -rf -- "$stage"' EXIT
tree="$stage/kde-rounded-setup"
mkdir "$tree"
tar -C "$root" --exclude=__pycache__ --exclude='*.pyc' --exclude=.git \
    --exclude=docs/desktop-tour.mp4 --exclude=docs/images/desktop-tour.webp \
    --exclude=docs/index.html -cf - \
    VERSION README.md CHANGELOG.md install.sh assets docs notifications scripts tests vendor packaging |
  tar -C "$tree" -xf -
sed -i 's|docs/images/desktop-tour.webp|docs/images/desktop-tour-poster.jpg|g;s|Animated excerpts|Still frame|g' "$tree/README.md"
tar -C "$stage" --sort=name --mtime="@${SOURCE_DATE_EPOCH:-0}" --owner=0 --group=0 \
    --numeric-owner --mode='u+rwX,go+rX,go-w' -cf - kde-rounded-setup | gzip -n > "$archive"
echo "Created $archive"
