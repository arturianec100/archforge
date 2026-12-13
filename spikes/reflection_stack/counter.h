#pragma once

#include <tuple>

namespace arf::reflection_spike {

class Counter {
public:
    void increment(int step = 1);
    void reset();
    int value() const;
    int value(int scale) const;

private:
    int count_ = 0;
};

template <auto Ptr>
struct method {
    static constexpr auto ptr = Ptr;
    const char* name;
};

template <class T>
struct method_list;

template <>
struct method_list<Counter> {
    using entries_t = std::tuple<method<&Counter::increment>,
                                 method<&Counter::reset>,
                                 method<static_cast<int (Counter::*)() const>(&Counter::value)>,
                                 method<static_cast<int (Counter::*)(int) const>(&Counter::value)>>;

    static constexpr entries_t entries{
        method<&Counter::increment>{"increment"},
        method<&Counter::reset>{"reset"},
        method<static_cast<int (Counter::*)() const>(&Counter::value)>{"value"},
        method<static_cast<int (Counter::*)(int) const>(&Counter::value)>{"value_scaled"}};
};

}// namespace arf::reflection_spike
