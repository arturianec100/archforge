#!/usr/bin/env bash
# Usage: sh/brief.sh <type> [names...]
# Recipe line syntax (sh/recipes/<type>.txt):
#   path             file, warn if missing
#   ?path            file, silent if missing
#   '@' in a path    repeated once per name given on the command line (skipped if no names)
#   @stage-index     one line per stage file
#   # comment
source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"

type="${1:?type: architecture | roadmap | spike}"; shift
recipe="$ROOT/sh/recipes/$type.txt"
[[ -f "$recipe" ]] || { echo "error: no recipe $recipe" >&2; exit 1; }

while IFS= read -r line || [[ -n "$line" ]]; do
  line="${line%%#*}"
  line="${line//[[:space:]]/}"
  [[ -n "$line" ]] || continue
  optional=0
  if [[ "$line" == \?* ]]; then optional=1; line="${line#\?}"; fi
  if [[ "$line" == "@stage-index" ]]; then emit_stage_index; continue; fi
  if [[ "$line" == *@* ]]; then
    for name in "$@"; do emit_file "${line//@/$name}" "$optional"; done
  else
    emit_file "$line" "$optional"
  fi
done < "$recipe"
report_total
