# Module Draft: ui_rml

Exploratory pre-contract draft (precedes `docs/modules/ui_rml.md`).

- **Identity & placement**
  - **Proposed name**: `ui_rml` (alternatives: `rmlui_adapter`, `ui_widgets`, `ui_renderer`)
  - **Roadmap phase(s)**: `P9`
  - **Scope**: RmlUI integration (with a `NullUiBackend` for headless testing): rendering through `renderer`'s UI pass (`Rml::RenderInterface`), input routing from `input` and mobile browser keyboard workaround, font & VFS `.rml`/`.rcss` asset loading, declarative/VDOM-or-element state binding driven by `observables`, and standard widget library (buttons, sliders, text inputs, tree view, docking panels for editor and game UI).
  - **Non-goals / boundaries**:
    - NOT `observables` (does not implement general reactive state graphs or `Computed<T>` tracking)
    - NOT `renderer` (submits 2D textured triangle batches and scissor rects to `renderer`; does not own Diligent device/swapchain)
    - NOT `editor_panels` (provides generic tree view, slider, inspector row, and docking panel widgets; does not know about ECS entities or asset browser logic)
  - **Likely dependencies**: `common`, `math`, `clock`, `logging`, `eventloop`, `platform`, `input`, `vfs`, `renderer`, `observables`, `reflection`, `jsbridge` (for mobile `<input>` text keyboard overlay per `docs/constraints.md`), `RmlUi` (private inside `.cpp` where possible)
  - **Likely consumers**: `game_framework` (HUD/menus/settings), `editor_panels`, `editor_viewport` (viewport host rect/chrome), `loading_screen` (optional or kept ultra-light pre-RmlUI)

## 1. Typical features (baseline in popular game engines)
- **VFS-backed RmlUI System/File/Render interfaces**
  - Async/preloaded `.rml`, `.rcss`, `.ttf`/`.otf`, and texture resolution via `vfs` + `renderer` UI pass (textured triangle buffers, scissor clipping, HiDPI scaling via `devicePixelRatio`)
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 9)
    - **Web / headless note**: Must respect WebGL2 limits and `presentation_clock()` time; `NullUiBackend` executes component logic/tree diffing headlessly in `doctest` without GPU or RmlUI window.
- **Declarative / React-like VDOM C++ layer -> RmlUI element patching**
  - Component trees declared in a clean C++ DSL, diffed and reconciled minimally against RmlUI DOM elements when `observables` change (supporting keys, conditional rendering, inline event handlers)
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 9: VDOM layer + JSX-inspired C++ DSL)
    - **Web / headless note**: Headless VDOM diffing tested cleanly in `doctest` without RmlUI rendering!
- **Input routing, focus capture & mobile browser IME/keyboard support**
  - Translates `input` pointer/wheel/keyboard/touch events into UI context, reports `wants_mouse()` / `wants_keyboard()` capture flags so clicks on UI don't swing the player camera/sword, and bridges mobile virtual keyboard `<input>` overlay (`docs/constraints.md`)
    - **Game 1 relevance**: `required`
    - **Web / headless note**: Mobile browser soft keyboard requires a hidden/positioned DOM `<input>` managed via `jsbridge` (`docs/constraints.md`).
- **Standard game & editor widget set**
  - Buttons, labels, progress bars, toggles, sliders, numeric drag boxes, text inputs, dropdowns, scroll containers, virtualized tree view, and docking/split panels
    - **Game 1 relevance**: `required` (Phase 9 HUD/menus + Phase 10 editor prerequisite)
    - **Web / headless note**: Keep widget styling themeable via `.rcss` for dark editor theme vs stylized Game 1 theme.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Live `.rml`/`.rcss` hot-reload preserving reactive UI state (`observables`)**
  - **What it is**: Watching `.rml`/`.rcss` files on desktop and swapping stylesheets/templates immediately without losing active menu navigation or reactive model values.
  - **Where seen**: Coherent Gameface / NoesisGUI live XAML/HTML hot-reload workflows.
  - **Value vs cost for archforge**: Massive speedup when tuning Game 1 HUD layouts and editor themes; easy because state already lives separately in `observables`!
  - **Status**: `prototype spike`
- **Virtual scrolling / windowed tree & list container (`VirtualList`)**
  - **What it is**: Mounting only the ~30 visible DOM rows out of a 5,000-entity scene hierarchy or 2,000-file asset browser.
  - **Where seen**: React-Window / Dear ImGui `ListClipper` / Godot Tree optimizations.
  - **Value vs cost for archforge**: Essential once Game 1 scenes grow past ~100 entities in Phase 10/13 so RmlUI layout doesn't stutter every frame on inspector selection!
  - **Status**: `prototype spike`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Headless VDOM snapshot & interaction testing in `doctest`**
  - **Concept**: Mounts a UI component tree bound to `observables` against `NullUiBackend`, simulates synthetic click/input events by widget ID/role, and asserts exact VDOM node tree structure and mutated `Observable` state in milliseconds in headless Linux & WASM CI!
  - **Why meaningful in this module**: Explicitly requested by `_GLOBAL_ROADMAP.md` Phase 9 ("Headless UI tests: VDOM diffing tested without rendering")—turns fragile manual UI testing into automated CI specs.
  - **Prerequisite / seam needed**: Clean `UiDomBackend` interface implemented by both `RmlUiBackend` and `NullUiBackend`.
  - **Feasibility**: `cheap experiment`
- **Compile-time / runtime budget-guarded subset font & emoji atlas strategy**
  - **Concept**: Tracks actual glyphs rendered by game `.rml`/strings in dev and integrates with `cooker` to emit minimal subsetted WOFF2/TTF fonts for Game 1 release `intro.bundle`, keeping font payload under a few hundred KB while desktop editor loads full dev fonts.
  - **Why meaningful in this module**: Unsubsetted UI fonts easily eat 2–10 MB of a 5–20 MB mobile portal budget!
  - **Prerequisite / seam needed**: `cooker` font subset step + `ui_rml` glyph miss logger.
  - **Feasibility**: `needs spike`
- **Unified `presentation_clock()` CSS/VDOM transition sync**
  - **Concept**: Drives RmlUI's update/animation clock strictly from `clock::presentation_clock()`, guaranteeing UI hover/fade animations stay smooth at 60 fps even while `simulation_clock()` is paused by `PauseReason::Menu` or `PortalAd`.
  - **Why meaningful in this module**: Avoids frozen pause-menu animations cleanly using `clock.md`'s dual-clock design.
  - **Prerequisite / seam needed**: `clock::presentation_clock()`.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **UI authoring paradigm: Pure `.rml` data-bindings vs C++ VDOM DSL patching `RmlUi` DOM**
  - **Question**: How do `game_framework` HUDs and `editor_panels` author screens—mostly `.rml` HTML/CSS templates using RmlUI DataModels, OR a C++ React-like VDOM DSL that builds/patches UI elements dynamically?
  - **Candidate options**:
    - Option A: Hybrid clean boundary: C++ VDOM DSL (`Component`, `UiNode`, props/state, `observables` auto-tracking) reconciling against a thin `UiDomBackend` (RmlUI element tree in runtime, `NullUiBackend` in tests), styled via VFS `.rcss` theme sheets!
    - Option B: Raw string `.rml` files + RmlUI's built-in `DataModelConstructor` everywhere (no C++ VDOM).
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: Every single screen in `game_framework` (HUD, main menu, settings) and every panel in `editor_panels` (hierarchy tree, dynamic reflection-driven inspector, asset browser!).
    - **Affected artifacts / data**: `.rml`/`.rcss` asset layout and `observables` binding patterns.
    - **Behavioral breakage**: Dynamic reflection-driven inspectors and headless VDOM tests are very awkward in static `.rml` DataModels alone; switching paradigms later means rewriting the entire UI layer and editor!
  - **Containment seam (if any)**: Keep layout/visual styling in `.rcss` stylesheets while driving component structure and dynamic widgets cleanly through the C++ VDOM DSL -> `UiDomBackend`.
  - **Tentative pick**: Option A (C++ VDOM DSL over `observables` + `.rcss` styling + `UiDomBackend` targeting RmlUI and `NullUiBackend`).

- **RmlUI isolation & async resource loading bridge (`vfs` sync-vs-async constraint)**
  - **Question**: RmlUI's `FileInterface` and `RenderInterface::LoadTexture` expect synchronous return values when parsing `.rml`/`.rcss` or binding font/texture resources, while `archforge`'s `vfs` and `resource_loader` are strictly async!
  - **Candidate options**:
    - Option A: Preload required `.rcss`/font/UI-texture bundles asynchronously via `resource_loader` (`co_await ui_rml::preload_theme(...)`) into an in-memory cache before mounting/rendering a UI context, with safe fallback textures/async image swap if a dynamically requested UI icon (`editor_panels` thumbnails) streams in later!
    - Option B: Block the main thread waiting on `vfs` / HTTP `fetch` inside RmlUI's `FileInterface`.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `vfs`, `resource_loader`, `loading_screen`, `editor_panels` (thumbnail loading!), `game_framework`.
    - **Affected artifacts / data**: UI asset manifest/preloading lists in `cooker`/`bundles`.
    - **Behavioral breakage**: Synchronous blocking on `wasm32` main thread is impossible for browser `fetch`/IndexedDB and freezes the browser!
  - **Containment seam (if any)**: Asynchronous `preload_ui_pack(...)` `Task` + `UiTextureSlot` proxy handle that swaps in real `TextureHandle` once `resource_loader` completes.
  - **Tentative pick**: Option A (async preloading `Task` for core UI styles/fonts + async lazy `TextureHandle` swap for dynamic thumbnails).

- **Input capture & coordinate-space contract (`devicePixelRatio` + `input` priority)**
  - **Question**: How do `ui_rml`, `input`, `editor_viewport`, and `game_framework` arbitrate pointer/keyboard capture, and in what pixel space (CSS logical pixels vs physical framebuffer pixels per `platform` B14/B21) does UI layout operate?
  - **Candidate options**:
    - Option A: UI layout uses logical `dp` / CSS pixels scaled cleanly by `platform` DPR (`physical / logical`) inside `ui_rml` + `renderer`; `ui_rml` runs at the top of input dispatch returning `UiInputConsumption { pointer_captured, keyboard_captured, text_input_active }` before `editor_viewport` or `game_framework` reads actions.
    - Option B: Raw physical pixel coordinates everywhere in `.rcss` and uncoordinated `input` polling.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `platform`, `input`, `renderer`, `editor_viewport`, `game_framework`, every `.rcss` layout rule!
    - **Affected artifacts / data**: All `.rcss` font sizes, margins, and button hitboxes across desktop 4K monitors and mobile phones!
    - **Behavioral breakage**: Physical-pixel `.rcss` becomes microscopically tiny on 3x DPR mobile screens or huge on 1x desktop screens; uncoordinated input causes clicks on pause buttons to fire player attacks behind the menu.
  - **Containment seam (if any)**: Feed logical `dp` dimensions + `dp_scale` into RmlUI `SetDimensions`/`SetDensityIndependentPixelRatio`, and formalize `wants_pointer`/`wants_keyboard` arbitration in `input`.
  - **Tentative pick**: Option A (logical density-independent pixels for layout + explicit pre-gameplay input consumption flags).
