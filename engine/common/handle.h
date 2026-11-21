#pragma once

#include <compare>
#include <cstddef>
#include <cstdint>

namespace arf {

// Runtime reference to an object in some storage: index + generation.
// Handle does not know whether it is stale. The storage that issued it checks
// and returns empty (modules/common.md, Design rules, ADR-005).
// Tag is only a name and may be an incomplete type: `struct TimerTag;`.
template <class Tag>
class Handle {
public:
    using Index = std::uint32_t;
    using Generation = std::uint32_t;

    // Invalid handle: index 0, generation 0 (B1).
    constexpr Handle() noexcept = default;

    // Called by the storage that issues handles. Generation 0 is invalid (B9).
    constexpr Handle(Index index, Generation generation) noexcept
        : index_(index), generation_(generation) {
    }

    [[nodiscard]] constexpr Index index() const noexcept {
        return index_;
    }

    [[nodiscard]] constexpr Generation generation() const noexcept {
        return generation_;
    }

    // True if generation != 0. Does not ask any storage.
    [[nodiscard]] constexpr bool valid() const noexcept {
        return generation_ != 0;
    }

    // Equality: index and generation both equal (B2).
    // Order: by index, then by generation (B11).
    friend constexpr auto operator<=>(const Handle&, const Handle&) noexcept = default;

    // Found by ADL for boost::hash, used by boost::unordered_flat_map (B11, verify).
    // Folds 64 bits into size_t, so it also works where size_t is 32 bits (wasm32).
    friend constexpr std::size_t hash_value(const Handle& handle) noexcept {
        const std::uint64_t combined =
            (static_cast<std::uint64_t>(handle.index_) << 32) | handle.generation_;
        return static_cast<std::size_t>(combined ^ (combined >> 32));
    }

private:
    Index index_ = 0;
    Generation generation_ = 0;
};

}// namespace arf
