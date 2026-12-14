#pragma once

#include "common/numtypes.h"
#include "logging/check.h"

#include <reflect>

#include <array>
#include <initializer_list>
#include <optional>
#include <string_view>
#include <type_traits>

namespace arf {

// An enum with a fixed underlying type (every enum class). Names are searched in 0..128;
// enum_min() and enum_max() next to the enum change the range (libs/reflect.md).
template <class E>
concept named_enum = std::is_enum_v<E> && requires { E{0}; };

// Empty for a value with no name (B13).
template <named_enum E>
[[nodiscard]] constexpr std::string_view name_of(const E value) noexcept {
    return ::reflect::enum_name(value);
}

namespace reflection::detail {

template <named_enum E, class Visitor>
consteval void for_each_named_value(Visitor visitor) {
    using ::reflect::enum_max;
    using ::reflect::enum_min;
    const auto last = static_cast<int64_t>(enum_max(E{}));
    for (auto raw = static_cast<int64_t>(enum_min(E{})); raw <= last; ++raw) {
        const auto value = static_cast<E>(raw);
        if (!name_of(value).empty()) {
            visitor(value);
        }
    }
}

template <named_enum E>
[[nodiscard]] consteval size_t count_named_values() {
    size_t count = 0;
    for_each_named_value<E>([&count](E) { ++count; });
    return count;
}

template <named_enum E>
[[nodiscard]] consteval auto collect_named_values() {
    std::array<E, count_named_values<E>()> values{};
    size_t index = 0;
    for_each_named_value<E>([&](const E value) { values[index++] = value; });
    return values;
}

template <named_enum E>
inline constexpr auto ENUM_VALUES = collect_named_values<E>();

}// namespace reflection::detail

// All named values, ascending.
template <named_enum E>
[[nodiscard]] constexpr const auto& enum_values() noexcept {
    return reflection::detail::ENUM_VALUES<E>;
}

// Errors (conventions, 1): empty for an unknown name (B13).
template <named_enum E>
[[nodiscard]] constexpr std::optional<E> value_of(const std::string_view text) noexcept {
    for (const E value : enum_values<E>()) {
        if (name_of(value) == text) {
            return value;
        }
    }
    return std::nullopt;
}

// A set of flags. An enumerator is a bit number (0, 1, 2 ...), not a mask; at most 64.
// Errors (conventions, 3): a value outside 0..63 is reported by check and ignored.
template <named_enum E>
class flag_set {
public:
    constexpr flag_set() noexcept = default;

    constexpr flag_set(const std::initializer_list<E> flags) noexcept {
        for (const E flag : flags) {
            set(flag);
        }
    }

    // Keeps bits that have no name.
    [[nodiscard]] static constexpr flag_set from_bits(const uint64_t bits) noexcept {
        flag_set result;
        result.bits_ = bits;
        return result;
    }

    [[nodiscard]] constexpr uint64_t bits() const noexcept {
        return bits_;
    }

    [[nodiscard]] constexpr bool empty() const noexcept {
        return bits_ == 0;
    }

    [[nodiscard]] constexpr bool has(const E flag) const noexcept {
        return (bits_ & mask(flag)) != 0;
    }

    constexpr void set(const E flag, const bool enabled = true) noexcept {
        bits_ = enabled ? (bits_ | mask(flag)) : (bits_ & ~mask(flag));
    }

    friend constexpr bool operator==(const flag_set&, const flag_set&) noexcept = default;

private:
    [[nodiscard]] static constexpr uint64_t mask(const E flag) noexcept {
        const auto bit = static_cast<uint64_t>(flag);
        if (bit >= 64) {
            static_cast<void>(ARF_CHECK(bit < 64, "flag is out of range"));
            return 0;
        }
        return uint64_t{1} << bit;
    }

    uint64_t bits_ = 0;
};

}// namespace arf
