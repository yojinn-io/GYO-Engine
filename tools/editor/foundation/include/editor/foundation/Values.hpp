#pragma once

#include "editor/foundation/Description.hpp"
#include "editor/foundation/Problems.hpp"

#include "engine/json/Document.hpp"

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The values of a thing's fields: what is wrong with them by the description, and those of a new one.
namespace editor {

// The ids each list has, in order, by its ListKey; a list that could not be read is not here, and nothing is said about
// its references.
using ListIds = std::map<std::string, std::vector<std::string>, std::less<>>;

// Where what a reference can name is in ListIds: the ids of the list, or the files its index has.
[[nodiscard]] std::string ListKey(std::string_view list, bool byFile);

// The record of the list with that id, or that file name: what a Field::when goes on into. None when there is no such
// one or it is not known; then nothing is said about whether the field belongs there. The view is of the caller's document,
// which is there until the call it was given to ends.
using RecordAt = std::function<std::optional<GYO::Engine::Json::ObjectView>(const std::string& list, bool byFile, std::string_view value)>;

// Every problem in data (severity, member, message; the caller adds where the object is). A member the description does
// not have is not a problem: the description may be older than the game. One of a list's has its place, from 0, in the
// problem's member: "pools[0].entries[2].weight".
[[nodiscard]] Problems CheckValues(const std::vector<Field>& fields, const GYO::Engine::Json::ObjectView& data,
                                   const ListIds& lists, const RecordAt& recordAt = {});

// One value alone, as CheckValues does it; the problems' members start with the field's name.
[[nodiscard]] Problems CheckValue(const Field& field, const GYO::Engine::Json::Value& value, const ListIds& lists,
                                  const RecordAt& recordAt = {});

// Every value the fields say there is in data, also those in a group, a list and a one_of (the cases it is, by what it
// has), each with its member as a problem names it. What is of another kind than its field says is not gone into.
// Whether it belongs there is not asked: what is written refers to what it names all the same.
using ValueVisitor = std::function<void(const Field& field, const GYO::Engine::Json::Value& value, const std::string& member)>;
void VisitValues(const std::vector<Field>& fields, const GYO::Engine::Json::ObjectView& data, const ValueVisitor& visit);

// The field at a place as a problem names it, "pools[0].entries[2].weight": in a one_of a shared one or one of the case it
// is in data, and then of any case. The place itself need not be there yet. A line's two parts are the line's.
[[nodiscard]] const Field* FindField(const std::vector<Field>& fields, const GYO::Engine::Json::Value& data, std::string_view path);
// The value there; none when there is none.
[[nodiscard]] std::optional<GYO::Engine::Json::Value> FindValue(const GYO::Engine::Json::Value& data, std::string_view path);

struct Placement final {
    Three at{};
    std::optional<double> yaw{}; // none: the description's own
    bool operator==(const Placement&) const = default;
};

// Why no new one can be made: the field that has nothing to start with, and what the author can do about it.
[[nodiscard]] std::optional<Problem> WhyNoNew(const Kind& kind, const ListIds& lists, const RecordAt& recordAt = {});
// The data of a new one there, as JSON text: each field's initial value, a reference's first id, a OneOf's first case, as
// many of a List as it must have; optional ones are left out, as is one whose when does not lead anywhere. CannotPlace when
// the place is not a number and, naming the field, when WhyNoNew has a reason.
[[nodiscard]] Result<std::string> NewValues(const Kind& kind, const Placement& where, const ListIds& lists,
                                            const RecordAt& recordAt = {});

// What a field that is empty, or holds what it cannot, can be filled with to go on from, as JSON text. None for one the
// editor only shows as written, for a line, whose id is not known here, and for a reference into an empty list.
[[nodiscard]] std::optional<std::string> StartValue(const Field& field, const ListIds& lists, const RecordAt& recordAt = {});

// What one more of a list is, from what any begins with. Where each has a name of its own, it gets one none has yet: it
// counts on from the last one's, or from its own.
[[nodiscard]] std::optional<std::string> StartRow(const Field& list, const std::optional<GYO::Engine::Json::Value>& rows, std::optional<std::string> start);

// The description's pattern of a file, an id or a line with a record's id in it.
[[nodiscard]] std::string WithId(std::string pattern, std::string_view id);

// Whether the field may be in this object, by its when: also when that is not known.
[[nodiscard]] bool MayBeIn(const Field& field, const GYO::Engine::Json::ObjectView& object, const RecordAt& recordAt = {});

// What is at the end of a way from an object; none where it does not lead there. Of a record's it is there as long as that is.
[[nodiscard]] std::optional<GYO::Engine::Json::Value> ValueAlong(const std::vector<Step>& way, const GYO::Engine::Json::ObjectView& from,
                                                                 const RecordAt& recordAt = {});

// What a field of an object has to be, as JSON, once another member of it was changed there: "null" where its when begins at
// that member and it does not belong any more, and its StartValue where it has to be there now. None: it stays as it is.
[[nodiscard]] std::optional<std::string> Following(const Field& field, const GYO::Engine::Json::ObjectView& object, std::string_view member,
                                                   const ListIds& lists, const RecordAt& recordAt = {});

// The object of a OneOf as that case of it, as JSON text: what only the others have is taken out, and the case's own start as
// StartValue has them. None when there is nothing for the case to start with.
[[nodiscard]] std::optional<std::string> AsCase(const Field& oneOf, const GYO::Engine::Json::Value& object, const Case& to, const ListIds& lists,
                                                const RecordAt& recordAt = {});

} // namespace editor
