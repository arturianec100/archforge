#!/usr/bin/env bash
# Usage: sh/task-pack.sh <skill> <task-id> [extra text]
# Builds the pack for a strong browser chat that replaces the agent.
# Skills: implement | write-tests | review-task | revise
# For review-task and revise, run `git add -N <new files>` first so they show in the diff.
source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"

skill="${1:?skill: implement | write-tests | review-task | revise}"
id="${2:?task id, e.g. S1-T03}"; shift 2
args="$id${*:+ $*}"
skill_file="$ROOT/.agents/skills/$skill/SKILL.md"
[[ -f "$skill_file" ]] || { echo "error: no skill $skill" >&2; exit 1; }
[[ -n "$(task_block "$id")" ]] || { echo "error: task $id not found" >&2; exit 1; }

# The task must be prepared: Read and Touch are filled (not empty, not TODO).
read_paths="$(task_field "$id" Read)"
touch_paths="$(task_field "$id" Touch)"
for value in "$read_paths" "$touch_paths"; do
  if [[ -z "$value" || "$value" == TODO* ]]; then
    echo "error: task $id is not prepared (Read or Touch is empty or TODO): run /prepare-stage ${id%%-*} first" >&2
    exit 1
  fi
done

cat <<'EOF'
You replace a coding agent, but you cannot run commands or see the repository.
Everything you need is below. These rules win over the request text when they conflict:
- Send every file you create or change COMPLETE (never a diff), as:
  <file path="relative/path">complete content</file>
- Send only files from the task's "Touch" field. If the request says to change
  no files, send none.
- You cannot build or run tests. In the report write "not run" for Build and Tests,
  and check acceptance criteria by reading the code.
- After the files, give the report in the format of reports.md.

EOF

emit_file AGENTS.md
emit_file docs/conventions.md
emit_file docs/reports.md

for f in ${read_paths//,/ }; do emit_file "$f"; done
for f in ${touch_paths//,/ }; do emit_file "$f" 1; done   # current content of files to change

if [[ "$skill" == review-task || "$skill" == revise ]]; then
  emit_block diff < <(git -C "$ROOT" diff HEAD)
fi

emit_block task < <(task_block "$id")

body="$(awk '/^---$/ && n < 2 { n++; next } n >= 2' "$skill_file")"
body="${body//\$ARGUMENTS/$args}"
emit_block request <<< "$body"

report_total
