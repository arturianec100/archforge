#include <cstdint>// ENTT_ID_TYPE is spelled with std::uint64_t below

#ifndef ENTT_ID_TYPE
#define ENTT_ID_TYPE std::uint32_t
#endif

#include <entt/core/hashed_string.hpp>

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

static_assert(sizeof(entt::hashed_string::hash_type) == 4, "FNV-1a 32 hash required");

namespace {

constexpr const char* PROJECT_ROOT = PROJECT_ROOT_DIR;
constexpr const char* OUTPUT_FILE = "stable_ids.txt";

}// namespace

int main() {
    const std::vector<std::string> names{
        "",
        "a",
        "foobar",
        "arf::weapon_stats",
        "arf::counter",
        "damage",
        "ammo",
        "plain",
        "value",
        "increment",
        "reset",
        "value_scaled",
        std::string(64, 'x'),
    };

    std::filesystem::path file_path{std::filesystem::path{PROJECT_ROOT} /
                                    std::filesystem::path{OUTPUT_FILE}};
    std::cout << "Writing stable ids to: "
              << std::filesystem::weakly_canonical(file_path)
              << '\n';

    std::ofstream out{file_path};
    if (!out) {
        return 1;
    }

    for (const auto& name : names) {
        const auto hash = entt::hashed_string{name.data(), name.size()}.value();
        out << name << '\t' << "0x" << std::hex << std::setw(8) << std::setfill('0') << hash
            << '\n';
    }

    return 0;
}
