#pragma once

#include "engine/json/Document.hpp"
#include "engine/math/linear/Vec3.hpp"

#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::data {

// Reading the members of the game's JSON data contracts. Each function throws
// std::runtime_error naming what was wrong; a parser catches it once and turns
// it into its error text, so a contract's reader stays a straight list of the
// members it takes.

[[nodiscard]] GYO::Engine::Json::Document ParseDocument(std::string_view text);
[[nodiscard]] GYO::Engine::Json::ObjectView AsObject(const GYO::Engine::Json::Value& value, std::string_view what);
// The member key of object; missing is an error.
[[nodiscard]] GYO::Engine::Json::Value Member(const GYO::Engine::Json::ObjectView& object, std::string_view key);
[[nodiscard]] bool HasMember(const GYO::Engine::Json::ObjectView& object, std::string_view key);
[[nodiscard]] double Number(const GYO::Engine::Json::Value& value, std::string_view what);
[[nodiscard]] std::int64_t Integer(const GYO::Engine::Json::Value& value, std::string_view what);
[[nodiscard]] std::uint64_t Unsigned(const GYO::Engine::Json::Value& value, std::string_view what);
// ... of at most 32 bits.
[[nodiscard]] std::uint32_t Unsigned32(const GYO::Engine::Json::Value& value, std::string_view what);
[[nodiscard]] std::string String(const GYO::Engine::Json::Value& value, std::string_view what);
[[nodiscard]] bool Boolean(const GYO::Engine::Json::Value& value, std::string_view what);
// A number that is finite as a float.
[[nodiscard]] float Finite(const GYO::Engine::Json::Value& value, std::string_view what);
// Three finite numbers.
[[nodiscard]] GYO::Engine::Math::Vec3 Vector3(const GYO::Engine::Json::Value& value, std::string_view what);
// Red, green and blue, each from 0 to 1.
[[nodiscard]] GYO::Engine::Math::Vec3 Color(const GYO::Engine::Json::Value& value, std::string_view what);
// Every member of object is one of names (a member it does not know is an error, naming it).
void OnlyMembers(const GYO::Engine::Json::ObjectView& object, std::span<const std::string_view> names, std::string_view what);
void OnlyMembers(const GYO::Engine::Json::ObjectView& object, std::initializer_list<std::string_view> names, std::string_view what);
// A number that is finite and positive as a float.
[[nodiscard]] float Positive(const GYO::Engine::Json::Value& value, std::string_view what);
// A number that is finite as a float and 0 or more.
[[nodiscard]] float NonNegative(const GYO::Engine::Json::Value& value, std::string_view what);
// A finite positive number of seconds, as it is written (a float would add a step to some: sim::TicksFor rounds up).
[[nodiscard]] double PositiveSeconds(const GYO::Engine::Json::Value& value, std::string_view what);
// A whole number of milli-points from 0 to 2^32 - 1, written in points.
[[nodiscard]] std::uint32_t MilliPoints(const GYO::Engine::Json::Value& value, std::string_view what);
// A number from 0 to 1.
[[nodiscard]] float Share(const GYO::Engine::Json::Value& value, std::string_view what);
// The member key as Positive; absent: fallback.
[[nodiscard]] float PositiveOr(const GYO::Engine::Json::ObjectView& object, std::string_view key, float fallback);
// A file under the content root: a relative path of plain names separated by '/' (none empty, "." or "..", none with
// a backslash or ':').
[[nodiscard]] std::string ContentPath(const GYO::Engine::Json::Value& value, std::string_view what);
// A plain file name next to the file that names it (not empty, "." or "..", without '/', '\\' or ':').
[[nodiscard]] std::string PlainFileName(const GYO::Engine::Json::Value& value, std::string_view what);
// Whether a name can be the last part of a line's id (ui/lines.json slot.<name>, holder.<name>): not empty, of a to z,
// 0 to 9 and _.
[[nodiscard]] bool IsLineName(std::string_view name) noexcept;
// Whether a list of content files may name none.
enum class EmptyList : std::uint8_t { Refused, Taken };
// A list of content files (version 1: { member: [plain file name...] }, at least one unless empty takes none), its errors
// in the words given: e.g. ParseFileList(text, "team_rules", "team rule", "a team rule file"). Throws as the readers above.
[[nodiscard]] std::vector<std::string> ParseFileList(std::string_view text, std::string_view member, std::string_view noun,
                                                     std::string_view entry, EmptyList empty = EmptyList::Refused);

} // namespace object_fps_pvp::data
