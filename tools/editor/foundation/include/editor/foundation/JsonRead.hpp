#pragma once

#include "editor/foundation/Error.hpp"
#include "editor/foundation/Words.hpp"

#include "engine/json/Document.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// For the editor's libraries: reading the members of a JSON object, and changing one of them. A Require* fails with
// InvalidFormat, naming the member under where.
namespace editor::detail {

namespace Json = GYO::Engine::Json;

[[nodiscard]] Error Invalid(std::string message, std::string where);
[[nodiscard]] std::string Join(std::string_view where, std::string_view member);
// One step of a path: a member of an object, or a place in a list.
using PathStep = std::variant<std::string_view, std::size_t>;
// None for one that is not written as a path is: "pools[0].entries[2].weight".
[[nodiscard]] std::optional<std::vector<PathStep>> StepsOf(std::string_view path);
// "entries[2]", as WithMember reads it.
[[nodiscard]] std::string JoinPlace(std::string_view list, std::size_t index);
// A text as a JSON value.
[[nodiscard]] std::string Quoted(std::string_view text);
// Empty for a member that is not there or is no text.
[[nodiscard]] std::string StringOr(const Json::ObjectView& object, std::string_view key);

// The document of a text whose root is an object with this schema and version 1; what names the text in a failure.
[[nodiscard]] Result<Json::Document> ReadFormat(std::string_view text, std::string_view schema, std::string_view what);

[[nodiscard]] Result<std::string> RequireString(const Json::ObjectView& object, std::string_view key, std::string_view where);
[[nodiscard]] Result<Json::ArrayView> RequireArray(const Json::ObjectView& object, std::string_view key, std::string_view where);
[[nodiscard]] Result<Json::ObjectView> RequireObject(const Json::ObjectView& object, std::string_view key, std::string_view where);
[[nodiscard]] Result<std::uint64_t> RequireUint(const Json::ObjectView& object, std::string_view key, std::string_view where);

// A member that need not be there: into stays as it was without it. One of another kind fails as a Require* does.
[[nodiscard]] Result<void> Optional(const Json::ObjectView& object, std::string_view key, std::string_view where, bool& into);
[[nodiscard]] Result<void> Optional(const Json::ObjectView& object, std::string_view key, std::string_view where,
                                    std::optional<bool>& into);
[[nodiscard]] Result<void> Optional(const Json::ObjectView& object, std::string_view key, std::string_view where,
                                    std::optional<double>& into);
[[nodiscard]] Result<void> Optional(const Json::ObjectView& object, std::string_view key, std::string_view where,
                                    std::optional<std::uint64_t>& into);
[[nodiscard]] Result<void> Optional(const Json::ObjectView& object, std::string_view key, std::string_view where,
                                    std::optional<std::string>& into);

// Exactly three numbers; none for anything else.
[[nodiscard]] std::optional<std::array<double, 3>> ThreeNumbers(const Json::Value& value);
// {"ja": …, "en": …}; a language that is missing or empty is empty in the answer.
[[nodiscard]] LocalText LocalTextOf(const Json::Value& value);

// The object's text with the member at a path ('.' walks into an object, made when it is not there; "[2]" to a place in a
// list, one after its last to add there) replaced, added at the end, or taken out when there is no value. Everything else
// is as it was, in its order, its numbers as written. InvalidFormat for a place the list does not have, and for a list
// gone into by a name.
[[nodiscard]] Result<std::string> WithMember(std::string_view object, std::string_view path, std::optional<std::string_view> value);

// The value as compact JSON text.
[[nodiscard]] std::string TextOf(const Json::Value& value);
// As a file: what fits is one line, so that a row of a table is one and a change of it shows as one.
[[nodiscard]] std::string Printed(const Json::Value& value);

} // namespace editor::detail
