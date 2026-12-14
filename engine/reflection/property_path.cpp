#include "reflection/property_path.h"

#include <limits>

namespace arf {

namespace {

// Reads "[digits]" that starts at position and moves position past ']'.
expected<size_t, PathError> parse_index(const std::string_view text, size_t& position) {
    constexpr size_t LIMIT = std::numeric_limits<size_t>::max();
    ++position;
    size_t index = 0;
    size_t digits = 0;
    while (position < text.size() && text[position] >= '0' && text[position] <= '9') {
        const auto digit = static_cast<size_t>(text[position] - '0');
        if (index > (LIMIT - digit) / 10) {
            return make_unexpected(PathError::BadIndex);
        }
        index = index * 10 + digit;
        ++position;
        ++digits;
    }
    if (digits == 0 || position >= text.size() || text[position] != ']') {
        return make_unexpected(PathError::BadIndex);
    }
    ++position;
    return index;
}

}// namespace

expected<PropertyPath, PathError> PropertyPath::parse(const std::string_view text) {
    if (text.empty()) {
        return make_unexpected(PathError::Empty);
    }

    PropertyPath path;
    path.text_ = text;
    size_t position = 0;
    while (true) {
        const size_t begin = position;
        while (position < text.size() && reflection::is_path_name_character(text[position])) {
            ++position;
        }
        if (position == begin) {
            const bool is_separator =
                position == text.size() || text[position] == '.' || text[position] == '[';
            return make_unexpected(is_separator ? PathError::MissingName
                                                : PathError::BadCharacter);
        }
        const std::string_view name = text.substr(begin, position - begin);
        path.segments_.push_back(
            PathSegment{PathSegment::Kind::Name, reflection::detail::hash_name(name), 0});

        while (position < text.size() && text[position] == '[') {
            const expected<size_t, PathError> index = parse_index(text, position);
            if (!index) {
                return make_unexpected(index.error());
            }
            path.segments_.push_back(
                PathSegment{PathSegment::Kind::Index, INVALID_STABLE_ID, *index});
        }

        if (position == text.size()) {
            return path;
        }
        if (text[position] != '.') {
            return make_unexpected(PathError::BadCharacter);
        }
        ++position;
    }
}

}// namespace arf
