# Unified-diff Deltas

Used by web chats only, when docs/lifecycle.md, section 5, chooses the diff kind.
Saved with `wl-paste | ./scripts/apply-delta.mjs` (or with a file argument).

Format: a diff Delta part is one message with ONE code block holding a unified diff.
The application is atomic per part: one wrong context line fails the whole part.

Rules:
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
- A whole rewrite of a short file is one hunk: every old line removed, every new line added.
- Fences: a triple of backticks inside content is written as the token that apply-delta.mjs turns
  back into three backticks. The outer code block stays as it is.
- Parts: one file in one part; a file is never split across parts. Default part size: 150 changed
  lines, or the size the human stated.

Why files are the default: wrong line counts, whitespace differences and context that differed by
one character made parts fail to apply, sometimes after a second try. Resending the diff cost more
tokens and human time than sending the new file. The diff is kept for Deltas that do not fit in one reply.
