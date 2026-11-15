#include <doctest/doctest.h>

#include "engine/engine.h"

#include <string_view>

TEST_CASE("engine library is linked")
{
    CHECK(std::string_view{archforge::engine_name()} == "archforge");
}