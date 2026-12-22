#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
for cmd in python3 plasma-apply-desktoptheme kwriteconfig6; do
  command -v "$cmd" >/dev/null || { echo "Missing dependency: $cmd" >&2; exit 1; }
done
if command -v systemctl >/dev/null && systemctl --user is-enabled kde-rounded-colors.path >/dev/null 2>&1; then
  python3 "$ROOT/scripts/sync-service.py" disable
fi
python3 "$ROOT/scripts/state.py" restore
