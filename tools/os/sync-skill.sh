#!/bin/sh
# Compatibility entry point; the generator lives in sync_skill.py.
#   sh tools/os/sync-skill.sh          # rewrite the skill
#   sh tools/os/sync-skill.sh --check  # CI / pre-commit
set -eu
exec python3 "$(cd "$(dirname "$0")" && pwd)/sync_skill.py" "$@"
