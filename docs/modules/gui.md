# Module: gui

Contract only, PARTIAL. Renamed from ui_rml (2026-12-22). Items in "Open items" are decided in the next dialogue. Headers and .cpp files are written from this doc only after it is complete.

## Requirements (from the human)
- Name: gui, renamed from ui_rml. Old names remain in ADR-030, ADR-031 and other docs until the rename pass (Open items, 13): confirmed.
- UI is DOM plus React-like, for web and games alike. Structure is C++, style is `.rcss`. No `.rml` files and no RmlUI DataModel: confirmed.
- RmlUI 6.3 is a submodule. RmlUI does layout and painting. gui implements RmlUI's RenderInterface over renderer's API. RmlUI's own backends are not used: confirmed.
- Elements support opacity, rounded corners, overflow and 2D transforms as browsers do. Filters, colour filters and backdrop-filter are not supported: confirmed.
- An element may draw with a `ui_shader` and its parameter values. The shader draws into the element's texture on one or two triangles. It is redrawn when a parameter changes, and every frame when the shader reads time: confirmed.
- Some textures load during play. An element with an unloaded texture is transparent; mounting does not wait: confirmed.
- DPR limits and comparison tolerances come from config, not code: confirmed.
- Input comes through input (ADR-013). gui receives input during every pause, except where input drops it: confirmed.
- Animation is done by bindings of element properties, sampled per frame on presentation_clock: confirmed. Whether RmlUI's CSS animations are also allowed: open.
- No widget library. gui provides primitives (element, text, image, scroll area). Widgets are app code: confirmed.
- Game 1 comes after the editor. Text input and the mobile keyboard are needed by the editor, not by Game 1: confirmed.
- Input capture by press: a press on an element that accepts the pointer belongs to gui until release, even if the pointer leaves. The keyboard belongs to gui while a text field has focus. The wheel belongs to gui over a scrolling element. The decision is made at the event, not on hover: confirmed. The rule is owned by input (ADR-032, pending).
- Game code does not check capture itself: confirmed.
- Each UI pack has an explicit manifest of its `.rcss`, fonts and first-show textures. The cooker checks that every reference is listed. A pack is mounted only after its preload Task finishes: confirmed (approach). Manifest format and owner: open.

## Purpose
Headless-first UI: the RmlUI adapter over renderer and input, the keyed DOM diff, property bindings, VirtualList and element shaders.
It is NOT observables (reactive state), NOT renderer (GPU work), NOT input (devices and the capture rule), NOT a widget library, NOT editor_panels, NOT the pack format (vfs or resource_loader).

## Public API
Not written. Provisional names, to be shaped in the next dialogue:
- `bind(element, property, binding_fn)`: a property binding. `binding_fn` is `move_only_function<Target(const Source&)>`, where Source is the value read and Target the property type (names confirmed). Returns a handle owned by the element.
- Sampled binding: reads a source each frame from a World and an entity through a read function. Holds no component reference.
- `VirtualList`: keyed rows, a row count and a row builder.
- Element shader: a `ui_shader` resource and its parameter values.

## Consumer summary
Provisional: the component part is open.
- Bindings and sampled bindings belong to their element or component. Their owner releases them (B11, B12).
- A closing World releases its sampled bindings (B11).
- A press that gui captures never reaches action state (B4).
- Mount a pack after its preload finishes. Until then its textures draw transparent (B2).
- Loop thread only (Threading model).

## Threading model
Loop thread only: RmlUI, bindings, the diff and input routing. Preload results arrive as vfs Task results on the loop thread (vfs B14).

## Behavior rules
- B1: All gui and RmlUI calls run on the loop thread.
- B2: An element whose texture is not loaded draws transparent. Mounting never waits.
- B3: LoadTexture returns only textures already loaded by a preload. A request for another texture is a check and gives an empty texture (default).
- B4: A press that gui captures does not reach action state until its release (confirmed; ADR-032 pending).
- B5: Keyboard events go to gui while a text field has focus (confirmed).
- B6: Wheel events go to gui while the element under the pointer scrolls (confirmed).
- B7: Hit testing uses the previous frame's layout, so a new element takes input from the next frame (default; to check by feel).
- B8: gui gets input during every pause. input's drop reasons still apply (confirmed).
- B9: Property bindings run once per frame in the effects stage (eventloop 88). A property is written only when the result differs from its last value (default).
- B10: Sampled bindings read presentation_clock time. A missing entity or component keeps the last value (confirmed, provisional).
- B11: A closing World (ecs WorldClosing) releases its sampled bindings (confirmed).
- B12: A property binding belongs to its element; a structural rebuild belongs to its component. Removing a subtree releases its bindings first, in one module function. Elements are removed only through that function (confirmed).
- B13: A binding function reads its source only through its argument and has no side effects (confirmed).
- B14: A binding function returns Target by value (confirmed).
- B15: RmlUI's elapsed time (SystemInterface::GetElapsedTime) is presentation_clock time, so UI animations keep running during a game pause (confirmed).
- B16: A dynamic child list needs a unique key on each child. A missing or duplicate key is a check. Fixed children match by position (confirmed).
- B17: The diff yields a list of operations. A test backend records them (confirmed).
- B18: VirtualList mounts only rows that intersect its visible area, plus a margin from config (margin key: open).
- B19: An element shader is redrawn when its parameters change, and every frame when it reads the Clock argument (confirmed; matches shader_gen B23).
- B20: Filter hooks (CompileFilter, SaveLayerAsMaskImage) are not implemented. They return zero and log once (default).

## Design rules
- No `.rml`, no DataModel, no subclass of Rml::Element. A subclass is added only if a case cannot be closed by B12 (confirmed).
- The adapter implements RmlUI's RenderInterface over renderer. LoadTexture reads the preload cache. Element shaders use CompileShader and RenderShader (RmlUI 6.3 hooks, checked in the headers).
- Layout runs in dp. The dp scale comes from platform's physical size and ratio (platform B14, B21) (default; verify against RmlUI's density setting).
- RequestNextUpdate and GetNextUpdateDelay drive on-demand rendering (default).
- Mobile keyboard: SystemInterface::ActivateKeyboard and DeactivateKeyboard are the hooks. Their implementation is designed with the editor (Open items, 6).

## Open items (the next dialogue)
1. Component authoring: syntax (builders, class with render, operator forms, designated initializers, compile-time tree, coroutines) and local state (none, or an observable per instance tied to position or key). Settled: every read in render is tracked, React style; dynamic children are keyed (B16); structure comes from observables.
2. Lifetime of event handlers and rules for captured lambdas.
3. Manifest format and owner module (vfs or resource_loader).
4. Clip mask and scissor: renderer.md has neither in its Public API. Rounded overflow under a transform needs one. Renderer change, not yet made.
5. One RmlUI context per window, or per RenderView.
6. Text input and mobile keyboard (designed with the editor).
7. Whether RmlUI CSS animations are allowed next to bindings.
8. VirtualList margin: config key name and default.
9. Clipboard calls (SystemInterface::SetClipboardText and GetClipboardText): owner module.
10. SetMouseCursor: mapping of cursor names to input's cursor modes.
11. Font subsetting (Unseen 2): Q-026 in open-questions.md, not blocking.
12. ADR-032 (input capture), written together with the input.md change.
13. Rename ui_rml and rml_ui to gui in: decisions.md (ADR-030, ADR-031, index), observables.md, input.md, eventloop.md (effects stage), renderer.md (consumer list), shader_gen.md (B18 and Requirements), materials.md (consumer summary).
14. docs/libs/rmlui.md: RmlUI is non-trivial to use (rule 10), so it gets a lib doc.

## Test strategy
doctest (ADR-010), in tests/gui_test.cpp. Fakes: renderer's Null backend (renderer B2), input's FakeInputSource (input.md), an ecs World with WorldClosing, an in-memory vfs, and a test clock for presentation time.
- Keyed insert at the start of a list: one create, no moves of other rows (B16, B17).
- A missing or duplicate key is a check (B16).
- Bindings write only on change (B9). A missing entity keeps its value (B10). WorldClosing releases sampled bindings (B11).
- Removing a subtree releases its bindings before removal (B12).
- Press capture: the press stays with gui after the pointer leaves, and action state stays empty for it (B4). Keyboard with text focus (B5). Wheel over a scrolling element (B6). Input during pause (B8).
- An unloaded texture draws transparent, and LoadTexture does not wait (B2, B3).
- Animation time is unaffected by a simulation pause (B15).
- VirtualList of 5000 rows mounts only the visible rows plus margin (B18).
- Element shader redraw conditions (B19). Filter hooks return zero and log once (B20).
Not in doctest: image comparison across backends, hit-test feel, keyboard behaviour on mobile browsers, scroll smoothness. These are checked by a tool or by hand.

## Decisions
- Global: ADR-007, ADR-009, ADR-010, ADR-013, ADR-014, ADR-030, ADR-031.
- Pending: ADR-032 (input capture), Q-026 (font subsetting).
- Module decisions: no `.rml`, no DataModel, no widget library, no Rml::Element subclass.
