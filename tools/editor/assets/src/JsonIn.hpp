#pragma once

#include "engine/json/Document.hpp"

#include <optional>
#include <string_view>

// Reading what may not be as it should be: none, or another value, for what is not there or is something else.
namespace editor::assets {

namespace Json = GYO::Engine::Json;

[[nodiscard]] inline std::optional<Json::ObjectView> ObjectIn(const std::optional<Json::Value>& value) {
    if (value) {
        if (const auto object = value->AsObject()) return *object;
    }
    return std::nullopt;
}

[[nodiscard]] inline std::optional<Json::Value> In(const std::optional<Json::ObjectView>& object, const std::string_view key) {
    return object ? object->Find(key) : std::nullopt;
}

[[nodiscard]] inline std::optional<Json::ArrayView> ListIn(const std::optional<Json::ObjectView>& object, const std::string_view key) {
    if (const auto value = In(object, key)) {
        if (const auto list = value->AsArray()) return *list;
    }
    return std::nullopt;
}

[[nodiscard]] inline double NumberOr(const Json::ObjectView& object, const std::string_view key, const double otherwise) {
    if (const auto value = object.Find(key)) {
        if (const auto number = value->AsDouble()) return *number;
    }
    return otherwise;
}

} // namespace editor::assets
