# C++ Style Guide for the Engine and Games

Target: C++20. Compilers: gcc 14, clang 19, clang 24 (emscripten).
Scope: this guide covers `<ranges>` and related algorithms. C++23 and C++26 features are out of scope until the project moves to them.

## 1. Compatibility baseline

Allowed (C++20):
- Views: `views::filter`, `views::transform`, `views::take`, `views::drop`, `views::take_while`, `views::drop_while`, `views::iota`, `views::reverse`, `views::join`, `views::split`, `views::elements`, `views::keys`, `views::values`.
- Algorithms: `ranges::for_each`, `ranges::copy`, `ranges::copy_if`, `ranges::transform`, `ranges::find`, `ranges::find_if`, `ranges::any_of`, `ranges::all_of`, `ranges::none_of`, `ranges::count_if`, `ranges::sort`, `ranges::min_element`, `ranges::max_element`.
- Utilities: `std::erase_if`, `std::span`, `std::optional`.

Forbidden in common code (C++23 and later):
- `ranges::to`, `views::enumerate`, `views::zip`, `views::chunk`, `views::chunk_by`, `views::slide`, `views::join_with`, `views::cartesian_product`, `views::zip_transform`.
- Replacements: use an explicit loop or `std::vector` with `reserve` plus `push_back`; use an index loop instead of `enumerate`; use `chunk_by` replacement via a manual loop.

Use `std::ranges::` algorithms, not `std::` ones, when a range is involved. Do not mix `std::views::` and `std::ranges::` in the same expression unless both are needed.

## 2. When to use ranges and when to use a loop

Use a plain loop or an index loop in hot paths: per-frame systems, per-entity updates, rendering, physics, and anything called more than once per frame. Reasons: debug builds (`-O0`) are much slower with lazy pipelines, and stack traces are long.

Ranges are fine for initialization, tools, editor code, event dispatch with few subscribers, asset loading, and rarely executed paths.

Measure before choosing ranges in a hot path. Keep the ranges version only if the benchmark shows no regression in release and the debug build stays acceptable.

Never store a view in a member or return it from a function unless its source outlives it.

## 3. Ownership and lifetime rules

- Do not create a view from a temporary container: `auto v = make_vector() | views::filter(p);` is a dangling reference.
- Do not store a view past the lifetime of the container it refers to.
- Views are not owners. Materialize into a `std::vector` when the result must outlive the source.
- Pass a range to a function as `std::span<const T>` or as a template `std::ranges::input_range`, not as a view stored in a member.

## 4. Recipes

### 4.1 Dispatch to active subscriptions (lambda captures values)

Preferred, no copies, no allocation. Use this when the callbacks do not change `subscriptions` during the loop:

```cpp
for (const auto& subscription : subscriptions)
    if (subscription.active) subscription.fn(old_mask, new_mask);
```

Ranges form, same behavior, shorter:

```cpp
std::ranges::for_each(subscriptions | std::views::filter(&Subscription::active),
                      [=](const Subscription& s) { s.fn(old_mask, new_mask); });
```

If callbacks may subscribe or unsubscribe during dispatch, take a snapshot first. Use an explicit `std::vector` with `reserve`, because `ranges::to` is C++23:

```cpp
std::vector<Subscription> registered;
registered.reserve(subscriptions.size());
std::ranges::copy_if(subscriptions, std::back_inserter(registered),
                     &Subscription::active);
for (const auto& subscription : registered)
    subscription.fn(old_mask, new_mask);
```

### 4.2 Remove inactive elements

Use `std::erase_if`, not `remove_if` followed by `erase`:

```cpp
std::erase_if(subscriptions, [](const Subscription& s) { return !s.active; });
```

### 4.3 Collect visible or active objects for a frame

Use a reused buffer to avoid per-frame allocation. Clear it and reserve only once:

```cpp
visible.clear();
std::ranges::copy_if(objects, std::back_inserter(visible),
                     [&](const Object& o) { return o.bounds.intersects(camera); });
```

In hot paths with many objects, prefer an index loop and measure.

### 4.4 Find by handle, return optional

Return `std::optional` (or a pointer) when the handle may be missing:

```cpp
std::optional<std::reference_wrapper<Entity>> find_entity(std::span<Entity> entities, EntityId id) {
    auto it = std::ranges::find(entities, id, &Entity::id);
    if (it == entities.end()) return std::nullopt;
    return std::ref(*it);
}
```

Use `std::ranges::find` with a projection. Do not write a lambda that only compares a member.

### 4.5 Fill a buffer from a source (vertices, render commands)

Reserve the target, then transform into it:

```cpp
std::vector<Vertex> out;
out.reserve(src.size());
std::ranges::transform(src, std::back_inserter(out), &to_vertex);
```

For fixed-size GPU buffers, write directly into the mapped memory with `ranges::transform` into a `std::span`.

### 4.6 Sort by key with a projection

Use projections instead of comparison lambdas that only read a member:

```cpp
std::ranges::sort(drawables, std::ranges::less{}, &Drawable::z_order);
```

Use a stable sort when equal keys must keep their order: `std::ranges::stable_sort`.

## 5. Anti-patterns

- Creating a view from a temporary: `for (auto x : get_list() | views::filter(p))` is fine inside the loop expression, but storing `auto v = get_list() | views::filter(p);` is a dangling view.
- Storing a view in a class member or returning one from a function whose source is local.
- Using `std::views::` and `std::ranges::` names interchangeably. Use `std::views::` for adaptors and `std::ranges::` for algorithms.
- Using C++23 functions (`ranges::to`, `enumerate`, `zip`, `chunk_by`) in common code.
- Using ranges in per-frame hot paths without a benchmark in release and debug builds.
- Calling `ranges::sort` or `ranges::stable_sort` with a lambda that only returns a member, instead of a projection.
- Modifying a container while iterating a view over it, including `subscribe`/`unsubscribe` from inside a callback.
- Using `views::filter` with a predicate that has side effects; filters may be evaluated more than once.
