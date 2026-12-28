#pragma once

// The fields of a scene object's data, written once (tools-level-objects declaration 3.2): a kind lists each member of
// its data with what it may be, and the list both reads an object (FieldTable::Read) and is what the game tells the level
// editor of the kind (FieldTable::Notes, written by world/GameDescription.cpp). A range is one value that both use, so
// what the editor lets an author set is what the game takes. As Godot registers a property with its editor hint
// (ADD_PROPERTY with PROPERTY_HINT_RANGE, scene/3d/light_3d.cpp:415).
//
//     struct DoorFields final { Math::Vec3 hinge{}; float width = 0.0F; std::optional<float> reach; };
//     FieldTable<DoorFields>()
//         .Position("hinge", &DoorFields::hinge, {"蝶番の位置", "Hinge position"})
//         .Number("width", &DoorFields::width, {"幅", "Width"}, {.range = {.above = 0}, .initial = 1.0, .unit = "m"})
//         .Number("reach", &DoorFields::reach, {"操作できる距離", "Use distance"}, {.range = {.above = 0}, .unit = "m"});
//
// A member that is a std::optional is optional in the file: nothing else says it, so it cannot be said wrongly. The
// struct is the data as the file has it; what a kind makes of it (milli-points, a component) is the kind's reader's.

#include "data/JsonFields.hpp"
#include "object_fps_pvp/world/SceneKinds.hpp"
#include "object_fps_pvp/world/Words.hpp"
#include "world/ContentLists.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Document.hpp"
#include "engine/math/linear/Vec3.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace object_fps_pvp::world {

namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;

// What a field is in the file, by the names of the editor's contract (tools/editor/docs/game-contract.zh-Hant.md 2.3).
enum class FieldType : std::uint8_t { Number, Integer, Angle, Boolean, Text, Id, Choice, Position, Size, Color, Reference, Group, Raw };

// The numbers a field takes: from min to max, both included, above a number, and not 0; each only when said. A bound is
// taken as the field's own type: a float is compared with the float nearest to it, so a bound written in seven digits is
// the float it stands for.
struct FieldRange final {
    std::optional<double> min{};
    std::optional<double> max{};
    std::optional<double> above{};
    bool nonzero = false;
};

// What a newly placed object has in the field (none: monostate).
using FieldInitial = std::variant<std::monostate, bool, std::int64_t, double, std::string, std::array<double, 2>, std::array<double, 3>>;

// One of a choice's values, as the file writes it.
struct FieldChoice final {
    std::string value;
    Words label;
};

// What the editor is told of one field.
struct FieldNote final {
    std::string name;
    FieldType type = FieldType::Raw;
    Words label;
    std::optional<Words> help{};
    std::string unit{};
    bool optional = false;
    FieldInitial initial{};
    FieldRange range{};
    std::optional<std::size_t> maxBytes{};
    std::vector<FieldChoice> choices{};
    // A reference's.
    std::optional<ContentList> list{};
    // A group's.
    std::vector<FieldNote> fields{};
};

// What a number may be told apart from its name and label. refusal: the error of a number outside the range; empty for
// a float that has no range or only has to be above 0 (data::Finite and data::Positive say it).
struct NumberSpec final {
    FieldRange range{};
    std::optional<double> initial{};
    std::string unit{};
    std::string refusal{};
    std::optional<Words> help{};
};

template <typename Enum>
struct ChoiceSpec final {
    std::string value;
    Enum means;
    Words label;
};

// A member of an object's data that the game does not take: what FieldTable::Read throws.
class FieldRefused final : public std::runtime_error {
public:
    FieldRefused(std::string member, const std::string& detail, std::optional<Words> message = {})
        : std::runtime_error(detail), member_(std::move(member)), message_(std::move(message)) {}
    [[nodiscard]] const std::string& Member() const noexcept { return member_; }
    [[nodiscard]] const std::optional<Words>& Message() const noexcept { return message_; }

private:
    std::string member_;
    std::optional<Words> message_;
};
// data::OnlyMembers, refusing the member by its name behind under.
void OnlyFields(const Json::ObjectView& data, const std::vector<std::string_view>& names, std::string_view what, const std::string& under);

// The readers of single fields (FieldTable.cpp): each throws std::runtime_error naming the field as `at`.
[[nodiscard]] float ReadFloatField(const FieldRange& range, const std::string& refusal, const Json::Value& value, const std::string& at);
[[nodiscard]] double ReadDoubleField(const FieldRange& range, const std::string& refusal, const Json::Value& value, const std::string& at);
[[nodiscard]] std::int64_t ReadIntegerField(const FieldRange& range, const std::string& refusal, const Json::Value& value, const std::string& at);
[[nodiscard]] std::uint32_t ReadUnsignedField(const FieldRange& range, const std::string& refusal, const Json::Value& value, const std::string& at);
[[nodiscard]] std::string ReadTextField(std::size_t maxBytes, const Json::Value& value, const std::string& at);
[[nodiscard]] std::string ReadIdField(std::size_t maxBytes, const Json::Value& value, const std::string& at);
[[nodiscard]] Math::Vec3 ReadSizeField(const Json::Value& value, const std::string& at);
// The place of the choice whose value the file writes.
[[nodiscard]] std::size_t ReadChoiceField(const std::vector<FieldChoice>& choices, const Json::Value& value, const std::string& at);

namespace detail {
template <typename Member>
struct FieldValueOf final {
    using Type = Member;
    static constexpr bool kOptional = false;
};
template <typename Value>
struct FieldValueOf<std::optional<Value>> final {
    using Type = Value;
    static constexpr bool kOptional = true;
};
} // namespace detail

// The value of a field, whether or not the file may leave it out.
template <typename Member>
using FieldValue = typename detail::FieldValueOf<Member>::Type;

template <typename Fields>
class FieldTable final {
public:
    // A float or a double, by its member.
    template <typename Member>
    FieldTable& Number(std::string name, Member Fields::*member, Words label, NumberSpec spec = {}) {
        return AddNumber(FieldType::Number, std::move(name), member, std::move(label), std::move(spec));
    }
    // Radians in the file (the editor shows degrees).
    template <typename Member>
    FieldTable& Angle(std::string name, Member Fields::*member, Words label, NumberSpec spec = {}) {
        return AddNumber(FieldType::Angle, std::move(name), member, std::move(label), std::move(spec));
    }
    // A whole number (std::int64_t, or std::uint32_t for one that is never negative); it always has a refusal, its range
    // being its own.
    template <typename Member>
    FieldTable& Integer(std::string name, Member Fields::*member, Words label, const std::int64_t initial, FieldRange range, std::string refusal) {
        using Value = FieldValue<Member>;
        static_assert(std::is_same_v<Value, std::int64_t> || std::is_same_v<Value, std::uint32_t>);
        return Add({.name = std::move(name), .type = FieldType::Integer, .label = std::move(label), .initial = initial, .range = range}, member,
                   [range, refusal = std::move(refusal)](const Json::Value& value, const std::string& at, const SceneTables&) {
                       if constexpr (std::is_same_v<Value, std::uint32_t>) {
                           return ReadUnsignedField(range, refusal, value, at);
                       } else {
                           return ReadIntegerField(range, refusal, value, at);
                       }
                   });
    }
    template <typename Member>
    FieldTable& Boolean(std::string name, Member Fields::*member, Words label, const bool initial) {
        static_assert(std::is_same_v<FieldValue<Member>, bool>);
        return Add({.name = std::move(name), .type = FieldType::Boolean, .label = std::move(label), .initial = initial}, member,
                   [](const Json::Value& value, const std::string& at, const SceneTables&) { return data::Boolean(value, at); });
    }
    template <typename Member>
    FieldTable& Text(std::string name, Member Fields::*member, Words label, const std::size_t maxBytes) {
        static_assert(std::is_same_v<FieldValue<Member>, std::string>);
        return Add({.name = std::move(name), .type = FieldType::Text, .label = std::move(label), .maxBytes = maxBytes}, member,
                   [maxBytes](const Json::Value& value, const std::string& at, const SceneTables&) { return ReadTextField(maxBytes, value, at); });
    }
    // What names the thing, in the files that name it: 1 to maxBytes of a to z, 0 to 9 and _.
    template <typename Member>
    FieldTable& Id(std::string name, Member Fields::*member, Words label, const std::size_t maxBytes) {
        static_assert(std::is_same_v<FieldValue<Member>, std::string>);
        return Add({.name = std::move(name), .type = FieldType::Id, .label = std::move(label), .maxBytes = maxBytes}, member,
                   [maxBytes](const Json::Value& value, const std::string& at, const SceneTables&) { return ReadIdField(maxBytes, value, at); });
    }
    // One of the values given, each a value of the member's own type; a new object has the first.
    template <typename Member>
    FieldTable& Choice(std::string name, Member Fields::*member, Words label, const std::vector<ChoiceSpec<FieldValue<Member>>>& specs) {
        GYO_ASSERT(!specs.empty() && "a choice has something to choose");
        std::vector<FieldChoice> choices;
        std::vector<FieldValue<Member>> meanings;
        for (const auto& spec : specs) {
            choices.push_back({spec.value, spec.label});
            meanings.push_back(spec.means);
        }
        return Add({.name = std::move(name), .type = FieldType::Choice, .label = std::move(label), .initial = specs.front().value, .choices = choices},
                   member, [choices, meanings](const Json::Value& value, const std::string& at, const SceneTables&) {
                       return meanings[ReadChoiceField(choices, value, at)];
                   });
    }
    // Where the object is: a new one's is where the author puts it.
    template <typename Member>
    FieldTable& Position(std::string name, Member Fields::*member, Words label) {
        static_assert(std::is_same_v<FieldValue<Member>, Math::Vec3>);
        return Add({.name = std::move(name), .type = FieldType::Position, .label = std::move(label), .unit = "m"}, member,
                   [](const Json::Value& value, const std::string& at, const SceneTables&) { return data::Vector3(value, at); });
    }
    // Width, height and depth, each above 0.
    template <typename Member>
    FieldTable& Size(std::string name, Member Fields::*member, Words label, const std::array<double, 3> initial) {
        static_assert(std::is_same_v<FieldValue<Member>, Math::Vec3>);
        return Add({.name = std::move(name), .type = FieldType::Size, .label = std::move(label), .unit = "m", .initial = initial}, member,
                   [](const Json::Value& value, const std::string& at, const SceneTables&) { return ReadSizeField(value, at); });
    }
    template <typename Member>
    FieldTable& Color(std::string name, Member Fields::*member, Words label, const std::array<double, 3> initial) {
        static_assert(std::is_same_v<FieldValue<Member>, Math::Vec3>);
        return Add({.name = std::move(name), .type = FieldType::Color, .label = std::move(label), .initial = initial}, member,
                   [](const Json::Value& value, const std::string& at, const SceneTables&) { return data::Color(value, at); });
    }
    // The id of something of a list of the content: reader (the id, the field's name, tables) makes the member's value of
    // it, and throws for one the game does not take.
    template <typename Member, typename Reader>
    FieldTable& Reference(std::string name, Member Fields::*member, Words label, ContentList list, Reader reader, std::optional<Words> help = {}) {
        return Add({.name = std::move(name), .type = FieldType::Reference, .label = std::move(label), .help = std::move(help), .list = std::move(list)},
                   member, [reader = std::move(reader)](const Json::Value& value, const std::string& at, const SceneTables& tables) {
                       return reader(data::String(value, at), at, tables);
                   });
    }
    // The fields several kinds have, each a member of the object itself, in the file and in the order they are read; the
    // struct has them together.
    template <typename Shared>
    FieldTable& Part(Shared Fields::*member, const FieldTable<Shared>& shared) {
        GYO_ASSERT(shared.rules_.empty() && "a rule is of the kind's own table");
        for (const auto& entry : shared.entries_) {
            AddEntry(entry.note, [member, read = entry.read](const Json::Value& value, const std::string& at, const SceneTables& tables, Fields& into) {
                read(value, at, tables, into.*member);
            });
        }
        return *this;
    }
    // An object of its own fields; their errors name them behind the group's name ("respawn.seconds").
    template <typename Member>
    FieldTable& Group(std::string name, Member Fields::*member, Words label, FieldTable<FieldValue<Member>> fields) {
        std::vector<FieldNote> notes = fields.Notes();
        return Add({.name = std::move(name), .type = FieldType::Group, .label = std::move(label), .fields = std::move(notes)}, member,
                   [fields = std::move(fields)](const Json::Value& value, const std::string& at, const SceneTables& tables) {
                       return fields.Read(data::AsObject(value, at), tables, at, at + ".");
                   });
    }
    // What the editor shows as it is written: read by the kind's own function (value, the field's name, tables). Without an
    // initial value the editor cannot make a new object, only a copy of one.
    template <typename Member, typename Reader>
    FieldTable& Raw(std::string name, Member Fields::*member, Words label, Reader reader, FieldInitial initial = {}) {
        return Add({.name = std::move(name), .type = FieldType::Raw, .label = std::move(label), .initial = std::move(initial)}, member,
                   std::move(reader));
    }

    // What the fields must be together: says (the fields, tables) gives what is wrong, for a log; nullopt: nothing. member
    // is the field to change, message what the author is told.
    FieldTable& Rule(std::string member, Words message, std::function<std::optional<std::string>(const Fields&, const SceneTables&)> says) {
        GYO_ASSERT(std::any_of(entries_.begin(), entries_.end(), [&](const Entry& entry) { return entry.note.name == member; }) &&
                   "a rule is of a field of the table");
        rules_.push_back({std::move(member), std::move(message), std::move(says)});
        return *this;
    }

    // Reads an object's data: what names it in the error of a member it does not take ("a door"). The first thing wrong
    // is thrown as FieldRefused: a member the table does not have, then the fields in the table's order, then the rules.
    // under: what goes before the fields' names in their errors (a group's).
    [[nodiscard]] Fields Read(const Json::ObjectView& data, const SceneTables& tables, const std::string_view what,
                              const std::string& under = {}) const {
        std::vector<std::string_view> names;
        for (const Entry& entry : entries_) names.push_back(entry.note.name);
        OnlyFields(data, names, what, under);
        Fields read{};
        for (const Entry& entry : entries_) {
            if (entry.note.optional && !data::HasMember(data, entry.note.name)) continue;
            const std::string at = under + entry.note.name;
            try {
                entry.read(data::Member(data, entry.note.name), at, tables, read);
            } catch (const FieldRefused&) {
                throw;
            } catch (const std::runtime_error& failure) {
                throw FieldRefused(at, failure.what());
            }
        }
        for (const FieldsRule& rule : rules_) {
            if (const auto wrong = rule.says(read, tables)) throw FieldRefused(under + rule.member, *wrong, rule.message);
        }
        return read;
    }

    // What the editor is told of the fields, in the table's order.
    [[nodiscard]] std::vector<FieldNote> Notes() const {
        std::vector<FieldNote> notes;
        for (const Entry& entry : entries_) notes.push_back(entry.note);
        return notes;
    }

private:
    template <typename Other>
    friend class FieldTable;

    using ReadInto = std::function<void(const Json::Value&, const std::string& at, const SceneTables&, Fields&)>;
    struct Entry final {
        FieldNote note;
        ReadInto read;
    };
    struct FieldsRule final {
        std::string member;
        Words message;
        std::function<std::optional<std::string>(const Fields&, const SceneTables&)> says;
    };

    template <typename Member>
    FieldTable& AddNumber(const FieldType type, std::string name, Member Fields::*member, Words label, NumberSpec spec) {
        using Value = FieldValue<Member>;
        static_assert(std::is_same_v<Value, float> || std::is_same_v<Value, double>);
        GYO_ASSERT(spec.refusal.empty() == (std::is_same_v<Value, float> && !spec.range.min && !spec.range.max && !spec.range.nonzero &&
                                            spec.range.above.value_or(0.0) == 0.0) &&
                   "a range has its refusal, but for a float that is only above 0");
        FieldNote note{.name = std::move(name), .type = type, .label = std::move(label), .help = std::move(spec.help), .unit = std::move(spec.unit),
                       .range = spec.range};
        if (spec.initial) note.initial = *spec.initial;
        return Add(std::move(note), member,
                   [range = spec.range, refusal = std::move(spec.refusal)](const Json::Value& value, const std::string& at, const SceneTables&) {
                       if constexpr (std::is_same_v<Value, float>) {
                           return ReadFloatField(range, refusal, value, at);
                       } else {
                           return ReadDoubleField(range, refusal, value, at);
                       }
                   });
    }

    template <typename Member, typename Reader>
    FieldTable& Add(FieldNote note, Member Fields::*member, Reader reader) {
        note.optional = detail::FieldValueOf<Member>::kOptional;
        AddEntry(std::move(note), [member, reader = std::move(reader)](const Json::Value& value, const std::string& at, const SceneTables& tables,
                                                                       Fields& into) { into.*member = reader(value, at, tables); });
        return *this;
    }

    void AddEntry(FieldNote note, ReadInto read) {
        GYO_ASSERT(std::none_of(entries_.begin(), entries_.end(), [&](const Entry& entry) { return entry.note.name == note.name; }) &&
                   "a table names a field once");
        entries_.push_back({std::move(note), std::move(read)});
    }

    std::vector<Entry> entries_;
    std::vector<FieldsRule> rules_;
};

// A kind's reader (SceneReader) by its table: make has the fields read, and makes of them what the scene has of the
// object. nullopt with problem: the first thing wrong.
template <typename Fields, typename Make>
[[nodiscard]] std::optional<SceneData> ReadObject(const FieldTable<Fields>& table, const Json::ObjectView& data, const SceneTables& tables,
                                                  const std::string_view what, SceneProblem& problem, Make&& make) {
    try {
        return make(table.Read(data, tables, what));
    } catch (const FieldRefused& refused) {
        problem = {.object = {}, .member = refused.Member(), .message = refused.Message(), .detail = refused.what()};
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::world
