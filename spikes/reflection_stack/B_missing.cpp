// Intentional negative test: method_list<Other> has no specialization.
// Not part of the build; compiled separately only to record the first error.
#include "counter.h"

#include <tuple>

namespace arf::reflection_spike {
struct Other {};
}// namespace arf::reflection_spike

int main() {
    std::apply([](auto... entries) { ((void)entries.name, ...); },
               arf::reflection_spike::method_list<arf::reflection_spike::Other>::entries);
    return 0;
}
