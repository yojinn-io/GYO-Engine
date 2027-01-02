#pragma once

// The fields of the content's data, written once (tools-level-objects declaration 3.2, tools-data declaration 4.2): a kind
// of scene object, or of file, lists each member of its data with what it may be, and the list both reads it
// (FieldTable::Read) and is what the game tells the level editor of it (FieldTable::Notes, written by
// world/GameDescription.cpp). A range is one value that both use, so what the editor lets an author set is what the game
// takes. As Godot registers a property with its editor hint (ADD_PROPERTY with PROPERTY_HINT_RANGE,
// scene/3d/light_3d.cpp:415).
//
//     struct DoorFields final { Math::Vec3 hinge{}; float width = 0.0F; std::optional<float> reach; };
//     FieldTable<DoorFields, SceneTables>()
//         .Position("hinge", &DoorFields::hinge, {"蝶番の位置", "Hinge position"})
//         .Number("width", &DoorFields::width, {"幅", "Width"}, {.range = {.above = 0}, .initial = 1.0, .unit = "m"})
//         .Number("reach", &DoorFields::reach, {"操作できる距離", "Use distance"}, {.range = {.above = 0}, .unit = "m"});
//
// A member that is a std::optional is optional in the file: nothing else says it, so it cannot be said wrongly. The
// struct is the data as the file has it; what is made of it (a component, an index) is its reader's.
//
// Tables: what the fields may name something of, handed to Read (NoTables: nothing).

#include "data/ContentList.hpp"
#include "data/JsonFields.hpp"
#include "object_fps_pvp/data/Refusal.hpp"
#include "object_fps_pvp/data/Words.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Document.hpp"
#include "engine/math/linear/Vec3.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace object_fps_pvp::data {

namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;

// What a field is in the file, by the names of the editor's contract (tools/editor/docs/game-contract.zh-Hant.md 2.3,
// data-contract.zh-Hant.md 2).
enum class FieldType : std::uint8_t { Number, Integer, Angle, Boolean, Text, Choice, Position, Size, Color, Reference, Group, Raw, List, Line, Id, Span, OneOf, Mark };

// The greatest whole number of 32 bits, as a bound of a range.
inline constexpr double kMostUnsigned32 = 4'294'967'295.0;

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
using FieldInitial =
    std::variant<std::monostate, bool, std::int64_t, double, std::string, std::array<double, 2>, std::array<double, 3>, std::array<std::int64_t, 2>>;

// One of a choice's values, as the file writes it.
struct FieldChoice final {
    std::string value;
    Words label;
};

// What the editor is told of one field, or of each of a list's (which has no name).
struct FieldNote final {
    std::string name{};
    FieldType type = FieldType::Raw;
    Words label;
    std::optional<Words> help{};
    std::string unit{};
    bool optional = false;
    // A boolean's that may be left out: what it is then.
    std::optional<bool> unwritten{};
    FieldInitial initial{};
    // A number's, each of a span's, or how many a list has.
    FieldRange range{};
    // A number's most decimals.
    std::optional<int> decimals{};
    // How far the editor's buttons change a number or an angle; the game takes any (game-contract 2.3).
    std::optional<double> step{};
    // A text's, an id's, or a line's text's; a line's line id's.
    std::optional<std::size_t> minBytes{};
    std::optional<std::size_t> maxBytes{};
    std::optional<std::size_t> lineMaxBytes{};
    std::vector<FieldChoice> choices{};
    // A reference's; byFile: the file writes the file the list names, not the thing's id.
    std::optional<ContentList> list{};
    bool byFile = false;
    // A sound's: the fields beside it that say how loud it is (a number) and in which of the sound groups (a choice), for
    // the editor to play it as the game does (data-contract 2.3).
    struct Listen final {
        std::string volume;
        std::string group;
    };
    std::optional<Listen> listen{};
    // A group's.
    std::vector<FieldNote> fields{};
    // One of several's, whose fields are those every case has: what tells the case (a field only it has) and its fields.
    struct Case final {
        std::string by;
        Words label;
        std::vector<FieldNote> fields;
    };
    std::vector<Case> cases{};
    // A list's: what each is (one note), the field of each that no two have the same, and the one that is its weight.
    std::vector<FieldNote> of{};
    std::string unique{};
    std::string chances{};
    // How a new thing's line id is written ("item.{id}.name").
    std::string line{};
    // The way to what must be there for the field to be (data-contract 2.2); empty: it always may.
    std::string when{};
};

// A kind of the content's files that the editor shows and changes (data-contract.zh-Hant.md 1), from the tables that read
// them.
struct RecordNote final {
    // Its name, its label, and the file that lists its files; or the one file that it is.
    ContentList files;
    // Where a new one's file goes ("items/{id}/item.json"), and the catalog entry it gets; none: the editor adds none.
    struct New final {
        std::string file;
        std::string type;
        std::string id;
    };
    std::optional<New> added{};
    // Whether the editor has a page of them; without one it only reads them, for what is named of them.
    bool page = true;
    // The field that is its id; empty: its file is what names it.
    std::string id{};
    // The field that is what an author reads it as; or that of the record whose field names it.
    std::string title{};
    struct TitleOf final {
        std::string record;
        std::string field;
    };
    std::optional<TitleOf> titleOf{};
    // One that names another of its kind is listed behind it.
    bool referencedFirst = false;
    std::vector<FieldNote> fields{};
};

// What a number may be told apart from its name and label. refusal: what is said behind the field's name of a number
// outside the range ("is negative"); empty for a float that has no range or only has to be above 0 (Finite and Positive say it).
struct NumberSpec final {
    FieldRange range{};
    std::optional<double> initial{};
    std::optional<double> step{};
    std::string unit{};
    std::string refusal{};
    std::optional<Words> help{};
    // A number that is counted in its last decimal's: its member is that whole number (3: thousandths).
    std::optional<int> decimals{};
};

struct TextSpec final {
    bool notEmpty = false;
    std::optional<std::size_t> maxBytes{};
    std::string initial{};
};

// refusal: what is said behind the field's name of a list with fewer or more than it may have. unique: the text or id
// field of each (a group) that no two have the same. chances: the integer field of each that is its weight, its chance
// being that over the list's sum.
struct ListSpec final {
    std::optional<std::size_t> min{};
    std::optional<std::size_t> max{};
    std::string refusal = "is empty";
    std::string unique{};
    std::string chances{};
};

// Of both numbers of a span, as an Integer's.
struct SpanSpec final {
    FieldRange range{};
    std::array<std::int64_t, 2> initial{};
    std::string refusal;
};

struct LineSpec final {
    std::string line;
    std::optional<std::size_t> maxBytes{};
    std::optional<std::size_t> lineMaxBytes{};
};

// Data that names nothing of the content.
struct NoTables final {};

// For FieldTable::Others: every other member is read past.
inline bool AnyOther(std::string_view, const Json::Value&) { return true; }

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
// Thrown of a name that may be right: what it names is in a file that does not read (from the content's root). No
// runtime_error, so none of the readers it passes takes it for what is wrong with a field.
class NotRead final : public std::exception {
public:
    explicit NotRead(std::string because) : because_(std::move(because)), what_("what it names is in " + because_ + ", which does not read") {}
    [[nodiscard]] const std::string& Because() const noexcept { return because_; }
    [[nodiscard]] const char* what() const noexcept override { return what_.c_str(); }

private:
    std::string because_;
    std::string what_;
};
// What read gives; nullopt with refusal: what it threw.
template <typename Read>
[[nodiscard]] auto ReadOrRefuse(Refusal& refusal, Read&& read) -> std::optional<std::invoke_result_t<Read>> {
    refusal = {};
    try {
        return read();
    } catch (const NotRead& stopped) {
        refusal = {.detail = stopped.what(), .because = stopped.Because()};
    } catch (const FieldRefused& refused) {
        refusal = {.member = refused.Member(), .message = refused.Message(), .detail = refused.what()};
    } catch (const std::exception& failure) {
        refusal = {.detail = failure.what()};
    }
    return std::nullopt;
}
// OnlyMembers, refusing the member by its name behind under.
void OnlyFields(const Json::ObjectView& data, const std::vector<std::string_view>& names, std::string_view what, const std::string& under);
// read, what it throws refusing at; what refuses a member further in already does.
template <typename Reader>
void RefusingAt(const std::string& at, Reader&& read) {
    try {
        read();
    } catch (const FieldRefused&) {
        throw;
    } catch (const std::runtime_error& failure) {
        throw FieldRefused(at, failure.what());
    }
}

// The readers of single fields (FieldTable.cpp): each throws std::runtime_error naming the field as `at`.
[[nodiscard]] float ReadFloatField(const FieldRange& range, const std::string& refusal, const Json::Value& value, const std::string& at);
[[nodiscard]] double ReadDoubleField(const FieldRange& range, const std::string& refusal, const Json::Value& value, const std::string& at);
[[nodiscard]] std::int64_t ReadIntegerField(const FieldRange& range, const std::string& refusal, const Json::Value& value, const std::string& at);
[[nodiscard]] std::uint32_t ReadUnsignedField(const FieldRange& range, const std::string& refusal, const Json::Value& value, const std::string& at);
// A number of at most so many decimals, by its value and not by how it is written, as how many of the last decimal it is.
[[nodiscard]] std::uint32_t ReadDecimalField(const FieldRange& range, int decimals, const std::string& refusal, const Json::Value& value,
                                             const std::string& at);
[[nodiscard]] std::string ReadTextField(const TextSpec& spec, const Json::Value& value, const std::string& at);
// [least, most]: two whole numbers of 32 bits, the first not more than the second, both in the range.
[[nodiscard]] std::array<std::uint32_t, 2> ReadSpanField(const FieldRange& range, const std::string& refusal, const Json::Value& value,
                                                         const std::string& at);
// Of a to z, 0 to 9 and _ only: what may be in a file's name and in a line id.
[[nodiscard]] std::string ReadIdField(std::size_t maxBytes, const Json::Value& value, const std::string& at);
[[nodiscard]] Math::Vec3 ReadSizeField(const Json::Value& value, const std::string& at);
// The place of the choice whose value the file writes.
[[nodiscard]] std::size_t ReadChoiceField(const std::vector<FieldChoice>& choices, const Json::Value& value, const std::string& at);
// Has each of the list read, in order, by its place ("slots[2]").
void ReadListField(const ListSpec& spec, const Json::Value& value, const std::string& at,
                   const std::function<void(const Json::Value& each, const std::string& eachAt)>& read);

[[nodiscard]] inline bool IsFalse(const Json::Value& value) {
    const auto says = value.AsBool();
    return says && !says.value();
}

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

template <typename Fields, typename Tables>
class FieldTable;

// What each of a list is: a field without a name.
template <typename Value, typename Tables>
struct FieldElement final {
    FieldNote note;
    std::function<Value(const Json::Value&, const std::string& at, const Tables&)> read;
};
template <typename Tables>
[[nodiscard]] FieldElement<std::string, Tables> TextElement(Words label, TextSpec spec) {
    FieldNote note{.type = FieldType::Text, .label = std::move(label), .maxBytes = spec.maxBytes};
    if (spec.notEmpty) note.minBytes = 1;
    if (!spec.initial.empty()) note.initial = spec.initial;
    return {std::move(note), [spec = std::move(spec)](const Json::Value& value, const std::string& at, const Tables&) {
                return ReadTextField(spec, value, at);
            }};
}
// The id of something of a list of the content, as FieldTable::Reference reads one.
template <typename Tables, typename Reader>
[[nodiscard]] auto ReferenceElement(Words label, ContentList list, Reader reader, std::string initial = {}) {
    using Value = std::invoke_result_t<const Reader&, std::string, const std::string&, const Tables&>;
    FieldNote note{.type = FieldType::Reference, .label = std::move(label), .list = std::move(list)};
    if (!initial.empty()) note.initial = std::move(initial);
    return FieldElement<Value, Tables>{std::move(note),
                                       [reader = std::move(reader)](const Json::Value& value, const std::string& at, const Tables& tables) -> Value {
                                           return reader(String(value, at), at, tables);
                                       }};
}
// An object of its own fields, or one of several things (a table with a Case); their errors name them behind the object's
// name ("respawn.seconds").
template <typename Fields, typename Tables>
[[nodiscard]] FieldElement<Fields, Tables> GroupElement(Words label, FieldTable<Fields, Tables> fields) {
    std::vector<FieldNote> notes = fields.Notes();
    std::vector<FieldNote::Case> cases = fields.Cases();
    return {{.type = cases.empty() ? FieldType::Group : FieldType::OneOf, .label = std::move(label), .fields = std::move(notes), .cases = std::move(cases)},
            [fields = std::move(fields)](const Json::Value& value, const std::string& at, const Tables& tables) {
                return fields.Read(AsObject(value, at), tables, at, at + ".");
            }};
}

template <typename Fields, typename Tables>
class FieldTable final {
public:
    // The file's own "version", read before anything else of it and no field of the editor's.
    FieldTable& Version(const std::int64_t version) {
        version_ = version;
        return *this;
    }
    // A float or a double, by its member; with decimals, a std::uint32_t.
    template <typename Member>
    FieldTable& Number(std::string name, Member Fields::*member, Words label, NumberSpec spec = {}) {
        return AddNumber(FieldType::Number, std::move(name), member, std::move(label), std::move(spec));
    }
    // Radians in the file (the editor shows degrees).
    template <typename Member>
    FieldTable& Angle(std::string name, Member Fields::*member, Words label, NumberSpec spec = {}) {
        return AddNumber(FieldType::Angle, std::move(name), member, std::move(label), std::move(spec));
    }
    // A whole number (std::int64_t, or std::uint32_t for one that is never negative). refusal: what is said behind its name
    // outside its range; empty: the range.
    template <typename Member>
    FieldTable& Integer(std::string name, Member Fields::*member, Words label, const std::int64_t initial, FieldRange range, std::string refusal = {}) {
        using Value = FieldValue<Member>;
        GYO_ASSERT((!refusal.empty() || (range.min && range.max && !range.above && !range.nonzero)) && "what the range does not say needs its refusal");
        static_assert(std::is_same_v<Value, std::int64_t> || std::is_same_v<Value, std::uint32_t>);
        return Add({.name = std::move(name), .type = FieldType::Integer, .label = std::move(label), .initial = initial, .range = range}, member,
                   [range, refusal = std::move(refusal)](const Json::Value& value, const std::string& at, const Tables&) {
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
                   [](const Json::Value& value, const std::string& at, const Tables&) { return data::Boolean(value, at); });
    }
    template <typename Member>
    FieldTable& Text(std::string name, Member Fields::*member, Words label, TextSpec spec) {
        return AddElement(std::move(name), member, TextElement<Tables>(std::move(label), std::move(spec)));
    }
    // What names the thing, in the files that name it: 1 to maxBytes of a to z, 0 to 9 and _.
    template <typename Member>
    FieldTable& Id(std::string name, Member Fields::*member, Words label, const std::size_t maxBytes, std::string initial = {}) {
        static_assert(std::is_same_v<FieldValue<Member>, std::string>);
        FieldNote note{.name = std::move(name), .type = FieldType::Id, .label = std::move(label), .maxBytes = maxBytes};
        if (!initial.empty()) note.initial = std::move(initial);
        return Add(std::move(note), member,
                   [maxBytes](const Json::Value& value, const std::string& at, const Tables&) { return ReadIdField(maxBytes, value, at); });
    }
    // A text the player reads, { line, text }: the member's value has both by those names, neither empty.
    template <typename Member>
    FieldTable& Line(std::string name, Member Fields::*member, Words label, LineSpec spec) {
        using Value = FieldValue<Member>;
        auto line = GroupElement(std::move(label), FieldTable<Value, Tables>()
                                                       .Text("line", &Value::line, {}, {.notEmpty = true, .maxBytes = spec.lineMaxBytes})
                                                       .Text("text", &Value::text, {}, {.notEmpty = true, .maxBytes = spec.maxBytes}));
        line.note = {.type = FieldType::Line, .label = line.note.label, .maxBytes = spec.maxBytes, .lineMaxBytes = spec.lineMaxBytes,
                     .line = std::move(spec.line)};
        return AddElement(std::move(name), member, std::move(line));
    }
    // [least, most], as the file writes it; the member's value has both by those names.
    template <typename Member>
    FieldTable& Span(std::string name, Member Fields::*member, Words label, SpanSpec spec) {
        return Add({.name = std::move(name), .type = FieldType::Span, .label = std::move(label), .initial = spec.initial, .range = spec.range}, member,
                   [range = spec.range, refusal = std::move(spec.refusal)](const Json::Value& value, const std::string& at, const Tables&) {
                       const auto [least, most] = ReadSpanField(range, refusal, value, at);
                       return FieldValue<Member>{least, most};
                   });
    }
    // On or off, and unwritten when the file does not say: into is given what it says. With a When it may be off all the
    // same: what is not there is off.
    FieldTable& Switch(std::string name, std::function<void(Fields&, bool)> into, Words label, const bool unwritten) {
        AddEntry({.name = std::move(name), .type = FieldType::Boolean, .label = std::move(label), .optional = true, .unwritten = unwritten, .initial = unwritten},
                 [into = std::move(into)](const Json::Value& value, const std::string& at, const Tables&, Fields& read) { into(read, data::Boolean(value, at)); });
        return *this;
    }
    // Only true: a member that says by being there, so it has nothing to be read into; or, with into, one that may be left
    // out, and into is given the fields when it is not.
    FieldTable& Mark(std::string name, Words label, std::function<void(Fields&)> into = {}) {
        const bool optional = static_cast<bool>(into);
        AddEntry({.name = std::move(name), .type = FieldType::Mark, .label = std::move(label), .optional = optional},
                 [into = std::move(into)](const Json::Value& value, const std::string& at, const Tables&, Fields& read) {
                     if (!data::Boolean(value, at)) throw std::runtime_error(at + " is not true");
                     if (into) into(read);
                 });
        return *this;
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
                   member, [choices, meanings](const Json::Value& value, const std::string& at, const Tables&) {
                       return meanings[ReadChoiceField(choices, value, at)];
                   });
    }
    // Where the object is: a new one's is where the author puts it.
    template <typename Member>
    FieldTable& Position(std::string name, Member Fields::*member, Words label) {
        static_assert(std::is_same_v<FieldValue<Member>, Math::Vec3>);
        return Add({.name = std::move(name), .type = FieldType::Position, .label = std::move(label), .unit = "m"}, member,
                   [](const Json::Value& value, const std::string& at, const Tables&) { return Vector3(value, at); });
    }
    // Width, height and depth, each above 0.
    template <typename Member>
    FieldTable& Size(std::string name, Member Fields::*member, Words label, const std::array<double, 3> initial) {
        static_assert(std::is_same_v<FieldValue<Member>, Math::Vec3>);
        return Add({.name = std::move(name), .type = FieldType::Size, .label = std::move(label), .unit = "m", .initial = initial}, member,
                   [](const Json::Value& value, const std::string& at, const Tables&) { return ReadSizeField(value, at); });
    }
    template <typename Member>
    FieldTable& Color(std::string name, Member Fields::*member, Words label, const std::array<double, 3> initial) {
        static_assert(std::is_same_v<FieldValue<Member>, Math::Vec3>);
        return Add({.name = std::move(name), .type = FieldType::Color, .label = std::move(label), .initial = initial}, member,
                   [](const Json::Value& value, const std::string& at, const Tables&) { return data::Color(value, at); });
    }
    // The id of something of a list of the content: reader (the id, the field's name, tables) makes the member's value of
    // it, and throws for one the game does not take. initial: what a new object names; empty: the first of the list.
    template <typename Member, typename Reader>
    FieldTable& Reference(std::string name, Member Fields::*member, Words label, ContentList list, Reader reader, std::string initial = {}) {
        auto one = ReferenceElement<Tables>(std::move(label), std::move(list), std::move(reader), std::move(initial));
        one.note.name = std::move(name);
        return Add(std::move(one.note), member, std::move(one.read));
    }
    // Something of a list of the content, by the file the list names it with. That the list has it is said where the list is
    // read.
    template <typename Member>
    FieldTable& FileReference(std::string name, Member Fields::*member, Words label, ContentList list) {
        return Add({.name = std::move(name), .type = FieldType::Reference, .label = std::move(label), .list = std::move(list), .byFile = true}, member,
                   [](const Json::Value& value, const std::string& at, const Tables&) { return ContentPath(value, at); });
    }
    // Each of them as of says, in order.
    template <typename Member, typename Element>
    FieldTable& List(std::string name, Member Fields::*member, Words label, FieldElement<Element, Tables> of, ListSpec spec) {
        static_assert(std::is_same_v<FieldValue<Member>, std::vector<Element>>);
        GYO_ASSERT((spec.unique.empty() || std::any_of(of.note.fields.begin(), of.note.fields.end(),
                                                       [&](const FieldNote& field) {
                                                           return field.name == spec.unique && (field.type == FieldType::Text || field.type == FieldType::Id);
                                                       })) &&
                   "no two have the same text or id field of each");
        FieldNote note{.name = std::move(name), .type = FieldType::List, .label = std::move(label), .of = {std::move(of.note)}, .unique = spec.unique,
                       .chances = spec.chances};
        if (spec.min) note.range.min = static_cast<double>(*spec.min);
        if (spec.max) note.range.max = static_cast<double>(*spec.max);
        return Add(std::move(note), member,
                   [read = std::move(of.read), spec = std::move(spec)](const Json::Value& value, const std::string& at, const Tables& tables) {
                       std::vector<Element> all;
                       ReadListField(spec, value, at, [&](const Json::Value& each, const std::string& eachAt) { all.push_back(read(each, eachAt, tables)); });
                       return all;
                   });
    }
    // The fields several kinds have, each a member of the object itself, in the file and in the order they are read; the
    // struct has them together.
    template <typename Shared>
    FieldTable& Part(Shared Fields::*member, const FieldTable<Shared, Tables>& shared) {
        GYO_ASSERT(shared.rules_.empty() && shared.cases_.empty() && !shared.version_ && !shared.others_ &&
                   "a rule, a case, a version and the other members are of the kind's own table");
        for (const auto& entry : shared.entries_) {
            GYO_ASSERT(!entry.has && "a field that is there only with another is of the kind's own table");
            AddEntry(entry.note, [member, read = entry.read](const Json::Value& value, const std::string& at, const Tables& tables, Fields& into) {
                read(value, at, tables, into.*member);
            });
        }
        return *this;
    }
    // An object of its own fields.
    template <typename Member>
    FieldTable& Group(std::string name, Member Fields::*member, Words label, FieldTable<FieldValue<Member>, Tables> fields) {
        return AddElement(std::move(name), member, GroupElement(std::move(label), std::move(fields)));
    }
    // What the editor shows as it is written: read by the kind's own function (value, the field's name, tables). Without an
    // initial value the editor cannot make a new object, only a copy of one.
    template <typename Member, typename Reader>
    FieldTable& Raw(std::string name, Member Fields::*member, Words label, Reader reader, FieldInitial initial = {}) {
        return Add({.name = std::move(name), .type = FieldType::Raw, .label = std::move(label), .initial = std::move(initial)}, member,
                   std::move(reader));
    }

    // The last field added is only there with something else: when, the way the editor walks to it (data-contract 2.2); has,
    // whether the fields before it have it; without, what is said of the field written all the same. Without it, a file may
    // not write the field; with it, the field is as any. message: without for the author, when there are words for it.
    FieldTable& When(std::string when, std::function<bool(const Fields&, const Tables&)> has, std::string without, std::optional<Words> message = {}) {
        GYO_ASSERT(!entries_.empty() && "there is a field to say it of");
        entries_.back().note.when = std::move(when);
        entries_.back().has = std::move(has);
        entries_.back().without = std::move(without);
        entries_.back().message = std::move(message);
        return *this;
    }

    // What the author is told of the last field added besides its label.
    FieldTable& Help(Words help) {
        GYO_ASSERT(!entries_.empty() && "there is a field to say it of");
        entries_.back().note.help = std::move(help);
        return *this;
    }

    // The last field added names a sound that the editor can play: FieldNote::Listen.
    FieldTable& Listen(std::string volume, std::string group) {
        GYO_ASSERT(!entries_.empty() && entries_.back().note.type == FieldType::Reference && "what is played is named");
        entries_.back().note.listen = {std::move(volume), std::move(group)};
        return *this;
    }

    // One of the things the object may be, told by a field only it has (by, of its own table). An object of a table with
    // cases has the table's own fields and exactly one case's. member: a std::variant with the case's struct among its own.
    template <typename Variant, typename Of>
    FieldTable& Case(std::string by, Variant Fields::*member, Words label, FieldTable<Of, Tables> fields) {
        GYO_ASSERT(fields.cases_.empty() && !fields.version_ && !fields.others_ && "a case is fields, and what they must be together");
        std::vector<FieldNote> notes = fields.Notes();
        GYO_ASSERT(std::any_of(notes.begin(), notes.end(), [&](const FieldNote& note) { return note.name == by && !note.optional; }) &&
                   "a case is told by a field it always has");
        cases_.push_back({{std::move(by), std::move(label), std::move(notes)},
                          [member, fields = std::move(fields)](const Json::ObjectView& data, const Tables& tables, const std::string_view what,
                                                               const std::string& under, Fields& into) {
                              into.*member = fields.ReadFields(data, tables, what, under);
                          }});
        return *this;
    }

    // What the fields must be together: says (the fields, tables) gives what is wrong, for a log; nullopt: nothing. member
    // is the field to change, message what the author is told.
    FieldTable& Rule(std::string member, Words message, std::function<std::optional<std::string>(const Fields&, const Tables&)> says) {
        GYO_ASSERT(std::any_of(entries_.begin(), entries_.end(), [&](const Entry& entry) { return entry.note.name == member; }) &&
                   "a rule is of a field of the table");
        rules_.push_back({std::move(member), std::move(message), std::move(says)});
        return *this;
    }

    // The members the table does not have that a file may have all the same, read by nobody: takes (its name, its value) says
    // which. Without it there is none, so that a misspelt member is found.
    FieldTable& Others(std::function<bool(std::string_view name, const Json::Value& value)> takes) {
        others_ = std::move(takes);
        return *this;
    }

    // Reads an object's data: what names it in the error of a member it does not take ("a door"). The first thing wrong
    // is thrown as FieldRefused: another version, a member the table does not have (but Others), then the fields in the table's order,
    // then the rules. under: what goes before the fields' names in their errors (a group's).
    [[nodiscard]] Fields Read(const Json::ObjectView& data, const Tables& tables, const std::string_view what, const std::string& under = {}) const {
        std::vector<std::string_view> names;
        if (version_) {
            RefusingAt(under + "version", [&] {
                if (data::Integer(data::Member(data, "version"), "version") != *version_) throw std::runtime_error("unsupported version");
            });
            names.push_back("version");
        }
        for (const Entry& entry : entries_) names.push_back(entry.note.name);
        for (const CaseEntry& each : cases_) {
            for (const FieldNote& field : each.note.fields) names.push_back(field.name);
        }
        if (others_) {
            for (const auto member : data) {
                if (others_(member.key, member.value)) names.push_back(member.key);
            }
        }
        OnlyFields(data, names, what, under);
        const CaseEntry* const is = cases_.empty() ? nullptr : &CaseOf(data, what, under);
        Fields read = ReadFields(data, tables, what, under);
        if (is != nullptr) is->read(data, tables, what, under, read);
        return read;
    }

    // What the editor is told of the fields, in the table's order, and of the cases.
    [[nodiscard]] std::vector<FieldNote> Notes() const {
        std::vector<FieldNote> notes;
        for (const Entry& entry : entries_) notes.push_back(entry.note);
        return notes;
    }
    [[nodiscard]] std::vector<FieldNote::Case> Cases() const {
        std::vector<FieldNote::Case> cases;
        for (const CaseEntry& each : cases_) cases.push_back(each.note);
        return cases;
    }

private:
    template <typename Other, typename OtherTables>
    friend class FieldTable;

    using ReadInto = std::function<void(const Json::Value&, const std::string& at, const Tables&, Fields&)>;
    struct Entry final {
        FieldNote note;
        ReadInto read;
        // When.
        std::function<bool(const Fields&, const Tables&)> has{};
        std::string without{};
        std::optional<Words> message{};
    };
    struct CaseEntry final {
        FieldNote::Case note;
        std::function<void(const Json::ObjectView&, const Tables&, std::string_view what, const std::string& under, Fields&)> read;
    };
    struct FieldsRule final {
        std::string member;
        Words message;
        std::function<std::optional<std::string>(const Fields&, const Tables&)> says;
    };

    // The fields and the rules, once no other member is there.
    [[nodiscard]] Fields ReadFields(const Json::ObjectView& data, const Tables& tables, const std::string_view what, const std::string& under) const {
        // An error of the object, not of a field, names an object that is inside another.
        const auto of = [&](const std::string& wrong) { return under.empty() ? wrong : std::string(what) + ": " + wrong; };
        Fields read{};
        for (const Entry& entry : entries_) {
            const std::string at = under + entry.note.name;
            const bool written = HasMember(data, entry.note.name);
            if (entry.has && !entry.has(read, tables)) {
                if (written && !(entry.note.unwritten && IsFalse(Member(data, entry.note.name)))) throw FieldRefused(at, of(entry.without), entry.message);
                continue;
            }
            if (entry.has && !written && !entry.note.optional) throw FieldRefused(at, at + " is missing");
            if (entry.note.optional && !written) continue;
            if (!written) {
                // In which object: one of a list's is not told by the name alone.
                const std::string in = under.empty() ? std::string() : " in " + under.substr(0, under.size() - 1);
                throw FieldRefused(at, "missing member " + entry.note.name + in);
            }
            RefusingAt(at, [&] { entry.read(Member(data, entry.note.name), at, tables, read); });
        }
        for (const FieldsRule& rule : rules_) {
            if (const auto wrong = rule.says(read, tables)) throw FieldRefused(under + rule.member, of(*wrong), rule.message);
        }
        return read;
    }

    // The one case whose field is there; what another case has may not be.
    [[nodiscard]] const CaseEntry& CaseOf(const Json::ObjectView& data, const std::string_view what, const std::string& under) const {
        const CaseEntry* is = nullptr;
        std::size_t count = 0;
        std::string all;
        for (const CaseEntry& each : cases_) {
            all += (all.empty() ? "" : &each == &cases_.back() ? " and " : ", ") + each.note.by;
            if (!HasMember(data, each.note.by)) continue;
            is = &each;
            ++count;
        }
        if (count != 1) throw FieldRefused(std::string(what), std::string(what) + " names " + std::to_string(count) + " of " + all + ": exactly one");
        for (const CaseEntry& other : cases_) {
            for (const FieldNote& field : other.note.fields) {
                const auto same = [&](const FieldNote& own) { return own.name == field.name; };
                if (!HasMember(data, field.name) || std::any_of(is->note.fields.begin(), is->note.fields.end(), same)) continue;
                throw FieldRefused(under + field.name, under + field.name + " goes with " + other.note.by + ", not with " + is->note.by);
            }
        }
        return *is;
    }

    template <typename Member>
    FieldTable& AddNumber(const FieldType type, std::string name, Member Fields::*member, Words label, NumberSpec spec) {
        using Value = FieldValue<Member>;
        static_assert(std::is_same_v<Value, float> || std::is_same_v<Value, double> || std::is_same_v<Value, std::uint32_t>);
        GYO_ASSERT(spec.decimals.has_value() == std::is_same_v<Value, std::uint32_t> && "a whole number of the last decimal is one of so many decimals");
        GYO_ASSERT(spec.refusal.empty() == (std::is_same_v<Value, float> && !spec.range.min && !spec.range.max && !spec.range.nonzero &&
                                            spec.range.above.value_or(0.0) == 0.0) &&
                   "a range has its refusal, but for a float that is only above 0");
        FieldNote note{.name = std::move(name), .type = type, .label = std::move(label), .help = std::move(spec.help), .unit = std::move(spec.unit),
                       .range = spec.range, .decimals = spec.decimals, .step = spec.step};
        if (spec.initial) note.initial = *spec.initial;
        return Add(std::move(note), member,
                   [range = spec.range, decimals = spec.decimals.value_or(0), refusal = std::move(spec.refusal)](
                       const Json::Value& value, const std::string& at, const Tables&) {
                       if constexpr (std::is_same_v<Value, float>) {
                           return ReadFloatField(range, refusal, value, at);
                       } else if constexpr (std::is_same_v<Value, std::uint32_t>) {
                           return ReadDecimalField(range, decimals, refusal, value, at);
                       } else {
                           return ReadDoubleField(range, refusal, value, at);
                       }
                   });
    }

    template <typename Member>
    FieldTable& AddElement(std::string name, Member Fields::*member, FieldElement<FieldValue<Member>, Tables> element) {
        element.note.name = std::move(name);
        return Add(std::move(element.note), member, std::move(element.read));
    }

    template <typename Member, typename Reader>
    FieldTable& Add(FieldNote note, Member Fields::*member, Reader reader) {
        note.optional = detail::FieldValueOf<Member>::kOptional;
        AddEntry(std::move(note), [member, reader = std::move(reader)](const Json::Value& value, const std::string& at, const Tables& tables,
                                                                       Fields& into) { into.*member = reader(value, at, tables); });
        return *this;
    }

    void AddEntry(FieldNote note, ReadInto read) {
        GYO_ASSERT(std::none_of(entries_.begin(), entries_.end(), [&](const Entry& entry) { return entry.note.name == note.name; }) &&
                   "a table names a field once");
        entries_.push_back({std::move(note), std::move(read)});
    }

    std::optional<std::int64_t> version_;
    std::vector<Entry> entries_;
    std::vector<CaseEntry> cases_;
    std::vector<FieldsRule> rules_;
    std::function<bool(std::string_view, const Json::Value&)> others_;
};

} // namespace object_fps_pvp::data
