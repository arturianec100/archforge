# Module: resource_formats

Contract only. Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- Cooked binary formats for meshes, skeletons, animation clips, textures and collision hulls. The cooker writes them; the runtime reads them. (confirmed)
- Typical scene: low-poly, thousands to tens of thousands of triangles per mesh; up to about one million for a few meshes. Open-world levels come early. (confirmed)
- Compressed textures are needed in v1, and PBR materials must be easy to add in game 2. (confirmed)
- Native textures are cooked per role: BC7 for colour and ORM, BC5 for normals and R+A masks, BC4 for R masks (ADR-035). Web textures are KTX2 files, transcoded in a worker (ADR-042). (decided 2026-12-31)
- Index width: 16 bits by default; 32 bits when a mesh has more than 65535 vertices, or when the editor forces it for that mesh. (confirmed)
- Float32 positions and UVs only by a manual flag set by the author. The cooker never switches format by itself. (confirmed)
- No mesh codec in the runtime. The cooker optimises vertex order for the GPU; the file stores plain quantized arrays. (confirmed)
- Zero-copy reading: a read returns views into the input bytes, not copies. Sections are 16-byte aligned, and the file holds no pointers. (confirmed)
- Every read goes through a bounds-checked reader; a corruption test covers truncated and damaged files. (confirmed)
- Progressive LOD is not in v1 (Q-032). (confirmed)
- A debug tail with names and statistics is written in dev builds only. (confirmed)

## Purpose
Defines the layout of cooked meshes, skeletons, clips, native textures and collision hulls; reads them as views; writes them from the cooker's data. Owns the cooked file header and its kinds.
It is NOT the Resource files (resource, ADR-037), NOT the decision which asset is loaded (resource_loader), NOT GPU objects, input layouts or upload (renderer), NOT shader packages (renderer), NOT file access (vfs), NOT vertex order optimisation or glTF import (cooker).

## Public API
- `CookedHeader`: magic, kind (Mesh, Skeleton, Clip, Texture, Hull), version of that kind (ADR-027), flags, section table. One header layout for every kind.
- `MeshView`: vertex count, index width (16 or 32 bits), AABB, UV range, index span, submesh table (index range and material slot index), and a list of `VertexStreamDesc`.
- `VertexStreamDesc`: attribute (Position, Normal, Tangent, Uv0, Color0, Joints0, Weights0), format (enum of plain formats, no GPU types), byte offset and stride. Renderer maps these to its input layouts.
- `SkeletonView`, `ClipView`: bone hierarchy, inverse bind matrices, keyframe tracks (float32 in v1).
- `TextureView`: width, height, mip count, sRGB flag, role (Colour, Orm, Normal, MaskRa, MaskR), payload format, and the mip chain bytes. Two-channel roles also carry their channel layout (Q-044).
- `HullView`: triangle array or convex hull vertex arrays, both stored by this module (not a Jolt binary format).
- Read functions: `read_mesh`, `read_skeleton`, `read_clip`, `read_texture(bytes)`, `read_hull`. Each returns `expected<View, FormatError>`.
- Write functions: `write_mesh`, `write_skeleton`, `write_clip`, `write_texture`, `write_hull`. Each takes the cooker's data type and returns bytes.
- `FormatError` (enum class): BadMagic, WrongKind, VersionMismatch, Truncated, BadSection, Misaligned, TooLarge.

## Consumer summary
For agents of modules that read cooked files (resource_loader, renderer) and of the cooker (writer).
- Readers return views into the bytes they were given. The bytes must stay alive while the view is used (B2).
- A web texture is a KTX2 file and is not read here: read_texture gives BadMagic for it. Web textures reach the renderer as blocks from texture_transcode (ADR-042).
- Positions and UVs are 16-bit fractions of the mesh's AABB and UV range; the renderer decodes them with the values in the header (B4, B5).
- Index width is in the header; the caller reads it, not the vertex count (B7).
- Native textures are never transcoded at run time; their payload is already in the format of their role (B10).
- Any malformed input gives a FormatError with no partial view (B1, B3, B16).
- Readers are pure and may be called from any thread once bytes are in memory.

## Threading model
Readers and writers are pure functions over bytes and plain data. They may run on any thread. File reads happen in resource_loader through vfs, on the loop thread (vfs B14). No thread is created by this module. Agrees with docs/constraints.md.

## Behavior rules
- B1: Every read goes through a bounds-checked reader. Reading past the end of the input gives Truncated and never reads outside the input.
- B2: Views point into the input bytes. A read copies no vertex, index or texel data.
- B3: A header with a wrong magic, kind or version gives BadMagic, WrongKind or VersionMismatch (ADR-027: the version is per kind).
- B4: Positions are unsigned 16-bit fractions of the AABB stored in the mesh header. The decode is min + q / 65535 × (max − min), done by the renderer's vertex stage (default).
- B5: UVs are unsigned 16-bit fractions of the UV range stored in the mesh header. The cooker warns when the range does not fit 16 bits at the texture's width (range ≤ 65535 / width); it never changes the format (default).
- B6: An attribute with the float32 flag is stored as three or two float32 values in the same stream. The flag is set by the author per mesh; it is not computed (confirmed).
- B7: Index width is 16 bits when the vertex count is at most 65535, otherwise 32 bits. The editor may force 32 bits for one mesh (confirmed).
- B8: Normals and tangents are octahedral 2×16-bit values. Tangents carry one sign byte for handedness (default).
- B9: A native texture file holds one payload, in the format of its role (ADR-035). A KTX2 file is refused with BadMagic; web textures are read by texture_transcode (ADR-042).
- B10: Texture payloads are stored in the format of their role (ADR-035 table in Design rules). The reader identifies the format and never converts it.
- B11: Every texture payload contains its full mip chain.
- B12: A texture whose width or height exceeds the limit of its target is refused by the cooker, not by the reader: 4096 px for web textures (ADR-042), 8192 px for native textures (default).
- B13: Skeletons, clips and their keyframes are float32 in v1 (confirmed). A quantized version is a new kind version.
- B14: The debug tail (names, source path, statistics) is written in dev builds only. Release files have no tail. A reader skips a tail it finds and never requires one (default).
- B15: Writers are deterministic: the same input gives the same bytes (default).
- B16: A file cut at any byte, or with any single damaged byte in its header or section table, gives a FormatError with no crash, no leak and no read outside the input. Tested on every fixture (default).
- B17: Sections are 16-byte aligned. A section that starts at another offset gives Misaligned (default).
- B18: The file holds no pointers. Section positions are offsets from the start of the file (ADR-037 writes no pointers either; default).
- B19: Skin weights are four 8-bit values per vertex; the writer normalises them to sum 255. Joints are four 8-bit indices into the skeleton (default).

## Design rules
- Native payloads by role (ADR-035): colour and ORM in BC7; normals and R+A masks in BC5; R masks in BC4. Web textures are KTX2 and are not in this module (ADR-042).
- sRGB is a payload variant: colour textures marked sRGB use the sRGB form of their format where the target has one (ADR-030). Presence of an sRGB variant per target is verify (the Radeon report lists it; the Adreno report does not).
- ORM is three channels: R occlusion, G roughness, B metallic (glTF layout).
- Two-channel roles (normal, R+A mask) keep their channels in the layout that TextureView carries; the layout per format is open (Q-044).
- Size reference for 1024 × 1024 without mips: BC7 1 MB; BC3 1 MB; BC5 1 MB; BC1 512 KB; ASTC 6×6 about 467 KB; ASTC 4×4 1 MB; ETC2 RGB 512 KB; ETC2 RGBA 1 MB.
- Vertex attribute formats (default): Position Unorm16×3 in the mesh AABB; Normal Oct16×2; Tangent Oct16×2 plus sign byte; Uv0 Unorm16×2 in the UV range; Color0 Unorm8×4; Joints0 Uint8×4; Weights0 Unorm8×4.
- Vertex order is optimised by the cooker. The file has no codec and no compressed vertex buffer.
- Compressed-texture payloads are not decoded or re-encoded by the runtime (ADR-035).
- The reader's span type and the view types hold no Diligent or GPU type.
- The debug tail is outside every section table entry, so release readers skip it by offset (B14).
- Section table entries: id (uint16), offset (uint32), size (uint32). Offsets are 16-byte aligned (B17).
- Integer types come from numtypes.h (ADR-012).
- Physics hulls are stored as this module's arrays, not as a Jolt binary (decided with resource_formats draft, confirmed).

## User messages
None.

## Test strategy
doctest, `tests/resource_formats_test.cpp` (ADR-010). No fakes: inputs are byte buffers in memory. Fixtures are small cooked files written by the writers, and golden bytes for one sample of each kind.
- Golden bytes for one mesh, texture, skeleton, clip and hull (B15).
- Round trip through write and read for every kind; a view's data equals the input data (B2).
- Views point inside the input buffer and start on a 16-byte boundary (B2, B17).
- Corruption corpus (B16): truncation at every byte offset and a single-byte flip at every header and section table byte; each gives a FormatError, and a sanitizer build reports no error.
- Bad magic, wrong kind and wrong version (B3).
- Native texture: the payload format per role matches the table (B10); a KTX2 file is refused with BadMagic (B9).
- Index width: 65535 vertices gives 16 bits; 65536 gives 32 bits; the forced flag gives 32 bits for a small mesh (B7).
- UV range warning: a 2048 px texture with range 1000 warns; a 32 px texture with range 1 does not. The format is unchanged in both (B5).
- Float32 flag gives float32 attributes and no other change (B6).
- Octahedral and 16-bit decode values against a reference table (B4, B8).
- A web texture of 4097 px width is refused by the cooker (B12, cooker test); the reader accepts a native payload of that size.
- Debug tail present in a dev write and absent in a release write; a reader accepts both (B14).
- Two writes of one input give equal bytes (B15). Section alignment violation gives Misaligned (B17). Offsets are not pointers (B18).
- Skin weights sum to 255 after writing (B19).
- Open gap: sanitizer checks for the corruption corpus run in the asan preset only (docs/lifecycle.md).

## Decisions
- Global ADRs followed: ADR-035 (native payloads, no runtime transcoding), ADR-036 (cooked names are ResourceIds, no extension), ADR-042 (web textures are KTX2 and are not read here), ADR-027 (version per kind), ADR-032 (cooked binary formats keep the reader's rule; they are not Resource files), ADR-015 (shaders are not in this module), ADR-030 (sRGB payload variants), ADR-012, ADR-009, ADR-010, ADR-026 (writes go through vfs in resource_loader and cooker).
- Module decisions, 2026-12-27 (no ADR): vertex formats and quantization; index width rule; float32 by author flag; no mesh codec; zero-copy views; SpanReader corruption corpus; debug tail in dev only; physics hulls in this module's arrays; texture size limits per target (B12).
- Open: Q-032 (progressive LOD, not in v1); Q-044 (channel layout of two-channel textures). Q-037 is closed (ADR-042); Q-033 is closed (ADR-035).
