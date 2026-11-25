# Unified-diff Deltas (saved, not used now)

Not used by chats at the moment. Kept for a possible return to diffs.
The current Delta format (whole files) is in docs/lifecycle.md, section 5.

Format: a Delta part is one message with ONE code block holding a unified diff.
Applied with `wl-paste | ./scripts/apply-delta.mjs` (or with a file argument).
The application is atomic per part: one wrong context line fails the whole part.

Rules that were in force:
- Standard git diff: `diff --git a/<path> b/<path>`, then `---` / `+++`, then hunks starting with `@@`.
  Paths are relative to the repository root.
- New file: `new file mode 100644`, `--- /dev/null`, `+++ b/<path>`, all lines start with `+`.
  Deleted file: `deleted file mode 100644`, `--- a/<path>`, `+++ /dev/null`, all lines start with `-`.
- Each hunk has at least 3 lines of context before and after, copied exactly from the brief
  or from an earlier part of the same Delta. Never invent context.
- Line numbers in `@@` may be approximate, but the start line must not be 1 (or 0) unless the
  hunk really is at the start of the file.
- Keep trailing double spaces of markdown lines.
- Changes of existing files are hunks; full text only for new files.
- Fences: three backticks inside file content are written as the token ```.
- Parts: default 150 changed lines; one file in one part.

Why it was dropped: wrong line counts, whitespace differences and context that differed by one
character made parts fail to apply, sometimes after a second try. Resending the diff cost more
tokens and human time than sending the new file.
