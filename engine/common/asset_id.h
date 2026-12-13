#pragma once

#include "common/numtypes.h"

#include <compare>

namespace arf {

class AssetId {
public:
    constexpr AssetId() noexcept = default;
    explicit constexpr AssetId(const uint64_t value) noexcept : value_(value) {
    }

    // Generates a persistent ID. May wait until the next Unix second if the
    // 20-bit per-second counter is exhausted.
    [[nodiscard]] static AssetId generate();

    [[nodiscard]] constexpr uint64_t value() const noexcept {
        return value_;
    }

    friend constexpr auto operator<=>(const AssetId&, const AssetId&) noexcept = default;

private:
    uint64_t value_ = 0;
};

}// namespace arf
