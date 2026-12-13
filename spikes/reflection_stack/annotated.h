#pragma once

#include <common/fixed_string.hpp>

#include <cstddef>
#include <type_traits>

namespace arf::reflection_spike {

// The repo fixed_string is a class template fixed_string<N>; a non-static member
// must name a concrete N. Deduce N from the literal at the call site instead.
template <std::size_t N>
struct category_attr {
    fixed_string<N> name;
};

struct range_attr {
    float min;
    float max;
};

template <std::size_t N>
struct unit_attr {
    fixed_string<N> symbol;
};

template <std::size_t N>
constexpr category_attr<N - 1> category(const char (&name)[N]) {
    return {fixed_string<N - 1>{name}};
}

constexpr range_attr range(float min, float max) {
    return {min, max};
}

template <std::size_t N>
constexpr unit_attr<N - 1> unit(const char (&symbol)[N]) {
    return {fixed_string<N - 1>{symbol}};
}

template <class T, auto... Attrs>
struct annotated {
    T value{};

    constexpr annotated() = default;

    constexpr annotated(const T& v) : value(v) {
    }

    constexpr annotated(T&& v) : value(static_cast<T&&>(v)) {
    }

    constexpr annotated& operator=(const T& v) {
        value = v;
        return *this;
    }

    constexpr annotated& operator=(T&& v) {
        value = static_cast<T&&>(v);
        return *this;
    }

    constexpr operator T&() noexcept {
        return value;
    }

    constexpr operator const T&() const noexcept {
        return value;
    }
};

template <class X>
struct strip_annotations {
    using type = X;
};

template <class T, auto... Attrs>
struct strip_annotations<annotated<T, Attrs...>> {
    using type = T;
};

template <class X>
using strip_annotations_t = typename strip_annotations<X>::type;

static_assert(sizeof(annotated<float>) == sizeof(float));
static_assert(sizeof(annotated<float, range_attr{0.0f, 1.0f}>) == sizeof(float));
static_assert(sizeof(annotated<float, category("Combat")>) == sizeof(float));

static_assert(std::is_same_v<strip_annotations_t<annotated<int>>, int>);
static_assert(std::is_same_v<strip_annotations_t<float>, float>);

}// namespace arf::reflection_spike
