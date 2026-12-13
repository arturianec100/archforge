// No entt include in this part: plain compile-time iteration only.
#include "counter.h"

#include <cstdio>
#include <tuple>
#include <type_traits>

namespace {

using namespace arf::reflection_spike;

using entries_t = method_list<Counter>::entries_t;

template <std::size_t N>
using ptr_t = std::remove_cv_t<decltype(std::tuple_element_t<N, entries_t>::ptr)>;

static_assert(std::tuple_size_v<entries_t> == 4);
static_assert(std::is_same_v<ptr_t<0>, void (Counter::*)(int)>);
static_assert(std::is_same_v<ptr_t<1>, void (Counter::*)()>);
static_assert(std::is_same_v<ptr_t<2>, int (Counter::*)() const>);
static_assert(std::is_same_v<ptr_t<3>, int (Counter::*)(int) const>);

#ifdef ARF_SPIKE_WRONG_POINTER_TYPE
// Deliberately wrong expectation, compiled separately to check diagnostics.
static_assert(std::is_same_v<ptr_t<0>, int (Counter::*)() const>);
#endif

}// namespace

int main() {
    std::printf("entries = %zu\n", std::tuple_size_v<entries_t>);
    std::apply([](auto... entries) { ((std::printf("entry: %s\n", entries.name)), ...); },
               method_list<Counter>::entries);
    return 0;
}
