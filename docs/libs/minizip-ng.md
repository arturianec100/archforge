# Lib: minizip-ng

Rules for using the library, not why we chose it (see ADR). Status: candidate, verify.

**Source:** thirdparty/minizip-ng (git submodule)
**Pinned:** not yet (set with the first spike; verify the version and tag)
**Status:** candidate        **Link:** bundles.md (Requirements), Q-028 (zlib context)

## What we use it for
Reading and writing ZIP archives on all platforms. Used by bundles (reader: the desktop archive
through a file stream, the web chunks through a memory buffer) and by cooker (writer, all entries zstd).

## Usage rules
- Do: read and write ZIP only through this library. The engine has no hand-written ZIP parser or writer.
- Do: write every entry with zstd (ZIP method 93). Reject any other method on read (bundles B18).
- Do: read an entry by name through the central directory, one entry at a time (bundles B15, B16).
- Do: enable the CRC check on read and treat a mismatch as Corrupt (bundles B19).
- Do: use a memory stream on web and a file stream on desktop (bundles Design rules).
- Do not: build the deflate or zlib methods into the web build (Q-028).
- Do not: call the library from more than one thread at a time. Desktop calls run on the io thread only (bundles B17).
- Do not: write an archive in place. The cooker writes to a temporary file and renames it, so an interrupted
  build never leaves a half archive (verify).

## Minimal example
Not written. Written after the spike: open a ZIP built by cooker, list its central directory, read one zstd
entry by name through a memory stream, and check the CRC.

## Known pitfalls
- To be filled after the spike: ZIP64 limits for archives over 4 GB (verify), and the size of the central
  directory for an archive with thousands of entries (verify).
- To be filled after the spike: the default build may enable deflate; confirm that it is off in the web build.

## Build notes
- Static library, linked into desktop and web builds.
- Options to set (verify the names in the pinned version): zstd on, deflate off, bzip2 off, lzma off,
  PKWARE and AES encryption off, zlib not used in the web build.
- Emscripten: the file stream uses POSIX calls; it is not compiled into the web build (desktop only, verify).

## Verified
Not verified. Candidate chosen in chat (2026-12-26): minizip-ng on both platforms. The license (Zlib, verify),
the option names, the wasm size with zstd only (Q-028) and the zlib dependency are to be measured by a spike.
