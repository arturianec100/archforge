# Edit Deltas

Format of the edit kind of a Delta (docs/lifecycle.md, section 5). Saved with
`wl-paste | ./scripts/apply-edits.mjs`.

An edit changes text in files that already exist. New files, and files changed in most of their
lines, are FILE blocks of a files Delta. Nothing here uses line numbers: each anchor is found by
its text. The script prints file line numbers in its own messages; they never go into a Delta.

## Shape

One reply holds one code block with one EDIT section per file:

    === EDIT docs/reports.md ===
    >>> OLD
    - first item
    >>> NEW
    - first item, revised
    >>> END

    >>> AFTER
    - second item
    >>> NEW
    - inserted after the second item
    >>> END

    >>> BEFORE
    ## Next section
    >>> NEW
    Text inserted before the heading.
    >>> END

    >>> OLD
    - obsolete item
    >>> NEW
    >>> END
    === END EDIT ===

## Operations

- Replace: OLD, then NEW with the new lines.
- Delete: OLD, then NEW with no lines between NEW and END.
- Insert after a line: AFTER with the anchor lines, then NEW with the lines to insert.
- Insert before a line: BEFORE, same form. To insert at the start of a file, anchor on its first line.

## Rules

- OLD, AFTER and BEFORE copy whole lines exactly: spaces, blank lines and trailing spaces included.
- An anchor must match exactly one place in the file at that moment. Zero matches, or several, refuse
  the whole reply. The script then prints the similar lines it found. Fix the anchor from those lines,
  using the file text the chat has, never from memory. The script never applies a fuzzy match.
- Blocks apply in order; each one sees the file as the blocks before it left it.
- One EDIT section per file. A path appears once in a Delta. The file must already exist.
- OLD may not equal NEW. AFTER and BEFORE need at least one line in NEW.
- A content line that starts with three backticks is written with the fence token
  (docs/lifecycle.md, section 5).
- A content line whose trimmed text starts with three `>` characters is written with the token
  @@ARROW@@ in front of the line; the script restores the `>>>`.
- A line that trims to `=== END EDIT ===`, or starts with `=== EDIT `, cannot be content.
- Files use LF line endings. A CRLF file is refused.
- `--dry-run` checks the reply and lists the position of each block without writing anything.
- A reply is saved whole or not at all. If it fails, the chat resends that part, corrected,
  under the same part number.
