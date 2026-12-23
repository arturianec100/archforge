# Module: gui

Contract, partial. Renamed from ui_rml and rml_ui (2026-12-22). The open items of the design report are decided in "Decisions taken" (2026-12-23, item 8 amended 2026-12-24). The postponed items there do not block implementation. Headers and .cpp files are written from this doc and from docs/code_sketches/gui.md. Limit: 200 lines.

## Requirements (from the human)
- Name: gui. Structure is C++; static styles are `.rcss` files; values that bindings change are set in C++ (confirmed, 2026-12-23).
- No `.rml` files and no RmlUI DataModel: confirmed.
- RmlUI 6.3 is a submodule. RmlUI does layout and painting; gui implements its RenderInterface over renderer. RmlUI's own backends are not used: confirmed.
- Elements support opacity, rounded corners, overflow and 2D transforms as browsers do. Filters, colour filters and backdrop-filter are not supported: confirmed.
- An element may draw with a `ui_shader` and its parameter values. It is redrawn when a parameter changes, and every frame when the shader reads time: confirmed.
- An element with an unloaded texture is transparent; mounting does not wait: confirmed.
- Textures in this version: only those of a UI pack, preloaded before the pack mounts. Loading on demand is the later option (confirmed, option A; revisit in Decisions taken).
- Several gui contexts may exist in one process (game, editor preview). `store<T>()` reads the context of the current render scope: confirmed (option B, 2026-12-23).
- DPR limits and comparison tolerances come from config, not code: confirmed. Layout values of a component (for example a list margin) come from the component, not from config (Decisions taken, item 8).
- Input comes through input (ADR-013). gui receives input during every pause, except where input drops it: confirmed.
- Input capture: a press on an element that accepts the pointer belongs to gui until release; the keyboard while a text field has focus; the wheel over a scrolling element. Decided at the event. Game code does not check capture: confirmed. Rule owner: input (input B38, B39).
- Animation is done by bindings sampled per frame on presentation_clock: confirmed. CSS animations: see Decisions taken, item 7.
- No widget library: gui provides primitives. Widgets are app code: confirmed.
- Game 1 comes after the editor. Text input and the mobile keyboard are needed by the editor first: confirmed.
- Each UI pack has a manifest of its `.rcss` files, fonts and textures, read by gui. The cooker checks that every reference is listed. A pack mounts only after its preload Task finishes: confirmed (format and owner in Decisions taken, item 3).

## Purpose
Headless-first UI: the RmlUI adapter over renderer and input, keyed DOM diff, property bindings, VirtualList, element shaders, and UI packs with their textures.
It is NOT observables (reactive state; gui uses it), NOT renderer (GPU work; UI clip stack and layers are renderer B31 to B34), NOT input (devices; the capture decision is input B38), NOT a widget library, NOT editor_panels.

## Public API
Provisional names from the design report. Code shapes are in docs/code_sketches/gui.md; they are not the contract.
- `Context`: one gui context, one per window (Decisions taken, item 5). Owns one observables Graph, the stores created through `store<T>()`, one RmlUI context and the packs mounted in it.
- `RenderScope`: RAII object. While it lives, its Context is current for `store<T>()` and for creating bindings. Render functions run inside one.
- `store<T>()`: the T of the current Context, created on first use. Stores are default-constructible classes of observables.
- `bind(element, property, fn)`: property binding. `fn` returns a Property or nullopt. The handle belongs to the element.
- Sampled binding: reads a source each frame from a World and an entity through a read function. It holds no component reference.
- Node builders: `element`, `text`, `when`, shorthands (`margin`, `padding`, `inset`, `radius`), attributes, key, class and id. A Node is a temporary value.
- `VirtualList`: keyed rows, a row count, a row builder and `margin_dp` (default 64 dp).
- Element shader: a `ui_shader` resource and its parameter values (shader_gen).
- `UiPack`: manifest, preload Task, mount and unmount (Decisions taken, item 3; B28).

## Consumer summary
For the app and the editor, which create gui contexts.
- Create one Context per window. Run render code only inside a RenderScope of that Context (B21).
- `store<T>()` is valid only in render code. Bindings and handlers capture copies of observables and never call `store<T>()`.
- A binding belongs to its element; a sampled binding belongs to its component. Removing a subtree releases its bindings first (B12).
- Mount a pack after its preload Task finishes. Until then its textures draw transparent (B2).
- A press that gui captures never reaches action state (B4).
- Event handlers must not change the tree. They queue a command (B24). A handler may capture copies of observables and values (B25).
- Loop thread only (Threading model).

## Threading model
Loop thread only: RmlUI, bindings, the diff, input routing, scopes, `store<T>()` and pack mounts. Preload results arrive as vfs Task results on the loop thread (vfs B14).

## Behavior rules
- B1: All gui and RmlUI calls, scope changes and store access run on the loop thread.
- B2: An element whose texture is not loaded draws transparent. Mounting never waits.
- B3: The texture loader returns only textures of a preloaded pack. Any other texture is a check failure and an empty texture (confirmed option A).
- B4: A press that gui captures does not reach action state until its release (confirmed; rule owner input, input B38).
- B5: Keyboard events go to gui while a text field has focus (confirmed).
- B6: Wheel events go to gui while the element under the pointer scrolls (confirmed).
- B7: Hit testing uses the previous frame's layout; a new element takes input from the next frame (default; check by feel).
- B8: gui receives input during every pause. input's drop reasons still apply (confirmed).
- B9: Property bindings run once per frame in the effects stage. A property is written only when its result differs from its last value (default).
- B10: Sampled bindings read presentation_clock time. A missing entity or component keeps the last value (confirmed).
- B11: A closing World (ecs WorldClosing) releases its sampled bindings (confirmed).
- B12: Removing a subtree releases its bindings first, then removes the element, releases its event sink and its collection record. Elements are removed only through one module function (confirmed).
- B13: A binding function reads its source only through its argument and has no side effects (confirmed).
- B14: A binding function returns its target type by value (confirmed).
- B15: RmlUI's elapsed time is presentation_clock time, so UI animations keep running during a game pause (confirmed).
- B16: A dynamic child list needs a unique key on each child. A missing or duplicate key is a check failure. Fixed children match by position (confirmed).
- B17: The diff yields a list of operations, which a test backend records (confirmed).
- B18: VirtualList mounts only rows that intersect its visible area, plus its `margin_dp` argument (default 64 dp) (Decisions taken, item 8).
- B19: An element shader is redrawn when its parameters change, and every frame when it reads the Clock argument (confirmed; matches shader_gen B23).
- B20: Filter hooks (CompileFilter, SaveLayerAsMaskImage) return zero and log once (default).
- B21: `store<T>()` outside a RenderScope returns a detached default T, and `check` reports it. A second RenderScope opened on a thread while one is open is a check failure; the inner scope does nothing (default; ADR-007 departure).
- B22: Two Contexts are isolated: the stores, bindings and textures of one never change the other (default).
- B23: Frame order: (1) the ECS-to-gui bridge writes values and collection inserts; (2) effects: render builds nodes and bindings queue operations; (3) the diff applies the operations in queue order; (4) collection removals run from the command queue; (5) RmlUI Update, then Render. An operation for an element removed in the same frame is dropped (verify).
- B24: Event handlers never change the tree. They queue a command that step 4 of B23 applies (confirmed by the report, section 1.10).
- B25: A handler lives until its element is removed. It may capture copies of observables and plain values; it never captures a reference to a local or to a store (Decisions taken, item 2).
- B26: Version 1 has no text fields. The keyboard activation hooks of RmlUI do nothing, and the clipboard calls do nothing (Decisions taken, items 6 and 9).
- B27: Version 1 ignores cursor shape requests (Decisions taken, item 10).
- B28: Textures belong to their pack. Unmount removes the pack's textures after its elements are removed (B12). There is no reference count (Decisions taken, item 13).
- B29: Without renderer's UI clip stack or layers (renderer B32, B33; read from Capabilities), gui clips overflow by scissor rectangle only and logs one check per Context. Rounded overflow is rectangular until renderer provides them (Decisions taken, item 4).

## Design rules
- No `.rml`, no DataModel, no subclass of Rml::Element. A subclass is added only if B12 cannot express a case.
- The RenderInterface adapter reads textures from the packs' preload cache only (B3, B28). Element shaders use CompileShader and RenderShader. Clip and layer calls use renderer's UI pass when Capabilities report them (B29).
- One RmlUI context per gui Context (Decisions taken, item 5).
- Layout runs in dp. The dp scale comes from platform's physical size and ratio (platform B14) (default; verify against RmlUI's density setting).
- RequestNextUpdate and GetNextUpdateDelay drive on-demand rendering (default).
- Event handlers: one sink per element, handlers sorted by event id. A change of handlers updates listeners by id, without recreating the sink. The listener lives until OnDetach.
- Text is created through the text instancer. SetText runs only when the value changes. Auto layout is not suppressed.
- Property values: constants are Property values; a binding returns optional<Property>, and nullopt removes the property. Shorthands are one reaction each.
- Tags are entt::hashed_string, computed at compile time. Names are registered at startup; a collision is a check failure at registration (ADR-028; verify ENTT_ID_TYPE).
- `src` is a constant path with a version. It is resolved in the packs' texture set (B3). The version keeps RmlUI's cache from returning an old texture (verify).
- Components keep no state of their own. Per-instance UI state (expanded, selected) is a field of the store entry under the element's key; a removed key removes its state (Decisions taken, item 1).
- Layout constants of a component (such as a list margin) belong to that component: a component argument with a default in its code. No config key holds them (Decisions taken, item 8).
- CSS animations are for visual state only (hover, focus, fades). A property that a binding writes is never animated by CSS (Decisions taken, item 7).
- Pack manifest: res://ui/<pack>/pack.json (Decisions taken, item 3). It is read through serialization; JSON in dev builds, CBOR in release; its root carries an integer version (ADR-027).
- Input capture: gui registers one UiCapture per window through input (input B39). Its answers reflect the previous frame's layout (B7).
- ADR-007 departure: the departed state is the current Context, held by RenderScope. Passing it by reference fails, because component signatures are fixed (`Node name(args...)`). The scope opens in RenderScope's constructor and closes in its destructor, on the loop thread. Tests create a Context and open a scope; a second Context is installed the same way. Outside a scope, B21 applies.
- RmlUI names are written with the Rml:: prefix in gui code. Platform's Event and RmlUI's Event are different types.

## Test strategy
doctest, tests/gui_test.cpp (ADR-010). Fakes: renderer's Null backend (renderer B2); input's FakeInputSource and a UiCapture stub; an ecs World with WorldClosing; an in-memory vfs; a test clock for presentation time; a RenderInterface stub and a backend that records operations (verify that an Rml context runs without a GPU).
First implementation steps: a golden test of property encoding (a Property made from a helper equals the same value parsed from text), the ENTT_ID_TYPE check, and a golden test of a manifest file.
- Keyed insert at the start of a list: one create, no moves of other rows (B16, B17). A missing or duplicate key is a check (B16).
- Bindings write only on change (B9). A missing entity keeps its value (B10). WorldClosing releases sampled bindings (B11). Removing a subtree releases bindings before removal (B12).
- Press capture: the press stays with gui after the pointer leaves, and action state stays empty (B4). Keyboard with text focus (B5). Wheel over a scrolling element (B6). Input during pause (B8).
- An unloaded texture draws transparent; a texture outside a preloaded pack is a check and empty (B2, B3). Unmount removes the pack's textures after its elements (B28).
- A handler's copied observable is freed when its element is removed (B25). Hooks of B26 do nothing and do not fail.
- Without renderer's clip stack, overflow falls back to scissor and logs one check per Context (B29).
- Animation time is unaffected by a simulation pause (B15).
- VirtualList of 5000 rows mounts only the visible rows plus the `margin_dp` argument (B18); a list built with another margin mounts a different range.
- Element shader redraw conditions (B19). Filter hooks return zero and log once (B20).
- `store<T>()` outside a scope gives a detached value and a check; a nested scope is a check (B21). Two Contexts are isolated (B22).
- Frame order (B23). A handler queues a command; the tree is unchanged until step 4 (B24).
Not in doctest: image comparison across backends, hit-test feel, the mobile keyboard, scroll smoothness, and the look of `.rcss` styles (tools or by hand).

## Decisions
- ADR-007 departure: `store<T>()` and `RenderScope` (Design rules). Reason in docs/decisions-why.md, ADR-007.
- Global: ADR-009, ADR-010, ADR-013, ADR-014, ADR-028, ADR-030, ADR-031. Observables contract: modules/observables.md.
- Module decisions, no ADR: no `.rml`, no DataModel, no widget library, no Rml::Element subclass, input capture (input.md, B38 and B39).
- Revisit of B3 (texture loading on demand through the file interface): when a game needs textures that cannot be preloaded in time.

## Decisions taken (2026-12-23; item 8 amended 2026-12-24)
The open items of the design report, one by one. Each names where the decision is written.
1. Component local state: none. Per-instance UI state is a field of the store entry keyed by the element's key (Design rules). This replaces "observables per instance".
2. Handler lifetime: a handler lives until its element is removed. Captures are copies of observables and values (B25). Captures by reference are refused.
3. Manifest: owner gui. Format: an object with an integer version, `styles` (.rcss paths), `fonts`, `textures` (versioned paths) and `first_show` (a subset of textures). JSON in dev builds, CBOR in release (serialization). The cooker reads it to check that every reference is listed. This changes the Purpose: the pack format is part of gui.
4. Clip, scissor and layers: renderer provides them (renderer B31 to B34), with Capabilities flags. Until renderer.md has them, gui falls back as B29. A stencil clip stack gives rounded overflow.
5. Contexts and windows: one gui Context per window; one RmlUI context per gui Context. A RenderView is a camera, not a gui context. The editor preview would use a second Context in the same process (item 14). Whether several RmlUI contexts coexist is verified in libs/rmlui.md.
6. Text input and the mobile keyboard: not in version 1. The keyboard activation hooks do nothing (B26). They are designed with the editor.
7. RmlUI CSS animations: allowed for visual state only, never on a property that a binding writes (Design rules).
8. VirtualList margin: a component argument `margin_dp`, default 64 dp, set by the caller (B18). It is not a config key: the margin belongs to the list, and config holds only the settings of modules. If RmlUI 6.3 supports custom variables in RCSS (verify), the default moves into the list's `.rcss` class and the argument becomes optional. Either way config.md does not change.
9. Clipboard: owner platform. Not used in version 1 (B26); added with the editor.
10. Cursor shapes: ignored in version 1 (B27). A shape API is a later change to platform and input.
11. Font subsetting: not an open item of gui. It is a later choice, and no question is filed.
12. Input capture: a module decision of input, not an ADR, because only input and gui depend on it (ADR rule 9). The rule text is in input.md (B38, B39).
13. Texture ownership: the pack owns its textures (B28). Unmount is the only release, so no reference count.
14. Editor preview of components: postponed. Trigger: the first games are done. The design fits: a second Context in the same process. It needs a renderer mode that draws one subtree, not in renderer.md yet; it is added with the editor.
15. Item preview in the client and the reflection inspector: postponed (design report 1.11). Trigger: the editor phase.

## Open items
None block implementation. Checks that gate the first build are in docs/libs/rmlui.md (Verified).
