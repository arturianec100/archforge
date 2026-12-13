#include <entt/entt.hpp>

#include <cstdio>

namespace {

struct PublicFields {
    int health = 10;
    float speed = 1.0f;
};

class Holder {
public:
    int get() const {
        return value_;
    }

    void set(int value) {
        value_ = value;
    }

private:
    int value_ = 0;
};

}// namespace

int main() {
    using namespace entt::literals;

    entt::meta_factory<PublicFields>{}
        .data<&PublicFields::health>("health")
        .data<&PublicFields::speed>("speed");

    entt::meta_factory<Holder>{}
        .data<&Holder::set, &Holder::get>("value")
        .func<&Holder::set>("set");

    PublicFields fields{};
    const auto public_type = entt::resolve<PublicFields>();
    const auto health = public_type.data("health"_hs);
    health.set(fields, 42);
    std::printf("public field health = %d\n", health.get(fields).cast<int>());

    Holder holder;
    const auto holder_type = entt::resolve<Holder>();
    const auto value = holder_type.data("value"_hs);
    value.set(holder, 7);
    std::printf("private field via getter/setter = %d\n", value.get(holder).cast<int>());

    const auto set_func = holder_type.func("set"_hs);
    const auto good = set_func.invoke(holder, 9);
    std::printf("one-arg invoke valid = %s, value = %d\n", good ? "yes" : "no", holder.get());

    const auto bad = set_func.invoke(holder);
    std::printf("wrong-arg-count result = %s\n", bad ? "non-empty" : "empty");

    return 0;
}
