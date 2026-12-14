#pragma once

#include "common/expected.h"
#include "common/numtypes.h"
#include "reflection/stable_id.h"

#include <string>
#include <string_view>
#include <vector>

namespace arf {

enum class PathError {
    Empty,
    MissingName, // ".a", "a..b", "a.", "[0]"
    BadCharacter,// a space, a control or non-ASCII character, a stray ']', text after ']'
    BadIndex,    // "a[]", "a[-1]", "a[1", a number that does not fit size_t
};

struct PathSegment {
    enum class Kind { Name, Index };

    Kind kind = Kind::Name;
    hashed_string::hash_type id = INVALID_STABLE_ID;// Kind::Name
    size_t index = 0;                               // Kind::Index
};

namespace reflection {

// A character of a name in a path: printable ASCII except space, '.', '[' and ']'.
[[nodiscard]] constexpr bool is_path_name_character(const char symbol) noexcept {
    return symbol > ' ' && symbol <= '~' && symbol != '.' && symbol != '[' && symbol != ']';
}

}// namespace reflection

// "transform.position.x", "materials[0].tint". Parsed once; names are resolved at access time.
class PropertyPath {
public:
    // Errors (conventions, 1): the text is outside data.
    [[nodiscard]] static expected<PropertyPath, PathError> parse(std::string_view text);

    [[nodiscard]] const std::string& text() const noexcept {
        return text_;
    }

    [[nodiscard]] const std::vector<PathSegment>& segments() const noexcept {
        return segments_;
    }

private:
    PropertyPath() = default;

    std::string text_;
    std::vector<PathSegment> segments_;
};

}// namespace arf
