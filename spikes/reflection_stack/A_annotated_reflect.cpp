#include "annotated.h"

#include <reflect.hpp>

#include <cstdio>
#include <string_view>
#include <type_traits>

namespace {

using namespace arf::reflection_spike;

using damage_t = annotated<float, category("Combat"), range(0.0f, 500.0f)>;

struct WeaponStats {
    damage_t damage = 10.0f;
    annotated<int> ammo = 30;
    float plain = 1.0f;
};

constexpr void print_view(const std::string_view value) {
    std::printf("%.*s", static_cast<int>(value.size()), value.data());
}

static_assert(reflect::size<WeaponStats>() == 3);
static_assert(std::is_same_v<reflect::member_type<0, WeaponStats>, damage_t>);
static_assert(std::is_same_v<reflect::member_type<1, WeaponStats>, annotated<int>>);
static_assert(std::is_same_v<reflect::member_type<2, WeaponStats>, float>);
static_assert(std::is_same_v<strip_annotations_t<damage_t>, float>);

}// namespace

int main() {
    WeaponStats stats{};

    std::printf("reflect::size = %zu\n", reflect::size(stats));

    constexpr auto name0 = reflect::member_name<0>(stats);
    constexpr auto name1 = reflect::member_name<1>(stats);
    std::printf("member_name<0> = ");
    print_view(name0);
    std::printf("\nmember_name<1> = ");
    print_view(name1);
    std::printf("\n");

    float damage = reflect::get<"damage">(stats);
    std::printf("get<\"damage\"> = %.1f\n", damage);

    const auto member0_type = reflect::type_name(reflect::get<0>(stats));
    std::printf("field 0 type = ");
    print_view(member0_type);
    std::printf("\n");

    bool visit_saw_annotated = false;
    reflect::visit(
        [&](auto&& a0, auto&& a1, auto&& a2) {
            using arg0_t = std::remove_cvref_t<decltype(a0)>;
            using arg1_t = std::remove_cvref_t<decltype(a1)>;
            using arg2_t = std::remove_cvref_t<decltype(a2)>;
            visit_saw_annotated = std::is_same_v<arg0_t, damage_t>;
            static_assert(std::is_same_v<arg0_t, damage_t>);
            static_assert(std::is_same_v<arg1_t, annotated<int>>);
            static_assert(std::is_same_v<arg2_t, float>);
            (void)a0;
            (void)a1;
            (void)a2;
        },
        stats);
    std::printf("visit sees annotated<float,...> = %s\n", visit_saw_annotated ? "yes" : "no");

    std::printf("sizeof(annotated<float>) = %zu\n", sizeof(annotated<float>));
    std::printf("sizeof(annotated<float, range>) = %zu\n",
                sizeof(annotated<float, range(0.0f, 1.0f)>));
    std::printf("sizeof(annotated<float, category>) = %zu\n",
                sizeof(annotated<float, category("Combat")>));
    std::printf("sizeof(annotated<float, category, range, unit>) = %zu\n",
                sizeof(annotated<float, category("Combat"), range(0.0f, 500.0f), unit("m/s")>));

    return 0;
}
