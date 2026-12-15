# EnTT subset: LLM reference

Header-only C++ library. Namespace `entt`. Modules: core, entity (ECS), meta (reflection), signal.
Ids: `"name"_hs` = `hashed_string` literal (`using namespace entt::literals` / `entt::literals`, but engine, editor and game code must `#include "common/hashed_string.h"` and `using namespace arf::literals;` wrapper). Raw integers are equivalent.
Notation: `T` = type, `E` = event, `C` = component.

## CORE

### any / basic_any<Len, Align>
- `any` = `basic_any<sizeof(double[2])>`. Custom: `basic_any<sizeof(double[4]), alignof(double[4])>`. Len 0 disables SBO (always heap). Small-buffer and alignment checks are automatic.
- Construct: `any{}` (empty), `any{0}`, `any{std::in_place_type<int>, 42}`, `any{std::in_place, ptr}` (takes ownership of a heap ptr). `make_any<T>(args...)` is explicit about T, no ownership.
- `assign(other)` (copy or move as appropriate) returns bool.
- `type()` returns `type_info` of content, or `type_id<void>()` if empty. `==` compares types first.
- Aliasing (no copy, no destroy, caller guarantees lifetime): `any{std::in_place_type<int&>(v)}`, `make_any<const int&>(v)`, `forward_as_any(v)`, `emplace<const int&>(v)`, `other.as_ref()`.
- `data()` on a non-const any wrapping a const ref returns nullptr.
- `any_cast<T>`: no exceptions; assert in debug, UB on misuse in release.

### Other utilities
- `fast_mod(value, modulus)`: modulus must be power of two.
- `compressed_pair{a, b}` (EBCO). Not a `std::pair` drop-in. Access via `first()` / `second()`.
- Enum bitmask: either `template<> struct entt::enum_as_bitmask<E> : std::true_type {};` or add sentinel `_entt_enum_as_bitmask` as last enumerator. Then `& | &= |=` etc. work.
- `hashed_string` (FNV-1a, constexpr): `hashed_string{"x"}`, `"x"_hs`, `.data()`, implicit to `hash_type`. Runtime: `hashed_string{str.c_str()}`, or `hashed_string::value(ptr)` (hash only, runtime cost). Wide: `hashed_wstring`, `L"x"_hws`. Hash collisions possible: rename identifier.
- Iterators: `input_iterator_pointer<V>` gives `operator->` for in-place-value input iterators. `iota_iterator{0}` iterates integer range. `iterable adaptor` wraps a begin/end (or iterator/sentinel) pair as an iterable object.
- Memory: `allocate_unique<T>(alloc, args...)` returns `unique_ptr<T, allocation_deleter<Alloc>>`.
- `monostate<"key"_hs>{} = value;` / `T v = monostate<"key"_hs>{};`: global thread-safe key→value config. Same key can hold different types; read with the same type as written.

### Type support
- `type_index<T>::value()`: sequential id. Not stable across runs. Used for array/map indexing. Specializable (must stay sequential); may be constrained on `T::index()`.
- `type_hash<T>::value()`: hash id, constexpr on major compilers, stable across runs by default (uses non-standard features). `ENTT_STANDARD_CPP` disables non-standard features: ids become runtime-only and unstable.
- `type_name<T>::value()`: `string_view`, compiler-dependent (GCC/Clang `my_type`, MSVC `struct my_type`), may be empty. Not normalized by the library.
- All three are specializable (per type or via concept).
- `type_info`: copyable, `type_id<T>()`, `type_id(value)`, or `type_info{std::in_place_type<int>}`. Accessors: `.index()`, `.hash()`, `.name()` (equal to `type_*<remove_cvref_t<T>>`). Constexpr when possible.
- Collisions: hash collisions are rare; same fully-qualified name across libraries collides too. Fixes: `ENTT_STANDARD_CPP` (runtime ids), specialize `type_name` for one type, or custom id policy (enums, preprocessing).

### Type traits
- `size_of_v<T>`: like `sizeof`, but never 0 for empty classes; 0 for unsupported types (void, functions, incomplete).
- `is_applicable_v<Func, Tuple>`: `is_invocable` with tuple-like args unpacked.
- `constness_as_t<Dst, const Src>`: transfers const. Does not apply usefully to references.
- `member_class_t<M>`: class type of a member pointer.
- `nth_argument_t<N, decltype(&C::m)>`: N-th argument type. Overloads: user disambiguates.
- `integral_constant<V>`: shorthand (`integral_constant<42>`, `integral_constant<"enemy"_hs>` as a tag). Use `registry.emplace<enemy_tag>(e)`.
- `tag<"enemy"_hs>`: shorthand for `integral_constant` on `id_type`; any value convertible to `id_type` works (e.g. unscoped enum constants).
- `type_list<...>`: `type_list_element[_t]`, `type_list_index[_v]`, `type_list_cat[_t]` (also `operator+`), `type_list_unique[_t]`, `type_list_contains[_v]`, `type_list_diff[_t]`, `type_list_transform[_t]`. `value_list_*` analogs: `value_list_element[_v]`, `value_list_cat[_t]`, ...

### Sequential ids
- Compile-time: `using id = entt::ident<A, B>;` then `id::value<T>` (constexpr, stable while list unchanged). Remove a type by replacing it with `ignore_type<OldT>` placeholder to keep other ids.
- Runtime: `using id = entt::family<struct my_tag>;` then `id::value<T>` (not stable across runs; depends on execution order). Each family tag = independent sequence.

### Utilities
- `entt::overload<void(int)>(&clazz::bar)` = `static_cast<void(clazz::*)(int)>(&clazz::bar)`. Works for free functions too.
- `entt::overloaded{lambda1, lambda2, ...}`: one callable with overloaded `operator()`.
- `entt::y_combinator{[](const auto &self, auto v) {...}}`: recursive lambda. Call it directly.

## ENTITY-COMPONENT SYSTEM (ECS)

### Design
- Sparse-set based, type-less, bitset-free. `entt::registry` needs no component declarations; use any type as a component, no registration, no move requirement.
- Entities: opaque ids. Systems: plain functions/lambdas, no registration.
- Modular: independent pools extended via static mixins (signals are a mixin, can be disabled). Pay only for what you use.
- Every component type `T` offers a `T **`-like direct access to all instances.

### Registry basics
- `basic_registry<Entity>`; `entt::registry` = `basic_registry<entt::entity>` (enum class over `uint32_t`). Custom ids: enum class or class with `entity_type` member (`uint32_t`/`uint64_t`).
- Create/destroy: `create()`, `create(hint)`, `create(first, last)` (bulk fill of iterators). `destroy(e)` (removes components), `destroy(first, last)`, `destroy(e, version)` (forced version). Ranges: `registry.destroy(view.begin(), view.end())`.
- `release(e)` / `release(first, last)`: frees orphaned id without touching pools. Version increments unless forced.
- `valid(e)`, `current(e)` (current version), `entt::to_version(e)`. Destroyed ids are reused with incremented version.
- Components:
  - `emplace<C>(e, args...)`: aggregate init detected automatically.
  - `replace<C>(e, args...)`: must exist. `patch<C>(e, fn)`: in-place update (fires on_update).
  - `emplace_or_replace<C>(e, args...)`: faster than checking manually.
  - `all_of<A, B>(e)` / `any_of<A, B>(e)`: bool.
  - `erase<C>(e)`: must exist. `remove<C>(e)`: safe if missing.
  - `clear<C>()`: remove C from all entities. `clear()`: destroy all entities.
  - `get<A, B>(e)`: references (structured bindings ok). `try_get<C>(e)`: pointer or null.
  - `insert<C>(first, last)` (default init to all); `insert(first, last, value)` (copy value to all); `insert<C>(first, last, instances)` (one per entity, instances ptr).

### Signals (observe changes)
- Each storage has signal mixin. `on_construct<C>()`, `on_update<C>()`, `on_destroy<C>()` return sinks: `connect<&fn>()`, `connect<&Class::m>(instance)`, `disconnect<...>(...)` (same forms).
- Listener signature: `void(entt::registry &, entt::entity)`.
- Timing: construct listener runs after creation; update listener after update (only via `replace`, `emplace_or_replace`, `patch`); destroy listener runs before removal.
- Restrictions: no connect/disconnect inside listeners (UB). Don't remove the observed component inside construct/update listeners. Avoid assign/remove inside destroy listeners.
- Named pools: `on_construct<C>("name"_hs)`.
- Auto-binding: a type with static `on_construct`, `on_update`, `on_destroy` taking `(registry &, entity)` gets them connected when its storage is created.
- Entity signals: `on_construct<entt::entity>()`, `on_destroy<entt::entity>()`, `on_update<entt::entity>()`. Trigger update via `patch<entt::entity>(e)`. Destroying an entity does not fire update. Destroy listeners run AFTER all components are removed. Names are ignored for entities.
- Listener disconnection order is unspecified. Call `registry.clear()` before destroying the registry so listeners stay valid during cleanup.

### Dependencies and helpers
- Dependencies via signals: `registry.on_construct<A>().connect<&entt::registry::emplace_or_replace<B>>();` (also `remove<B>`); `disconnect<...>` to break.
- `entt::invoke<&C::func>`: connect as listener to propagate signal to a member of the component.
- `entt::sigh_helper{registry}.with<A>().on_construct<&l1>().on_destroy<&l2>().with<B>("other"_hs).on_update<&l3>();` batches connections.
- `entt::null`: never valid, can't own components, implicit conversion to any id type, compares equal to any null id, affects only entity part.
- `entt::tombstone`: affects only version part. `registry.destroy(e, entt::tombstone)` forces an implicit new version. Never valid.
- `entt::to_entity(registry.storage<C>(), instance)`: returns entity owning `instance` (null if not in registry).
- `entt::handle` / `entt::const_handle` (`basic_handle<registry>`): non-owning wrapper of (registry, entity). API mirrors registry (`get`, `emplace`, ...). Default-constructed = null registry; check bool before use. Trivially copyable. Non-const converts to const, not vice versa. Use to simplify signatures.
- `entt::organizer`: builds task graph from functions and their resource needs. Does NOT execute; user schedules.
  - `organizer.emplace<&fn>("name")`, `emplace<&fn, ExtraT...>()` (extra resources), `emplace<&fn, const T>()` (override access), `emplace<&Class::m>(&instance)`, `emplace(+[](const void *, registry &){...}, &data)`.
  - Params: `registry&` (RW) or `const registry&` (RO); `basic_view` types (unpacked into resources); `T&`/`const T&` = context variables.
  - `auto graph = organizer.graph();` vector of vertices with `ro_count`, `rw_count`, `ro_dependency`, `rw_dependency`, `top_level`, `info`, `name`, `callback`, `data`, `children`.
  - Before running: `node.prepare(registry)` for each node (pool creation is not thread safe).

### Context variables
- `registry.ctx()`: per-registry map of `any` values keyed by type and optional `id_type` name.
- `emplace<T>(args...)`, `emplace_as<T>("name"_hs, args...)`, `insert_or_assign(value)`, `insert_or_assign("name"_hs, value)`.
- `get<T>()` (non-const ref from non-const registry), `get<const T>("name"_hs)` (const ref), `erase<T>()`, `erase<T>("name"_hs)`, `contains<T>()`, `find<const T>("name"_hs)` (pointer or null), `at`.
- Name with wrong type fails. No constructibility/movability requirement.
- Aliases: `emplace<time &>(clock)` (non-const alias, lvalue required). `emplace<const time &>(clock)` (read-only alias, only const access). `insert_or_assign` does NOT support aliases; it converts alias to owned value. Erase/name work as usual.

### Snapshots and loaders
- Archive interface (user-provided, e.g. Cereal in tests, not production-ready):
  - Output: `operator()(entt::entity)`, `operator()(underlying_type_t<entt::entity>)` (size), `operator()(const T &)` per component.
  - Input: `operator()(entt::entity &)`, `operator()(underlying_type_t<entt::entity> &)`, `operator()(T &)`.
- Write: `entt::snapshot{registry}.get<entt::entity>(out).get<C>(out).get<C>(out, "name"_hs).get<C>(out, view.begin(), view.end())`. Getting `entt::entity` serializes entities with versions. Range overload filters entities.
- `entt::snapshot_loader{registry}.get<entt::entity>(in).get<C>(in)....orphans();` Registry must be EMPTY. Restores original ids and versions. Data must be read in exact write order. `orphans()` releases componentless entities.
- `entt::continuous_loader loader{registry};` Non-empty destination ok, repeated use over time with persistent state. Maps remote ids to local ids. `loader.map(remote)` to remap entity references in components (wrap archive to fix ids automatically). Same `get` chain, same order rule, `.orphans()`.

### Storage (pools)
- Pool = specialized sparse set. Sparse arrays paged. Packed component arrays paged (stable addresses on add). Packed entity arrays not paged. Swap-and-pop on removal unless in-place delete enabled.
- `component_traits<T>`: `in_place_delete` (from `T::in_place_delete`, default true for non-movable, false otherwise); `page_size` (from `T::page_size`, default `ENTT_PACKED_PAGE` non-empty, 0 empty). Customize via static constexpr members in the type or by specializing `component_traits`.
- Empty types (`std::is_empty_v`): not instantiated. Their instances are never returned (no `get`, views return only entities; `each` callbacks omit them). Less memory, faster iteration. Disable globally with `ENTT_NO_ETO`, or per type by setting `page_size` in traits.
- Void storage: `storage<void>` / `basic_storage<void, Entity>`. Type-less pool, full feature set (views, groups, registry), no pagination, no pointer stability. Preferred over a raw sparse set.
- Entity storage: `storage<entt::entity>` / `basic_storage<T, T>`.
  - Entities are never truly deleted: moved out of in-use list, version bumped.
  - No `emplace`/`insert`; use `generate` functions to create/recycle.
  - `each` visits in-use entities only; iterate the underlying sparse set for all.
  - `start_from(entt::entity{100})` reserves low ids (version ignored, always version 0).
  - Only one per registry: names ignored (`storage<entt::entity>("x"_hs)` == default). Not returned by `registry.storage()` iteration; not accessible by opaque name.
  - Usable in views: `registry.view<entt::entity>(entt::exclude<my_type>)`.
- Pointer stability: default storage has stable element addresses on reallocation but compacts on deletion. For deletion stability set `in_place_delete = true` (uses tombstones; positions preserved). Stable storage incompatible with groups (compile error). Multi-type and runtime views are transparent; single-type views on stable storage offer multi-type-like interface (`size_hint` only). Views never return tombstones.
- Hierarchies: no built-in relation API. Either a relation component (`children`, `first`, `prev`, `next`, `parent` entity fields) or stable pointers: `struct transform { static constexpr auto in_place_delete = true; transform *parent; };`.

### Runtime (type-erased) access
- Storage base class: `info()` (type_info of element, if any); `bind(registry)` (done automatically by registry); `value(e)` (const void* or null); `push(e, const void* src = nullptr)` (default-construct if null, copy-construct otherwise; returns bool). `base.contains(e)`, etc.
- Clone entity generically: `for(auto &&curr: registry.storage()) { if(auto &s = curr.second; s.contains(src)) s.push(dst, s.value(src)); }`
- Named extra pools: `registry.storage<velocity>("second pool"_hs)`. Default pool = `registry.storage<velocity>()`. Registry-level `emplace`/`get` act only on default pool; `registry.destroy(e)` removes from ALL pools including named ones. Named pools can be used directly (`other.push(e)`), and in views: `basic_view{registry.storage<V>(), registry.storage<V>("other"_hs)}` or concatenation `registry.view<V>() | basic_view{...}`.

## VIEWS AND GROUPS

### Views (non-owning, cheap; create on demand)
- Single-type view: fastest, walks paged arrays, exact `size_hint`. Multi-type view: iterates entities having all components, drives by smallest pool, only estimated size.
- Creation: `registry.view<A>()`, `registry.view<A, B>()`, `registry.view<A, B>(entt::exclude<C>)`. Don't store views (cheap to recreate). Views from a const registry must be discarded immediately (may hold dangling refs to non-existing storage).
- Iteration:
  - `for(auto e: view)`, then `view.get<A>(e)`, `view.get<A, B>(e)` (tuple), `view.get(e)` (tuple of all).
  - `view.each([](auto e, auto &a, auto &b){...})`: callback; entity param optional.
  - `for(auto &&[e, a, b]: view.each()) {...}`: input iterator form.
  - Single-type `view.get(e)` returns a 1-tuple: `auto [r] = view.get(e);`.
  - Prefer `view.get` over `registry.get` during iteration.
- Constness: `view<const A>` gives read-only. Get tuples of mixed const/non-const as declared.
- Reuse: `entt::view<entt::get_t<A, B>> v{};` empty = falsy. Inject storage: `v.storage(storage)`, or `v.storage<1>(storage)` to disambiguate same-type entries. Swapping storage reuses view with other entity sets (e.g. filter by two sets). Missing `get_t` storage = empty view; missing `exclude_t` storage = ignored.
- Exclude-only views do not exist. Use `registry.view<entt::entity>(entt::exclude<C>)`.
- View pack: `view | other_view | storage` combines; type order = combination order; constness preserved; combination is itself a view.
- Iteration order: smallest pool by default. Force with `view.use<C>()`. Reverse iteration: `rbegin()`/`rend()` on single-type views only (no add/remove during reverse iteration).
- Runtime views: `entt::runtime_view v{}; v.iterate(registry.storage<A>()).iterate(registry.storage<B>()).exclude(registry.storage<C>());` then range-for or `.each([](auto e){...})`. No `get`; use registry to access components. Cheap, use immediately and discard. Use when types unknown at compile time.

### Groups (intrusive, fastest multi-component iteration)
- Group owns components: it rearranges their pools, so construction/destruction costs more. Creation: cheap, but first request initializes (costly); create while registry is empty for fast init. Groups copyable.
- Iteration API same as views (range-for, `get`, `each`, `each()`). Prefer `group.get` in loops.
- Full-owning: `registry.group<A, B>()` (optionally `registry.group<A, B>({}, entt::exclude<C>)`). Fastest: all components directly. Owned components can't be sorted via registry after group creation; use `group.sort(...)` (affects all instances).
- Partial-owning: `registry.group<A>(entt::get<B>)` (optionally `, entt::exclude<C>`). Owns A, B is free (indirection). Between full-owning and views in speed. Sort via `group.sort`.
- Non-owning: `registry.group<>(entt::get<A, B>)` (optionally with exclude). Owns nothing; increases memory; avoid unless necessary. Sort via `group.sort`.
- Group size is exact.

### Constness of view/group types
- Non-const registry: template params may be `T` or `const T`. Const registry: only `const T`.
- Example: `entt::view<entt::get_t<position, const velocity>> v = registry.view<position, const velocity>();` → position writable, velocity read-only.
- `get<const C>` allowed; non-const ref to const-declared type is a compile error.
- `each` callback params reflect constness.

### Full-registry iteration
- `for(auto e: registry.view<entt::entity>()) {...}`: all in-use entities. Slow; use sparingly (editor, init, cleanup).
- Orphan cleanup: `if(registry.orphan(e)) registry.release(e);`.

### Modification during iteration
- Creating entities/components during iteration: allowed, never invalidates existing references.
- Destroying the current entity or removing its components: allowed; may invalidate references.
- Destroying other entities or removing their iterated components: undefined behavior.
- Types with in-place delete (stable pointers): adding instances of the leading type may or may not return the entity; destroying is always safe.
- Reverse iteration: no add/remove at all.
- Workarounds: defer deletions to end of iteration; or tag entities for purge and do a second pass.
- Groups add a limit: when a component owned by a group is iterated outside the group (single-type view, or multi-type view where it leads), adding the components that complete group membership may invalidate iterators. Safe when the type is "free" (multi-type view led by another type, or partial/non-owning groups) or iterated through its own group.

## MULTITHREADING
- Registry is NOT thread safe. Views/iterators are not thread safe either.
- Safe: threads working on disjoint component sets (one thread iterates/assigns X, another does Y/Z). Multiple threads iterating the same set concurrently only if nobody assigns/removes that set meanwhile.
- Define `ENTT_USE_ATOMIC` when using multiple threads (see config docs).
- Iterators are forward (usually random access) and usable with parallel `std::for_each(std::execution::par_unseq, view.begin(), view.end(), fn)`, subject to the rules above. Iterators must return real references, not proxies.
- Const registry: thread safe; does NOT lazily create storage; views may hold dangling refs for missing storage. Warm up by calling `registry.storage<T>()` for each type beforehand; then views stay valid.

## META (runtime reflection)

### Basics
- Non-intrusive, macro-free, built-in. Reflection starts from real C++ types.
- `entt::meta_factory<T>{}` starts registration; every method returns the factory.
- Custom id: `meta_factory<T>{"id"_hs}`. Without `.type(id)` the type is not searchable by id (but still usable via factory-produced objects). Type-based lookup uses built-in type_info by default; with custom id, only id lookup works. Multiple meta types per C++ type allowed.
- Alias: `.type("id"_hs)` makes it searchable by id; aliases must be unique.

### Registration
- Constructors: `.ctor<int, char>()` (arg list); `.ctor<&free_fn>()` (free function returning exact type). Default constructor auto-generated when possible.
- Data: `.data<&T::static_var>("static"_hs)`, `.data<&T::member>("member"_hs)`, `.data<&global>("g"_hs)`. Getter/setter pair: `.data<setter, getter>("id"_hs)` (free or member, any arg counts); `.data<nullptr, &T::member>("id"_hs)` = read-only.
- Functions: `.func<&T::static_fn>("id"_hs)`, `.func<&T::member_fn>("id"_hs)`, `.func<&free_fn>("id"_hs)`. Overloads resolved at runtime by argument types.
- Bases: on derived factory `.base<Base>()`. Enables implicit upcast at runtime.
- Conversions: `meta_factory<double>{}.conv<int>()`. Preferred over automatic ones.
- Constants/enums: `meta_factory<E>{}.data<E::a_value>("a_value"_hs)`; `meta_factory<int>{}.data<2048>("max_int"_hs)`.

### meta_any
- Like `entt::any` but also supports containers and pointer-like types.
- Alias: `entt::forward_as_meta(v)`, `std::in_place_type<T &>(v)`, `any.as_ref()`. Ownership: `meta_any{std::in_place, ptr}`.
- Empty (`meta_any{}`) = failed call. `meta_any{std::in_place_type<void>}` = successful void-returning call (valid, distinct from empty).
- Cast: `try_cast<T>()` (ptr or null), `cast<T>()`, `allow_cast<T>()` (enables conversion, incl. arithmetic/enums automatically), `allow_cast(meta_type)`. No `any_cast` equivalent.
- Create via `meta_type.construct(args...)` (may be invalid if no match).

### Lookup
- `entt::resolve<T>()`; `entt::resolve("id"_hs)` (also aliases); `entt::resolve(entt::type_id<T>())`; `entt::resolve()` iterable over `[id, type]` pairs.
- Returned `meta_type` / `meta_data` / `meta_func` are bool-convertible for validity.
- `.data(id)` and `.func(id)` search base hierarchy; second bool arg `false` restricts to top-level.
- Iterable top-level ranges: `resolve<T>().base()`, `.data()`, `.func()`, etc. (each yields `[id, obj]`).
- `meta_data`: query const/static, type; `get(instance)` (use `{}` for static/constant) returns `meta_any`; set via setter.
- `meta_func`: query const/static, arg count, return and param meta types; invoke, returns `meta_any`.
- Conversion functions are internal.
- Example: `auto v = entt::resolve<my_enum>().data("a_value"_hs).get({}).cast<my_enum>();`

### Names
- `.type("type"_hs, "my_type")`, `.data<&v>("d"_hs, "variable")`, `.func<&f>("f"_hs, "function")`. Compact: `.type("my_type")` (hashes name to id).
- Name strings must be string literals (not copied).
- `meta_type::name()`, `meta_data::name()`, `meta_func::name()` return `std::string_view` (EnTT master). No string-based lookup (only numeric ids).

### Containers
- Include `container.hpp`. Std containers supported (except `std::string`). Custom: specialize `meta_sequence_container_traits` / `meta_associative_container_traits`. Empty specialization disables detection.
- Detection: `meta_any any = forward_as_meta(vec); if(auto v = any.as_sequence_container(); v) {...}` (or check `any.type().is_sequence_container()`). Associative: `as_associative_container()`. Proxies bool-convert to validity; invalid for non-containers.
- Sequence proxy: `value_type()`, `size()`, `resize(n)`, `clear()`, `reserve(n)` (bool results; fixed-size fail), `begin()`/`end()` (input iterators yielding `meta_any`, no indirection op), `insert(it, value)` → `(it, bool)`, `erase(it)` → `(it, bool)`, `operator[](pos)` → `meta_any` referencing element (may be slow, e.g. list).
- Associative proxy: `key_only()`, `key_type()`, `mapped_type()` (invalid for key-only), `value_type()` (e.g. `int` for set, `pair<const K, V>` for map), `size()`, `clear()`, `reserve()` (not for std maps), `begin()`/`end()` yielding `pair<meta_any key, meta_any value>` (value invalid for key-only; key by copy, value referencing element), `insert(hint, key, value)` → bool, `erase(key)` → bool, `operator[](key)` → `meta_any`.
- No double check needed: check proxy validity or type.

### Pointer-like types
- Built-in: raw pointers, `unique_ptr`, `shared_ptr`. Include `pointer.hpp` for more. Mark custom type with `using is_meta_pointer_like = void;` or specialize `is_meta_pointer_like`.
- `if(any.type().is_pointer_like()) { if(entt::meta_any ref = *any; ref) {...} }`. `*any` returns reference-like `meta_any` (invalid if not pointer-like); modifying it modifies pointee (unless const).
- Custom deref: ADL function `dereference_meta_pointer_like(ptr)`, or specialize `entt::adl_meta_pointer_like<T>` with static `dereference(ptr)`.

### Template info
- Include `template.hpp`. For `T = X<Args...>`: `type.is_template_specialization()`, `type.template_type()` (`meta_class_template_tag`), `type.template_arity()`, `type.template_arg(i)`.
- Custom: specialize `entt::meta_template_traits<Wrapper<Sig>>` with `using class_type = meta_class_template_tag<Wrapper>;` and `using args_type = type_list<Ret, Args...>;`. Not verified by library.

### Automatic features
- Arithmetic conversions and scoped/unscoped enum → underlying conversions are automatic: `meta_any{42}.allow_cast<double>()` then `cast<double>()`; `allow_cast(resolve<int>())` for enum values.
- Default constructors: default-constructible types get meta ctor automatically: `entt::resolve<int>().construct()`.
- `meta_type.from_void(ptr)` → `meta_any`: static cast, no type check.

### Policies (per ctor/data/func)
- `as_value_t` (default): return by copy, wrapped with original meta type.
- `as_void_t`: discard return (returns empty wrapper but still invokes). For data: not readable.
- `as_ref_t`: reference, adapts to object/return constness. `as_cref_t`: always const ref.
- `as_is_t`: reference returns keep constness; all other returns copied.
- Usage: `.func<&T::f, entt::as_void_t>("f"_hs)`, `.data<&T::m, entt::as_ref_t>("m"_hs)`.

### User data
- Traits (up to 16 bits, fast): `meta_factory<T>{}.traits(my_traits::required | my_traits::hidden);` Accumulate across calls (not reset). Reset to a specific object by re-targeting the factory (`.data<...>(...).traits(...)`). Read: `resolve<T>().traits<my_traits>()` (type must be repeated, erased at registration). Works on types, data, functions.
- Custom data (arbitrary type, overwrite on each call): `meta_factory<T>{}.custom<type_data>("name");` (args forwarded). Read: `const type_data &v = resolve<T>().custom();` or pointer (null on mismatch). Works on types, data, functions. Reading value then setting via factory updates it.

### Unregister
- `entt::meta_reset<T>()`, `entt::meta_reset("id"_hs)`, `entt::meta_reset()` (all). Clears members/conversions/etc., not base links. Id becomes unavailable; type can be re-registered later with different name/form.

### Meta context
- Default: `auto &&ctx = entt::locator<entt::meta_context>::value_or();`. Replace via `std::swap(ctx, other)` (testing, multiple sets).
- Custom context: `entt::meta_ctx ctx{}; entt::meta_factory<T>{ctx}.type("id"_hs);`. Create: `entt::meta_any any{ctx, std::in_place_type<T>};`. Lookup: `entt::resolve(ctx, "id"_hs)`.
- Pass context at entry points (resolve, meta_any/meta_handle construction, factory creation). Returned `meta_type` carries its context.

## SIGNAL / EVENTS

### Delegate (lightweight function holder; no alloc)
- `entt::delegate<int(int)> d{};` default = empty. Calling empty = UB. Check with `if(d)`. Clear with `d.reset()`.
- Connect: `d.connect<&f>()` (free); `d.connect<&S::m>(instance)` (member); `d.connect<&S::m>()` (unbound member: function type must include `S&`/`S*`/`const S&` as first param: `delegate<void(S&, int)>`, then call `d(instance, 42)`).
- Data members: `delegate<V()>`, value convertible to return.
- Payload: free function `void g(const char &c, int i)` connects with `d.connect<&g>(c)`; delegate type `void(int)` (payload removed from type). Payload must be a reference type matching.
- Fewer args: listener may take fewer params; extra args are dropped (first N, then last N; watch conversions). No arbitrary arg selection.
- Constructor form: `entt::delegate<int(int)> d{entt::connect_arg<&f>};`
- Listeners need only be invocable with delegate args and return-convertible; not strictly equal signature.
- Runtime form: function type `Ret(Args...)`, listener `Ret(const void *, Args...)`. `entt::delegate d{&func, &value};` (deduced) or `d.connect(&func, &value)`. Restrictions: no currying, arg lists must match, types must coincide exactly (no conversions).
- Non-capturing lambdas decay: `entt::delegate d{+[](const void *p, int v){...}, &inst};` / `d.connect(lambda, &inst)`. Same restrictions.
- Raw access: `d.target(&other, 42)` (bypasses semantics; risky). Useful to identify delegates by traits.

### Signal handler (`sigh`) and sink
- `entt::sigh<void(int, char)> signal;` (private member; expose only `sink`).
- `entt::sink sink{signal};` → `connect<&foo>()`, `connect<&L::bar>(instance)`, `disconnect<&foo>()`, `disconnect<&L::bar>(instance)`, `disconnect(&instance)` (all members of that instance), `disconnect()` (all).
- `connect` returns `connection`; `connection.release()` breaks it. `scoped_connection` (from connection) disconnects on scope exit.
- `signal.size()`, `signal.empty()`, `signal.swap(other)`.
- Publish: `signal.publish(42, 'c');` (listeners may be invoked with convertible args; return values discarded).
- Collect: `signal.collect(collector)`. Collector: `operator()(ReturnTypeConvertible)` returning bool; `true` stops collection early. Lambdas ok; functors passed as `std::ref(functor)` (collector is copied otherwise).
- Users manage listener lifetimes (disconnect before destruction to avoid crashes).

### Event dispatcher
- `entt::dispatcher dispatcher{};`. Queues created lazily (no announcing types).
- Listeners: free functions, member functions, template/lambdas; signature `(Event &)` for any event type. Lambdas/templates treated as free functions.
- Connect/disconnect via sink: `dispatcher.sink<E>().connect<&fn>()`, `dispatcher.sink<E>().connect<&L::on>(listener)`; `disconnect<&fn>()`, `disconnect<&L::on>(listener)`, `disconnect(&listener)` (all members of instance). Don't connect inside handlers (UB).
- Immediate: `dispatcher.trigger(E{...})`: listeners run now; order unspecified (for urgent events).
- Queued: `dispatcher.enqueue<E>(args...)` or `dispatcher.enqueue(E{...})`; flush with `dispatcher.update<E>()` (one type) or `dispatcher.update()` (all). Call once per tick for loop-driven dispatch.
- Named queues: `dispatcher.sink<E>("custom"_hs).connect<&L::recv>(listener);` `dispatcher.enqueue_hint<E>("custom"_hs, args...);` (named enqueue uses `enqueue_hint`).

### Event emitter (async-friendly, wraps libuv-like APIs)
- `struct my_emitter: entt::emitter<my_emitter> { ... };` `my_emitter e{};`
- Listener: movable callable with signature `void(Event &, my_emitter &)`. Attach: `e.on<E>(listener)` (free, lambda, functor, std::function).
- Remove: `e.erase<E>()` (listener for E); `e.clear()` (all).
- Publish: `e.publish(E{42})` (invokes listener for E, passes emitter).
- Queries: `e.empty()` (any listener), `e.contains<E>()` (listener for E).
- Handlers created on demand; no need to declare event list up front.

## QUICK RULES SUMMARY
- Ids: `"x"_hs`; numeric ids are interchangeable; `type_index` is run-dependent; `type_hash` is stable by default.
- Registry is not thread-safe; never change component sets concurrently with iteration of those sets.
- Prefer views; use groups for hot paths; use runtime views only for runtime types.
- Don't store views/runtime views; create and discard.
- Erase/destroy during iteration only for the current entity; defer otherwise.
- Destroy listeners fire after components are removed (entity signals) / before removal (component signals).
- Before destroying a registry: `clear()`; disconnect reactive storages from observed signals manually.
- Delegates/signals/dispatchers: never call an empty delegate; don't connect/disconnect inside listeners.
- Meta: `resolve` then `.data/.func/.base/.construct`; check validity before use; `meta_any` cast/allow_cast explicit for conversions.