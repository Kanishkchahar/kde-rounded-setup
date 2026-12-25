#!/usr/bin/env bash
# Compatibility entry point: there is now one combined settings panel.
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
exec "$ROOT/build-effect.sh" --user "$@"
