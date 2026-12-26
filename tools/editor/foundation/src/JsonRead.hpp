#pragma once

#include "editor/foundation/Error.hpp"
#include "editor/foundation/Words.hpp"

#include "engine/json/Document.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// Reading the members of a JSON object. A Require* fails with InvalidFormat, naming the member under where.
namespace editor::detail {

namespace Json = GYO::Engine::Json;

[[nodiscard]] Error Invalid(std::string message, std::string where);
[[nodiscard]] std::string Join(std::string_view where, std::string_view member);

// The document of a text whose root is an object with this schema and version 1; what names the text in a failure.
[[nodiscard]] Result<Json::Document> ReadFormat(std::string_view text, std::string_view schema, std::string_view what);

[[nodiscard]] Result<std::string> RequireString(const Json::ObjectView& object, std::string_view key, std::string_view where);
[[nodiscard]] Result<Json::ArrayView> RequireArray(const Json::ObjectView& object, std::string_view key, std::string_view where);
[[nodiscard]] Result<Json::ObjectView> RequireObject(const Json::ObjectView& object, std::string_view key, std::string_view where);
[[nodiscard]] Result<std::uint64_t> RequireUint(const Json::ObjectView& object, std::string_view key, std::string_view where);

// None when the member is missing or of another kind.
[[nodiscard]] std::optional<std::string> StringOf(const Json::ObjectView& object, std::string_view key);
[[nodiscard]] std::optional<double> NumberOf(const Json::ObjectView& object, std::string_view key);
[[nodiscard]] bool TrueOf(const Json::ObjectView& object, std::string_view key);

// Exactly three numbers; none for anything else.
[[nodiscard]] std::optional<std::array<double, 3>> ThreeNumbers(const Json::Value& value);
// {"ja": …, "en": …}; a language that is missing or empty is empty in the answer.
[[nodiscard]] LocalText LocalTextOf(const Json::Value& value);

// The value as compact JSON text.
[[nodiscard]] std::string TextOf(const Json::Value& value);

} // namespace editor::detail
