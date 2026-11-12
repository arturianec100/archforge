#!/usr/bin/env bash
# Shared helpers. Source it, do not run it.
set -euo pipefail
shopt -u patsub_replacement 2>/dev/null || true   # bash 5.2: '&' must not be special in ${//}

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOTAL_CHARS=0
declare -A SEEN=()

# emit_file <path relative to repo root> [1 = optional: silent when missing]
emit_file() {
  local rel="$1" optional="${2:-0}" abs="$ROOT/$1"
  [[ -z "${SEEN[$rel]:-}" ]] || return 0
  SEEN[$rel]=1
  if [[ ! -f "$abs" ]]; then
    [[ "$optional" == 1 ]] || echo "warning: missing $rel" >&2
    return 0
  fi
  local chars; chars=$(wc -c < "$abs")
  TOTAL_CHARS=$((TOTAL_CHARS + chars))
  echo "~$((chars / 4)) tokens  $rel" >&2
  printf '<file path="%s">\n' "$rel"
  cat "$abs"
  printf '\n</file>\n\n'
}

# emit_block <label> < text   (call with process substitution, not a pipe)
emit_block() {
  local label="$1" text; text="$(cat)"
  TOTAL_CHARS=$((TOTAL_CHARS + ${#text}))
  echo "~$((${#text} / 4)) tokens  $label" >&2
  printf '<%s>\n%s\n</%s>\n\n' "$label" "$text" "$label"
}

report_total() {
  local tokens=$((TOTAL_CHARS / 4)) budget="${BRIEF_BUDGET:-20000}"
  echo "TOTAL ~${tokens} tokens (budget ${budget}; estimate = chars/4)" >&2
  if (( tokens > budget )); then echo "warning: over budget" >&2; fi
  return 0
}

# One line per stage file: its title and "Done when". Files starting with "_" (templates) are skipped.
emit_stage_index() {
  emit_block stage-index < <(
    for f in "$ROOT"/docs/roadmap/*.md; do
      [[ -f "$f" ]] || continue
      case "$(basename "$f")" in _*) continue ;; esac
      echo "$(basename "$f"): $(grep -m1 '^# ' "$f" || true)"
      grep -m1 '^\*\*Done when:\*\*' "$f" || true
    done
  )
}

# task_block <task-id>: the text of the task, from "## <id>:" to the next "## ".
task_block() {
  local id="$1" f="$ROOT/docs/roadmap/${1%%-*}.md"
  [[ -f "$f" ]] || { echo "error: $f not found" >&2; return 1; }
  awk -v id="$id" '/^## / { on = ($2 == id ":") } on { print }' "$f"
}

# task_field <task-id> <Field>: value after "**Field:**" on its line, without trailing spaces.
task_field() {
  task_block "$1" | sed -n "/^\*\*$2:\*\*/{s/^\*\*$2:\*\* *//;s/[[:space:]]*\$//;p;q}"
}
