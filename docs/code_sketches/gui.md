# Code sketch: gui

Illustrative code for docs/modules/gui.md. Not compiled. Not a contract: read it together with the module doc.
Source: design report "UI-модуль на RmlUI 6.3", sections 7.1 to 7.11, with the changes listed in section 13.

Omitted on purpose: namespaces (ADR-006) and the `std::` and `Rml::` prefixes. The names are the report's.
Integer types use the names of numtypes.h (ADR-012). The exact API is not fixed here; the Public API of
gui.md is provisional.

Verify before use (none of this is checked):
- the width of ENTT_ID_TYPE and constexpr hashing of all tags (ADR-028);
- the keyword values of visibility, display and position against RCSS;
- SetAttribute with Variant;
- which instancer the adapter uses (ElementInstancerElement or Factory::InstanceElement);
- the signatures of move_only_function and flat_map (taken from the core polyfill).

Where this file shows a behavior, gui.md states it in its Behavior rules. If the two disagree, this file is wrong.

## 1. Types and values (report 7.1)

using Tag = entt::hashed_string;
inline constexpr Tag text_tag{"text"};
inline constexpr Tag div_tag{"div"};
inline constexpr Tag button_tag{"button"};

using Binding = move_only_function<optional<Property>()>;
using QuadBinding = move_only_function<array<optional<Property>, 4>()>;
using TextBinding = move_only_function<String()>;
using EventHandler = move_only_function<void(Event&)>;

inline optional<Property> to_optional(Property p) { return p; }
inline optional<Property> to_optional(optional<Property> p) { return p; }

inline Property px(float v)     { return Property(v, Unit::PX); }
inline Property pct(float v)    { return Property(v, Unit::PERCENT); }
inline Property num(float v)    { return Property(v, Unit::NUMBER); }
inline Property rgba(Colourb c) { return Property(c, Unit::COLOUR); }
inline Property str(String s)   { return Property(move(s), Unit::STRING); }
// Keywords: Property(EnumType) already gives KEYWORD. No helper.

## 2. Slots and Node (report 7.2)

struct PropSlot  { PropertyId id; variant<Property, Binding> source; };
struct QuadSlot  { array<PropertyId, 4> ids; QuadBinding compute; };
struct PropGroup { Vector<PropSlot> props; Vector<QuadSlot> quads; };
struct EventSlot { EventId id; EventHandler handler; };
struct AttrSlot  { String name; Variant value; };
struct KeySlot   { int32_t value; };
struct ClassSlot { String value; };
struct DomIdSlot { String value; };

struct Node {
    Tag tag = text_tag;
    int32_t key = -1;
    String dom_id;
    String classes;
    Vector<PropSlot> props;                       // sorted by PropertyId in finalize
    Vector<QuadSlot> quads;
    Vector<EventSlot> events;                     // sorted by EventId in finalize
    Vector<AttrSlot> attrs;
    optional<variant<String, TextBinding>> text;  // present: text node
    Vector<Node> children;
};

## 3. DSL names (report 7.3)

template <class Slot>
struct slot_name {
    template <class V>
    Slot operator=(V&& v) const { return Slot{forward<V>(v)}; }
};
inline constexpr slot_name<KeySlot>   key{};
inline constexpr slot_name<ClassSlot> cls{};
inline constexpr slot_name<DomIdSlot> dom_id{};

template <PropertyId P>
struct prop_name {
    template <class V>
    PropSlot operator=(V&& v) const {
        if constexpr (invocable<V&>) {
            return PropSlot{P, Binding{[f = forward<V>(v)]() mutable { return to_optional(f()); }}};
        } else {
            static_assert(is_same_v<remove_cvref_t<V>, Property> || is_enum_v<remove_cvref_t<V>>,
                "property constant: Property or enum; strings and numbers via px/pct/num/str; observable goes into a lambda");
            return PropSlot{P, Property(forward<V>(v))};
        }
    }
};

inline constexpr prop_name<PropertyId::Width>           width{};
inline constexpr prop_name<PropertyId::Height>          height{};
inline constexpr prop_name<PropertyId::Display>         display{};
inline constexpr prop_name<PropertyId::Position>        position{};
inline constexpr prop_name<PropertyId::Left>            left{};
inline constexpr prop_name<PropertyId::Top>             top{};
inline constexpr prop_name<PropertyId::Visibility>      visibility{};
inline constexpr prop_name<PropertyId::Float>           float_{};
inline constexpr prop_name<PropertyId::BackgroundColor> background_color{};

template <EventId E>
struct event_name {
    template <class H>
    EventSlot operator=(H&& h) const {
        if constexpr (invocable<H&, Event&>) {
            return EventSlot{E, EventHandler{forward<H>(h)}};
        } else {
            return EventSlot{E, EventHandler{[f = forward<H>(h)](Event&) mutable { f(); }}};
        }
    }
};
inline constexpr event_name<EventId::Click>     on_click{};
inline constexpr event_name<EventId::Mousedown> on_mousedown{};

inline AttrSlot attr(String name, String value) {
    return AttrSlot{move(name), Variant(move(value))};
}

## 4. Shorthands (report 7.4)

inline constexpr array<PropertyId, 4> margin_ids{
    PropertyId::MarginTop, PropertyId::MarginRight, PropertyId::MarginBottom, PropertyId::MarginLeft};
inline constexpr array<PropertyId, 4> padding_ids{
    PropertyId::PaddingTop, PropertyId::PaddingRight, PropertyId::PaddingBottom, PropertyId::PaddingLeft};
inline constexpr array<PropertyId, 4> inset_ids{
    PropertyId::Top, PropertyId::Right, PropertyId::Bottom, PropertyId::Left};
inline constexpr array<PropertyId, 4> radius_ids{
    PropertyId::BorderTopLeftRadius, PropertyId::BorderTopRightRadius,
    PropertyId::BorderBottomRightRadius, PropertyId::BorderBottomLeftRadius};

// One value: all four sides.
PropGroup quad(const array<PropertyId, 4>& ids, Property v) {
    PropGroup g;
    for (auto id : ids) g.props.push_back(PropSlot{id, v});
    return g;
}

// Four values in CSS order.
PropGroup quad(const array<PropertyId, 4>& ids, Property a, Property b, Property c, Property d) {
    PropGroup g;
    g.props.push_back(PropSlot{ids[0], move(a)});
    g.props.push_back(PropSlot{ids[1], move(b)});
    g.props.push_back(PropSlot{ids[2], move(c)});
    g.props.push_back(PropSlot{ids[3], move(d)});
    return g;
}

// Binding: one reaction for all four values.
template <class F>
    requires invocable<F&> && same_as<invoke_result_t<F&>, array<optional<Property>, 4>>
PropGroup quad(const array<PropertyId, 4>& ids, F f) {
    PropGroup g;
    g.quads.push_back(QuadSlot{ids, QuadBinding{move(f)}});
    return g;
}

template <class... A> PropGroup margin(A&&... a)  { return quad(margin_ids,  forward<A>(a)...); }
template <class... A> PropGroup padding(A&&... a) { return quad(padding_ids, forward<A>(a)...); }
template <class... A> PropGroup inset(A&&... a)   { return quad(inset_ids,   forward<A>(a)...); }
template <class... A> PropGroup radius(A&&... a)  { return quad(radius_ids,  forward<A>(a)...); }

## 5. Assembly: element, apply_to, add (report 7.5)

template <class R>
concept children_range =
    input_range<R> && !is_lvalue_reference_v<R> &&
    same_as<range_reference_t<R>, Node>;

template <class V>
concept owned_children =
    same_as<remove_cvref_t<V>, Vector<Node>> && !is_lvalue_reference_v<V>;

void add(Node& n, PropSlot p)   { n.props.push_back(move(p)); }
void add(Node& n, QuadSlot q)   { n.quads.push_back(move(q)); }
void add(Node& n, PropGroup g) {
    for (auto& p : g.props) n.props.push_back(move(p));
    for (auto& q : g.quads) n.quads.push_back(move(q));
}
void add(Node& n, EventSlot e)  { n.events.push_back(move(e)); }
void add(Node& n, AttrSlot a)   { n.attrs.push_back(move(a)); }
void add(Node& n, KeySlot k)    { n.key = k.value; }
void add(Node& n, ClassSlot c)  { n.classes = move(c.value); }
void add(Node& n, DomIdSlot d)  { n.dom_id = move(d.value); }
void add(Node& n, Node child)   { n.children.push_back(move(child)); }
void add(Node& n, optional<Node> child) { if (child) n.children.push_back(move(*child)); }
void add(Node& n, Vector<Node>&& list) {
    for (auto& c : list) n.children.push_back(move(c));
}
template <class R> requires children_range<R>
void add(Node& n, R&& r) {
    for (auto&& c : r) n.children.push_back(move(c));
}

void finalize(Node& n) {
    ranges::sort(n.props, {}, &PropSlot::id);
    ranges::sort(n.events, {}, &EventSlot::id);
    // assert: no duplicate ids among n.props and the ids of n.quads
}

template <class... Args>
Node element(Tag tag, Args&&... args) {
    Node n;
    n.tag = tag;
    (add(n, forward<Args>(args)), ...);
    finalize(n);
    return n;
}

template <class... Args>
void apply_to(Node& n, Args&&... args) {
    (add(n, forward<Args>(args)), ...);
    finalize(n);
}

## 6. Text and conditions (report 7.6)

Node text(String s) {
    Node n;
    n.tag = text_tag;
    n.text = variant<String, TextBinding>{move(s)};
    return n;
}

template <class F>
    requires invocable<F&> && convertible_to<invoke_result_t<F&>, String>
Node text(F f) {
    Node n;
    n.tag = text_tag;
    n.text = variant<String, TextBinding>{TextBinding{move(f)}};
    return n;
}

// Lazy child: build runs only when cond is true, synchronously.
template <class F>
    requires invocable<F&> && same_as<invoke_result_t<F&>, Node>
optional<Node> when(bool cond, F&& build) {
    if (!cond) return nullopt;
    return build();
}

## 7. Scope and stores (new; design report 1.1 and option B)

The current Context is held by a RenderScope. Components keep the signature `Node name(args...)`.

class RenderScope {
public:
    explicit RenderScope(Context& context);   // opens the scope on this thread; a nested one is a check (B21)
    ~RenderScope();                           // closes it
    RenderScope(const RenderScope&) = delete;
    RenderScope& operator=(const RenderScope&) = delete;
};

// T of the current Context, created on first use. Outside a scope: a detached default T and a check (B21).
// Call only in render code. Bindings and handlers capture copies of the observables, never call store<T>().
template <class T> T& store();

## 8. Components: list of units and row (report 7.7 and 7.8)

struct UnitStore {
    observable<String> name{String{}};            // written by the ECS-to-gui bridge
    observable<int32_t> hp{100};
    computed<float> hp_pct{[this] { return hp.value() / 100.0f; }};   // captures this: not copied
    observable<bool> expanded{false};             // per-instance UI state (gui Decisions taken, item 1)
    UnitStore() = default;
    UnitStore(const UnitStore&) = delete;
    UnitStore& operator=(const UnitStore&) = delete;
};

struct UnitsStore {
    observable<size_t> membership{0};             // grows on insert and erase
    flat_map<int32_t, unique_ptr<UnitStore>> units;
};

Node unit_row(int32_t id, UnitStore& s) {
    return element(div_tag,
        key = id,
        cls = "row",
        element(div_tag,
            cls = "hp",
            width = [h = s.hp_pct] { return pct(h.value() * 100.0f); }),
        text([h = s.name] { return h.value(); }),
        element(button_tag,
            on_click = [id] { remove_unit(id); },     // queues a command (B24)
            text("Remove")));
}

Node unit_list() {
    auto& s = store<UnitsStore>();
    s.membership.value();                         // render depends on the set only
    Vector<Node> rows;
    for (auto& [id, unit] : s.units) rows.push_back(unit_row(id, *unit));
    return element(div_tag, cls = "list", move(rows));
}

Node unit_list_filtered() {
    auto& s = store<UnitsStore>();
    s.membership.value();
    return element(div_tag,
        cls = "list",
        when(true, [&] { return element(div_tag, cls = "header", text("Units")); }),
        s.units
            | views::filter([](const auto& kv) { return kv.second->hp.value() > 0; })
            | views::transform([](const auto& kv) { return unit_row(kv.first, *kv.second); }));
}

## 9. World anchors and the health bar (report 7.9)

struct Anchor {
    observable<float> left{0.0f};                 // screen px, written by the bridge
    observable<float> top{0.0f};
    observable<float> distance{0.0f};
    observable<bool>  visible{false};
};

struct AnchorsStore {
    observable<size_t> membership{0};
    flat_map<int32_t, unique_ptr<Anchor>> anchors;
};

Node hp_bar(int32_t id, Anchor& a) {
    return element(div_tag,
        key = id,
        cls = "hp_bar",
        position = Style::Position::Absolute,
        left = [h = a.left] { return px(h.value()); },
        top = [h = a.top] { return px(h.value()); },
        visibility = [h = a.visible] {
            return Property(h.value() ? Style::Visibility::Visible : Style::Visibility::Hidden);
        },
        width = [h = a.distance] { return px(hp_bar_width(h.value())); });   // formula in gui
}

Node hp_bars() {
    auto& s = store<AnchorsStore>();
    s.membership.value();
    Vector<Node> bars;
    for (auto& [id, a] : s.anchors) bars.push_back(hp_bar(id, *a));
    return element(div_tag, cls = "hp_layer", move(bars));
}

Rules of the bridge that the code does not show:
- Each frame the bridge computes left, top, distance and visible from the world transform and the camera. It writes a value only when it differs from the current one.
- While visible is false, the bridge writes no coordinates. No NaN is passed.
- Inserts and removals of anchors go through the command queue; removals run after the diff (gui B23, step 4).

## 10. Events: sink (report 7.10)

class EventSink final : public EventListener {
public:
    void ProcessEvent(Event& event) override {
        auto it = ranges::lower_bound(handlers, event.GetId(), {}, &EventSlot::id);
        if (it != handlers.end() && it->id == event.GetId()) it->handler(event);
    }
    Vector<EventSlot> handlers;                   // sorted by id, one slot per id
};

// Commit. Never called during event dispatch.
void commit_events(Element& el, EventSink& sink, Vector<EventSlot> next) {
    for (const auto& old : sink.handlers) {
        bool kept = false;
        for (const auto& n : next) kept = kept || (n.id == old.id);
        if (!kept) el.RemoveEventListener(old.id, &sink);
    }
    for (const auto& n : next) {
        bool had = false;
        for (const auto& old : sink.handlers) had = had || (old.id == n.id);
        if (!had) el.AddEventListener(n.id, &sink);
    }
    sink.handlers = move(next);                   // handlers swapped, listener kept
}

The quadratic search is fine for a few events. Use binary search over the sorted lists if it shows in a profile.

## 11. Commit of property values (report 7.11)

struct ElementRecord {
    flat_map<PropertyId, optional<Property>> applied;   // last applied values
    EventSink sink;
};

// For each binding: compute the value, compare with applied, queue one operation when it changed.
void on_binding_value(Element& el, ElementRecord& rec, PropertyId id, optional<Property> value) {
    auto& last = rec.applied[id];
    if (value == last) return;                    // Property equality compares unit and value
    if (value) el.SetProperty(id, *value);        // check the returned bool in debug
    else el.RemoveProperty(id);
    last = value;
}

This shows the comparison logic only. The operations are queued and applied after the effects stage (gui B23).

## 12. One frame (new; provisional names)

void frame(Context& context) {
    RenderScope scope(context);
    auto tree = unit_list();
    context.commit(move(tree));                   // diff and queued operations (gui B23)
}

`commit` is not in the report; its name is provisional.

## 13. Changes from the report

- `text = ...` is replaced by `text(...)`, a child node.
- Anchors use position, left, top and visibility, not a separate visible property.
- Ranges accept prvalue elements only. An lvalue range is refused, because its elements would be moved out of storage. An owned vector has its own overload.
- `store<T>()` reads the current Context from RenderScope (section 7). The report's global store is removed.
- observables copies share one node (observables B18). Captures of copies are allowed. UnitStore keeps its deleted copy constructor only because computed captures this.
- Event handlers have the type void(Event&).
- Item access by id uses `find` with a check, because there are no exceptions.
- The per-instance `expanded` field is the state of decision 1 (gui Decisions taken).

