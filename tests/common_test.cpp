#include "common/asset_id.h"
#include "common/circular_buffer.h"
#include "common/flat_map.h"
#include "common/handle.h"
#include "common/hashed_string.h"
#include "common/move_only_function.h"
#include "common/small_vector.h"
#include "common/unordered_flat_map.h"

#include <doctest/doctest.h>

#include <array>
#include <memory>
#include <type_traits>
#include <utility>

namespace {

struct FirstHandleTag;
struct SecondHandleTag;

using TestHandle = arf::Handle<FirstHandleTag>;
using OtherHandle = arf::Handle<SecondHandleTag>;

static_assert(sizeof(TestHandle) == 8);
static_assert(std::is_trivially_copyable_v<TestHandle>);
static_assert(!std::is_convertible_v<TestHandle, OtherHandle>);
static_assert(!std::is_convertible_v<OtherHandle, TestHandle>);
static_assert(!std::is_constructible_v<OtherHandle, TestHandle>);
static_assert(!std::is_constructible_v<TestHandle, OtherHandle>);
static_assert(std::is_same_v<arf::flat_map<int, int>, boost::container::flat_map<int, int>>);
static_assert(
    std::is_same_v<arf::unordered_flat_map<int, int>, boost::unordered_flat_map<int, int>>);
static_assert(std::is_same_v<arf::small_vector<int, 8>, boost::container::small_vector<int, 8>>);
static_assert(std::is_same_v<arf::circular_buffer<int>, boost::circular_buffer<int>>);

}// namespace

TEST_CASE("common: handles default invalid and generation zero is invalid (B1, B9)") {
    const TestHandle default_handle;
    const TestHandle zero_generation{42, 0};
    const TestHandle issued_handle{0, 1};

    CHECK_FALSE(default_handle.valid());
    CHECK(default_handle.index() == 0);
    CHECK(default_handle.generation() == 0);
    CHECK_FALSE(zero_generation.valid());
    CHECK(issued_handle.valid());
}

TEST_CASE("common: handle equality compares index and generation (B2)") {
    const TestHandle original{7, 3};

    CHECK(original == TestHandle{7, 3});
    CHECK(original != TestHandle{8, 3});
    CHECK(original != TestHandle{7, 4});
}

TEST_CASE("common: handles order by index then generation and work as map keys (B11)") {
    const TestHandle earlier_index{1, 9};
    const TestHandle later_index{2, 1};
    const TestHandle earlier_generation{2, 1};
    const TestHandle later_generation{2, 2};

    CHECK(earlier_index < later_index);
    CHECK(earlier_generation < later_generation);

    arf::flat_map<TestHandle, int> ordered;
    ordered.emplace(later_generation, 22);
    ordered.emplace(earlier_index, 19);
    CHECK(ordered.at(earlier_index) == 19);
    CHECK(ordered.at(later_generation) == 22);

    arf::unordered_flat_map<TestHandle, int> hashed;
    hashed.emplace(earlier_index, 19);
    hashed.emplace(later_generation, 22);
    CHECK(hashed.at(earlier_index) == 19);
    CHECK(hashed.at(later_generation) == 22);
}

TEST_CASE("common: hashed string literal and runtime hashes match (B4)") {
    using namespace arf::literals;
    constexpr auto compile_time = "archforge"_hs;
    const arf::hashed_string runtime{"archforge", 9};

    CHECK(compile_time == runtime);
}

TEST_CASE("common: known strings have fixed hash values (B5)") {
    using namespace arf::literals;
    constexpr std::array known_hashes{
        std::pair{"hello"_hs, arf::uint64_t{0xa430d84680aabd0b}},
        std::pair{"world"_hs, arf::uint64_t{0x4f59ff5e730c8af3}},
        std::pair{"asset"_hs, arf::uint64_t{0xc93b8ebcc208569b}},
    };

    for (const auto& [text_hash, expected] : known_hashes) {
        CHECK(text_hash.value() == expected);
    }
}

TEST_CASE("common: golden stable ids match FNV-1a 64 (B5, ADR-019)") {
    using namespace arf::literals;
    // Copy of tests/golden/stable_ids.txt (name<TAB>hash). The file is the source;
    // this table must match it. Embedded (no file read) so the test runs on
    // native and on emscripten/nodejs.
    constexpr std::array golden_hashes{
        std::pair{""_hs, arf::uint64_t{0xcbf29ce484222325}},
        std::pair{"a"_hs, arf::uint64_t{0xaf63dc4c8601ec8c}},
        std::pair{"foobar"_hs, arf::uint64_t{0x85944171f73967e8}},
        std::pair{"arf::weapon_stats"_hs, arf::uint64_t{0x3f52cfde51184450}},
        std::pair{"arf::counter"_hs, arf::uint64_t{0xa5dabdf918c86394}},
        std::pair{"damage"_hs, arf::uint64_t{0x7f6308be8ab37fc0}},
        std::pair{"ammo"_hs, arf::uint64_t{0x8c7e9f83af1a970f}},
        std::pair{"plain"_hs, arf::uint64_t{0xfd4d194e1652b207}},
        std::pair{"value"_hs, arf::uint64_t{0x7ce4fd9430e80cea}},
        std::pair{"increment"_hs, arf::uint64_t{0x1d5858eba2deedbe}},
        std::pair{"reset"_hs, arf::uint64_t{0x0f136ff2c086b760}},
        std::pair{"value_scaled"_hs, arf::uint64_t{0x57898b286d419891}},
        std::pair{
            "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"_hs,
            arf::uint64_t{0xb96a5acbb56db825}},
    };

    for (const auto& [text_hash, expected] : golden_hashes) {
        CHECK(text_hash.value() == expected);
    }
}

TEST_CASE("common: move_only_function starts empty and accepts move-only callables (B6, B7)") {
    arf::move_only_function<int()> empty;
    CHECK(empty == nullptr);

    arf::move_only_function<int()> function{[value = std::make_unique<int>(42)] { return *value; }};
    CHECK(function != nullptr);

    arf::move_only_function<int()> moved{std::move(function)};
    CHECK(function == nullptr);
    REQUIRE(moved != nullptr);
    CHECK(moved() == 42);

    arf::move_only_function<int()> assigned;
    assigned = std::move(moved);
    CHECK(moved == nullptr);
    REQUIRE(assigned != nullptr);
    CHECK(assigned() == 42);
}

TEST_CASE("common: default AssetId means no asset (B12)") {
    const arf::AssetId id;

    CHECK(id.value() == 0);
}

TEST_CASE("common: generated AssetIds are nonzero and distinct per second (B13, B14)") {
    constexpr arf::size_t ID_COUNT = 100;
    constexpr arf::uint64_t SECONDS_SHIFT = 21;
    const std::array<arf::AssetId, ID_COUNT> ids = [] {
        std::array<arf::AssetId, ID_COUNT> generated{};
        for (auto& id : generated) {
            id = arf::AssetId::generate();
        }
        return generated;
    }();

    for (const auto& id : ids) {
        CHECK(id.value() != 0);
        CHECK(id.value() < (arf::uint64_t{1} << 53));
        CHECK((id.value() & 1U) == 0);
    }

    for (arf::size_t first = 0; first < ids.size(); ++first) {
        for (arf::size_t second = first + 1; second < ids.size(); ++second) {
            const auto first_second = ids[first].value() >> SECONDS_SHIFT;
            const auto second_second = ids[second].value() >> SECONDS_SHIFT;
            if (first_second == second_second) {
                CHECK(ids[first] != ids[second]);
            }
        }
    }
}

TEST_CASE("common: copying an AssetId preserves equality (B15)") {
    const arf::AssetId original = arf::AssetId::generate();
    const arf::AssetId copy = original;
    const arf::AssetId same_value{original.value()};

    CHECK(copy == original);
    CHECK(copy.value() == original.value());
    CHECK(same_value == original);
}
