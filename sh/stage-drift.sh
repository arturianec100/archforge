#!/usr/bin/env bash
# Usage: sh/stage-drift.sh <stage>   Shows what changed in docs and headers since the stage was checked.
source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"
stage="${1:?stage id, e.g. S2}"
hash="$(sed -n 's/^Checked against: *//p' "$ROOT/docs/roadmap/$stage.md" | head -n1)"
[[ -n "$hash" ]] || { echo "error: no 'Checked against' in $stage.md" >&2; exit 1; }
git -C "$ROOT" diff --stat "$hash"..HEAD -- docs '*.h'
