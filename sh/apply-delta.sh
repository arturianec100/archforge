#!/usr/bin/env bash
# Usage: wl-paste | sh/apply-delta.sh      or: sh/apply-delta.sh patch.diff
# Applies a unified diff from a chat to the repository. Never commits.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."

tmp="$(mktemp)"; trap 'rm -f "$tmp"' EXIT
cat "${1:-/dev/stdin}" | sed '/^```/d' > "$tmp"      # drop markdown fence lines if copied by accident
if [[ -n "$(tail -c1 "$tmp")" ]]; then echo >> "$tmp"; fi   # patch must end with a newline

opts=(--recount --ignore-whitespace --whitespace=nowarn)
git apply "${opts[@]}" --check "$tmp"   # nothing is changed if this fails
git apply "${opts[@]}" "$tmp"
git status --short
echo "Applied. No commit needed yet; read 'git diff' when all parts are applied." >&2
