# Lib: rmlui

Rules for using the library, not why we chose it (see ADR).

**Source:** git submodule. Path: to be set when the submodule is added (not in the design report).
**Pinned:** 6.3 (tag). Commit: to be recorded when the submodule is added.
**Status:** accepted (approved by the human, libs/README.md)   **Link:** modules/gui.md, ADR-030, ADR-031

## What we use it for
Layout, painting and the element tree of gui. Only the gui module includes it. No other module does.

## Usage rules
- Do: implement Rml::RenderInterface over renderer. LoadTexture reads only the packs' preload cache (gui B3, B28). CompileShader and RenderShader carry element shaders.
- Do: create elements through the instancers (ElementInstancerElement, ElementInstancerText), or through Factory::InstanceElement. Verify which one the adapter uses.
- Do: set properties with SetProperty and remove them with RemoveProperty. A removed property falls back to its default.
- Do: add event listeners by id with AddEventListener, and remove them with RemoveEventListener. A listener lives until OnDetach.
- Do: change text with SetText only when the value changed. A text change marks the layout dirty.
- Do: qualify Rml names with `Rml::` in gui code. RmlUI's Event is a different type from platform's Event.
- Do: use the clip and layer calls of the interface only through gui's adapter. Use renderer's stencil clip stack and layers (renderer B32, B33) when Capabilities report them; otherwise follow gui B29.
- Do: keep the activation hooks for the keyboard and the clipboard as no-ops in version 1 (gui B26).
- Do not: subclass Rml::Element (gui Design rules).
- Do not: use RmlUI's own backends (gui Requirements).
- Do not: use `.rml` files or the DataModel.
- Do not: call EventDispatcher directly. It is not public API.
- Do not: move an element by hand. Move it with RemoveChild and then InsertBefore, with the same ElementPtr (focus retention: verify).
- Do not: call RmlUI from a thread other than the loop thread (gui B1).

## Minimal example
Not compiled. Names are from the 6.3 headers read in the design report; check each one against the submodule.

Rml::Context* context = Rml::CreateContext("main", Rml::Vector2i(960, 540));
Rml::ElementDocument* document = context->CreateDocument();
document->SetProperty(Rml::PropertyId::Width, Rml::Property(960.0f, Rml::Unit::PX));
context->Update();
context->Render();

## Known pitfalls
- Text set to the same value again -> layout dirty every frame -> set text only on change (gui Design rules).
- A texture path without a version -> RmlUI's cache returns the old texture -> the path carries a version (verify the cache key).
- A keyword value written as a Property from an enum that differs from the RCSS keyword -> the property is ignored -> golden test of encoding (gui, first implementation steps).
- Two Event types with one name (RmlUI and platform) -> wrong overload picked -> always qualify with Rml::.
- A CSS animation on a property that a binding also writes -> the two fight every frame -> never animate a bound property (gui Design rules, item 7).
- Build with -fno-exceptions -> RmlUI may fail to compile on one compiler -> verify on gcc 14, clang 19 and emcc before the first build.

## Build notes
- Submodule and CMake target name: to be recorded when added.
- Build without exceptions and with the fast-math flags of ADR-020: verify.

## Verified
- Date of the design report: not recorded. Headers of 6.3 read in the report: Element.h, ID.h, Property.h, Unit.h, Variant.h, StyleTypes.h, Types.h, ElementInstancer.h, Config.h, Context.h, ElementText.h, Event.h, EventListener.h, Factory.h. EventDispatcher is not public API, so no rule relies on it.
- Not verified, marked "unverified": the example above compiles; a build with -fno-exceptions on gcc, clang and emcc; several Contexts in one process (gui Decisions taken, item 5); the texture cache key; the focus behavior of RemoveChild plus InsertBefore; whether RCSS supports custom variables (gui Decisions taken, item 8).
