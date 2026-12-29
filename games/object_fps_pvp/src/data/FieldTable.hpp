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
#include "object_fps_pvp/data/Words.hpp"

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

namespace object_fps_pvp::data {

namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;

// What a field is in the file, by the names of the editor's contract (tools/editor/docs/game-contract.zh-Hant.md 2.3,
// data-contract.zh-Hant.md 2).
enum class FieldType : std::uint8_t { Number, Integer, Angle, Boolean, Text, Choice, Position, Size, Color, Reference, Group, Raw, List, Line, Id };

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

// What the editor is told of one field, or of each of a list's (which has no name).
struct FieldNote final {
    std::string name{};
    FieldType type = FieldType::Raw;
    Words label;
    std::optional<Words> help{};
    std::string unit{};
    bool optional = false;
    FieldInitial initial{};
    // A number's, or how many a list has.
    FieldRange range{};
    // A number's most decimals.
    std::optional<int> decimals{};
    // A text's, an id's, or a line's text's; a line's line id's.
    std::optional<std::size_t> minBytes{};
    std::optional<std::size_t> maxBytes{};
    std::optional<std::size_t> lineMaxBytes{};
    std::vector<FieldChoice> choices{};
    // A reference's; byFile: the file writes the file the list names, not the thing's id.
    std::optional<ContentList> list{};
    bool byFile = false;
    // A group's.
    std::vector<FieldNote> fields{};
    // A list's: what each is (one note), and the field of each that no two have the same.
    std::vector<FieldNote> of{};
    std::string unique{};
    // How a new thing's line id is written ("item.{id}.name").
    std::string line{};
    // The way to what must be there for the field to be (data-contract 2.2); empty: it always may.
    std::string when{};
};

// A kind of the content's files that the editor shows and changes (data-contract.zh-Hant.md 1), from the tables that read
// them.
struct RecordNote final {
    // Its name, its label, and the file that lists its files.
    ContentList files;
    // Where a new one's file goes ("items/{id}/item.json"), and the catalog entry it gets; none: the editor adds none.
    struct New final {
        std::string file;
        std::string type;
        std::string id;
    };
    std::optional<New> added{};
    // The field that is its id; empty: its file is what names it.
    std::string id{};
    // The field that is what an author reads it as; or that of the record whose field names it.
    std::string title{};
    struct TitleOf final {
        std::string record;
        std::string field;
    };
    std::optional<TitleOf> titleOf{};
    std::vector<FieldNote> fields{};
};

// What a number may be told apart from its name and label. refusal: the error of a number outside the range; empty for
// a float that has no range or only has to be above 0 (Finite and Positive say it).
struct NumberSpec final {
    FieldRange range{};
    std::optional<double> initial{};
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

// refusal: the error of a list with fewer or more than it may have. unique: the text or id field of each (a group) that no
// two have the same.
struct ListSpec final {
    std::optional<std::size_t> min{};
    std::optional<std::size_t> max{};
    std::string refusal{};
    std::string unique{};
};

struct LineSpec final {
    std::string line;
    std::size_t maxBytes = 0;
    std::size_t lineMaxBytes = 0;
};

// Data that names nothing of the content.
struct NoTables final {};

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
// Of a to z, 0 to 9 and _ only: what may be in a file's name and in a line id.
[[nodiscard]] std::string ReadIdField(std::size_t maxBytes, const Json::Value& value, const std::string& at);
[[nodiscard]] Math::Vec3 ReadSizeField(const Json::Value& value, const std::string& at);
// The place of the choice whose value the file writes.
[[nodiscard]] std::size_t ReadChoiceField(const std::vector<FieldChoice>& choices, const Json::Value& value, const std::string& at);
// Has each of the list read, in order, by its place ("slots[2]").
void ReadListField(const ListSpec& spec, const Json::Value& value, const std::string& at,
                   const std::function<void(const Json::Value& each, const std::string& eachAt)>& read);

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
// An object of its own fields; their errors name them behind the object's name ("respawn.seconds").
template <typename Fields, typename Tables>
[[nodiscard]] FieldElement<Fields, Tables> GroupElement(Words label, FieldTable<Fields, Tables> fields) {
    std::vector<FieldNote> notes = fields.Notes();
    return {{.type = FieldType::Group, .label = std::move(label), .fields = std::move(notes)},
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
    // A whole number (std::int64_t, or std::uint32_t for one that is never negative); it always has a refusal, its range
    // being its own.
    template <typename Member>
    FieldTable& Integer(std::string name, Member Fields::*member, Words label, const std::int64_t initial, FieldRange range, std::string refusal) {
        using Value = FieldValue<Member>;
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
    // it, and throws for one the game does not take.
    template <typename Member, typename Reader>
    FieldTable& Reference(std::string name, Member Fields::*member, Words label, ContentList list, Reader reader, std::optional<Words> help = {}) {
        return Add({.name = std::move(name), .type = FieldType::Reference, .label = std::move(label), .help = std::move(help), .list = std::move(list)},
                   member, [reader = std::move(reader)](const Json::Value& value, const std::string& at, const Tables& tables) {
                       return reader(String(value, at), at, tables);
                   });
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
        FieldNote note{.name = std::move(name), .type = FieldType::List, .label = std::move(label), .of = {std::move(of.note)}, .unique = spec.unique};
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
        GYO_ASSERT(shared.rules_.empty() && !shared.version_ && !shared.others_ && "a rule, a version and the other members are of the kind's own table");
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
    // whether the fields before it have it. Without it, a file may not write the field; with it, the field is as any.
    FieldTable& When(std::string when, std::function<bool(const Fields&, const Tables&)> has) {
        GYO_ASSERT(!entries_.empty() && "there is a field to say it of");
        entries_.back().note.when = std::move(when);
        entries_.back().has = std::move(has);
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
        if (others_) {
            for (const auto member : data) {
                if (others_(member.key, member.value)) names.push_back(member.key);
            }
        }
        OnlyFields(data, names, what, under);
        Fields read{};
        for (const Entry& entry : entries_) {
            const std::string at = under + entry.note.name;
            const bool written = HasMember(data, entry.note.name);
            if (entry.has && !entry.has(read, tables)) {
                if (written) throw FieldRefused(at, at + " without " + entry.note.when);
                continue;
            }
            if (entry.note.optional && !written) continue;
            RefusingAt(at, [&] { entry.read(Member(data, entry.note.name), at, tables, read); });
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
    template <typename Other, typename OtherTables>
    friend class FieldTable;

    using ReadInto = std::function<void(const Json::Value&, const std::string& at, const Tables&, Fields&)>;
    struct Entry final {
        FieldNote note;
        ReadInto read;
        // When.
        std::function<bool(const Fields&, const Tables&)> has{};
    };
    struct FieldsRule final {
        std::string member;
        Words message;
        std::function<std::optional<std::string>(const Fields&, const Tables&)> says;
    };

    template <typename Member>
    FieldTable& AddNumber(const FieldType type, std::string name, Member Fields::*member, Words label, NumberSpec spec) {
        using Value = FieldValue<Member>;
        static_assert(std::is_same_v<Value, float> || std::is_same_v<Value, double> || std::is_same_v<Value, std::uint32_t>);
        GYO_ASSERT(spec.decimals.has_value() == std::is_same_v<Value, std::uint32_t> && "a whole number of the last decimal is one of so many decimals");
        GYO_ASSERT(spec.refusal.empty() == (std::is_same_v<Value, float> && !spec.range.min && !spec.range.max && !spec.range.nonzero &&
                                            spec.range.above.value_or(0.0) == 0.0) &&
                   "a range has its refusal, but for a float that is only above 0");
        FieldNote note{.name = std::move(name), .type = type, .label = std::move(label), .help = std::move(spec.help), .unit = std::move(spec.unit),
                       .range = spec.range, .decimals = spec.decimals};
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
    std::vector<FieldsRule> rules_;
    std::function<bool(std::string_view, const Json::Value&)> others_;
};

} // namespace object_fps_pvp::data
