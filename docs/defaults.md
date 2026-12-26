# Defaults

Read by chats only. Soft limit. One line per topic. The human edits it freely.

## Do not ask (standing "skip" of the human)
Do not ask about these and do not raise them as questions. Take the simplest option.
- Stable public API, API compatibility, deprecation policy: the engine has one user. Break freely.
- Versioning and migration of file, save and asset formats: change the format and its data together.
- Documentation, tutorials and examples for other people.
- Porting to platforms or compilers outside docs/constraints.md.
- Open questions marked `Status: not in v1` in docs/open-questions.md: do not raise them until the human opens them.
- Chunk and archive file names and layout inside a build (bundles): the simplest option per the bundles contract.
- Devices with neither ASTC nor ETC2 (for example old Mali-400 and Mali-T): not supported. No fallback texture format; the texture shows the placeholder and one log line is written (ADR-035).
- Apple devices: no test device exists. Texture paths are the same as for Android; no iOS-specific code or formats.
- Runtime creation of procedural textures: never. Procedural results are cooked from PNG (ADR-035).

## Chosen by default
A class of questions the human answered with "skip" / "default". The chat adds a line in the
same Delta and never raises that class again. Format: `<class of question> -> <what was chosen>`

- Timing limits: config key names and default values (max_frame_dt) -> key `max_frame_dt` in project config, default 250 ms.
- Unverified checks and unenforced conventions in module docs (eventloop open checks, clock owner rule) -> kept as written with "verify" or "convention" marks; not raised again.
- Index width of cooked meshes -> 16 bits; 32 bits when the mesh has more than 65535 vertices; the editor can force 32 bits per mesh (resource_formats).
- Position and UV quantization -> 16 bits; float32 only by a manual flag set by the author; the cooker warns when a mesh's UV range does not fit 16 bits at the texture's width, and never switches format by itself.
