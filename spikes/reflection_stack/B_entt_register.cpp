// Separate translation unit: this part includes entt and registers the same entries.
#include "counter.h"

#include <entt/entt.hpp>

#include <cstdio>
#include <tuple>

using namespace arf::reflection_spike;

int main() {
    entt::meta_factory<Counter> factory;
    std::apply(
        [&factory](auto... entries) { (factory.func<decltype(entries)::ptr>(entries.name), ...); },
        method_list<Counter>::entries);

    const auto type = entt::resolve<Counter>();
    std::size_t count = 0;
    for (auto&& [id, func] : type.func()) {
        (void)id;
        const auto fn_name = func.name();
        std::printf("registered: %.*s\n", static_cast<int>(fn_name.size()), fn_name.data());
        ++count;
    }
    std::printf("registered count = %zu\n", count);
    return count == 4 ? 0 : 1;
}
