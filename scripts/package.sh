#!/usr/bin/env bash
# Package the same sources used by install.sh, including uncommitted development builds.
set -euo pipefail
archive="${1:-${XDG_CACHE_HOME:-$HOME/.cache}/kde-rounded-setup/kde-rounded-setup.tar.gz}"
mkdir -p -- "$(dirname -- "$archive")"
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
tar -C "$root" --exclude=__pycache__ --exclude='*.pyc' --exclude=.git \
    --transform='s,^,kde-rounded-setup/,' -czf "$archive" \
    README.md CHANGELOG.md install.sh assets docs notifications scripts tests vendor
echo "Created $archive"
