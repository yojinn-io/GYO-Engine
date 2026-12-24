#pragma once

// Reading the tests' own JSON files: a member missing or of another kind fails the test.

#include <doctest/doctest.h>

#include "engine/json/Document.hpp"

#include <algorithm>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::test {

inline std::optional<std::string> ReadText(const char* path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return std::nullopt;
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

inline GYO::Engine::Json::Value Field(const GYO::Engine::Json::ObjectView& object, const std::string_view key) {
    const auto found = object.Find(key);
    REQUIRE_MESSAGE(found.has_value(), "the file has no " << key);
    return *found;
}
inline GYO::Engine::Json::ObjectView AsObject(const GYO::Engine::Json::Value& value) {
    const auto object = value.AsObject();
    REQUIRE(object.has_value());
    return *object;
}
inline GYO::Engine::Json::ArrayView AsArray(const GYO::Engine::Json::Value& value) {
    const auto array = value.AsArray();
    REQUIRE(array.has_value());
    return *array;
}
// A member misspelt is no member left out.
inline void OnlyMembers(const GYO::Engine::Json::ObjectView& object, const std::initializer_list<std::string_view> names, const std::string_view what) {
    for (const auto member : object) {
        REQUIRE_MESSAGE(std::find(names.begin(), names.end(), member.key) != names.end(), what << " takes no '" << std::string(member.key) << "'");
    }
}
inline double AsNumber(const GYO::Engine::Json::Value& value) {
    const auto number = value.AsDouble();
    REQUIRE(number.has_value());
    return *number;
}
inline std::string AsText(const GYO::Engine::Json::Value& value) {
    const auto text = value.AsString();
    REQUIRE(text.has_value());
    return std::string(*text);
}
inline std::vector<double> AsNumbers(const GYO::Engine::Json::Value& value) {
    std::vector<double> out;
    for (const GYO::Engine::Json::Value element : AsArray(value)) out.push_back(AsNumber(element));
    return out;
}

} // namespace object_fps_pvp::test
