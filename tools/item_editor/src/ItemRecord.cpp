#include "item_editor/ItemRecord.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Writer.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <utility>

namespace item_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

// The members of version 4, in the order the editor writes a new one.
constexpr std::array<std::string_view, 11> kMemberOrder{"version", "id",        "name",   "description", "slots", "weapon",
                                                        "stack",   "ammo",      "container", "ground",   "look"};

constexpr std::array<FieldInfo, 9> kFields{{
    {Field::Name, "name", "the name the player reads (1 to 128 bytes)", false},
    {Field::Description, "description", "a few words on it (1 to 1024 bytes)", true},
    {Field::Slots, "slots", "the kinds of slot it goes in (1 to 32 bytes each, at least one)", false},
    {Field::Weapon, "weapon", "the weapon it is: an entry of weapons/weapons.json", true},
    {Field::Stack, "stack", "how many one stack holds (1 to 4294967295)", true},
    {Field::Caliber, "ammo.caliber", "the ammunition it is (1 to 32 bytes)", true},
    {Field::Container, "container", "the slots inside it: {name, kind} each, names apart", true},
    {Field::GroundSize, "ground.size", "the box it lies in on the ground: width, height, depth in metres", false},
    {Field::Color, "look.color", "the colour it is drawn in: red, green, blue from 0 to 1", true},
}};

constexpr bool FieldsInOrder() {
    for (std::size_t index = 0; index < kFields.size(); ++index) {
        if (static_cast<std::size_t>(kFields[index].field) != index) return false;
    }
    return true;
}
static_assert(FieldsInOrder(), "kFields is indexed by Field");

// What went wrong with a value while reading it: message says why, detail names the field (or member). SetField and
// ReadItem turn it into their own error.
template <class T>
using Read = Result<T>;

Base::Err<Error> Bad(std::string where, std::string why) {
    return Base::Err(Error::Make(ErrorCode::InvalidValue, std::move(why), std::move(where)));
}

Read<std::string> BoundedString(const Json::Value value, const std::string& where, const std::size_t limit) {
    const auto text = value.AsString();
    if (!text) return Bad(where, "is not a string");
    if (text->empty() || text->size() > limit) return Bad(where, "is not 1 to " + std::to_string(limit) + " bytes");
    return std::string(*text);
}

Read<Json::ObjectView> ObjectOf(const Json::Value value, const std::string& where,
                                const std::initializer_list<std::string_view> allowed) {
    const auto object = value.AsObject();
    if (!object) return Bad(where, "is not an object");
    for (const Json::Member member : *object) {
        if (std::find(allowed.begin(), allowed.end(), member.key) == allowed.end()) {
            return Bad(where, "has a member '" + std::string(member.key) + "' it does not take");
        }
    }
    return *object;
}

Read<Json::Value> Required(const Json::ObjectView object, const std::string_view key, const std::string& where) {
    const auto value = object.Find(key);
    if (!value) return Bad(where, "has no " + std::string(key));
    return *value;
}

Read<Line> ReadLine(const Json::Value value, const std::string& where, const std::size_t textLimit) {
    auto object = ObjectOf(value, where, {"line", "text"});
    if (!object) return Base::Err(std::move(object).error());
    auto line = Required(*object, "line", where);
    if (!line) return Base::Err(std::move(line).error());
    auto text = Required(*object, "text", where);
    if (!text) return Base::Err(std::move(text).error());
    auto lineText = BoundedString(*line, where + ".line", kMaxLineBytes);
    if (!lineText) return Base::Err(std::move(lineText).error());
    auto textText = BoundedString(*text, where + ".text", textLimit);
    if (!textText) return Base::Err(std::move(textText).error());
    return Line{std::move(*lineText), std::move(*textText)};
}

Read<std::vector<std::string>> ReadSlots(const Json::Value value, const std::string& where) {
    const auto array = value.AsArray();
    if (!array) return Bad(where, "is not an array");
    std::vector<std::string> slots;
    for (const Json::Value slot : *array) {
        auto kind = BoundedString(slot, where, kMaxSlotBytes);
        if (!kind) return Bad(where, "has a kind that " + kind.error().message);
        slots.push_back(std::move(*kind));
    }
    if (slots.empty()) return Bad(where, "names no kind");
    return slots;
}

// A path inside the content, as the game reads one (data::ContentPath): parts between '/' not empty, not '.' or '..',
// without '\' or ':'.
Read<std::string> ReadContentPath(const Json::Value value, const std::string& where) {
    const auto text = value.AsString();
    if (!text) return Bad(where, "is not a string");
    const std::string path(*text);
    std::size_t start = 0;
    while (true) {
        const std::size_t end = path.find('/', start);
        const std::string_view part =
            std::string_view(path).substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (part.empty() || part == "." || part == ".." || part.find_first_of("\\:") != std::string_view::npos) {
            return Bad(where, "is not a path inside the content: " + path);
        }
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return path;
}

Read<std::uint64_t> ReadStack(const Json::Value value, const std::string& where) {
    const auto number = value.AsUint64();
    if (!number || *number < 1 || *number > kMaxStack) return Bad(where, "is not a whole number from 1 to 4294967295");
    return *number;
}

Read<std::vector<ContainerSlot>> ReadContainer(const Json::Value value, const std::string& where) {
    const auto array = value.AsArray();
    if (!array) return Bad(where, "is not an array");
    std::vector<ContainerSlot> slots;
    std::set<std::string> names;
    for (const Json::Value element : *array) {
        auto object = ObjectOf(element, where, {"name", "kind"});
        if (!object) return Bad(where, "has a slot that " + object.error().message);
        auto name = Required(*object, "name", where);
        if (!name) return Bad(where, "has a slot that " + name.error().message);
        auto kind = Required(*object, "kind", where);
        if (!kind) return Bad(where, "has a slot that " + kind.error().message);
        auto nameText = BoundedString(*name, where, kMaxSlotBytes);
        if (!nameText) return Bad(where, "has a slot name that " + nameText.error().message);
        auto kindText = BoundedString(*kind, where, kMaxSlotBytes);
        if (!kindText) return Bad(where, "has a slot kind that " + kindText.error().message);
        if (!names.insert(*nameText).second) return Bad(where, "names the slot '" + *nameText + "' twice");
        slots.push_back(ContainerSlot{std::move(*nameText), std::move(*kindText)});
    }
    if (slots.empty()) return Bad(where, "names no slot");
    return slots;
}

// Three numbers, finite as the single precision the game holds them in.
Read<Triple> ReadTriple(const Json::Value value, const std::string& where) {
    const auto array = value.AsArray();
    if (!array || array->Size() != 3) return Bad(where, "is not three numbers");
    Triple triple{};
    std::size_t index = 0;
    for (const Json::Value element : *array) {
        const auto number = element.AsDouble();
        if (!number || !std::isfinite(static_cast<float>(*number))) return Bad(where, "is not three finite numbers");
        triple[index++] = *number;
    }
    return triple;
}

Read<Triple> ReadGroundSize(const Json::Value value, const std::string& where) {
    auto size = ReadTriple(value, where);
    if (!size) return size;
    for (const double extent : *size) {
        if (!(static_cast<float>(extent) > 0.0F)) return Bad(where, "is not three positive numbers");
    }
    return size;
}

Read<Triple> ReadColor(const Json::Value value, const std::string& where) {
    auto color = ReadTriple(value, where);
    if (!color) return color;
    for (const double channel : *color) {
        const auto value = static_cast<float>(channel);
        if (!(value >= 0.0F && value <= 1.0F)) return Bad(where, "has a channel not from 0 to 1");
    }
    return color;
}

bool IsNull(const Json::Value value) noexcept {
    return value.GetKind() == Json::Kind::Null;
}

// Applies value to the field. On failure fields is unchanged.
Result<void> Apply(ItemFields& fields, const Field field, const Json::Value value) {
    // kFields is in Field's order.
    const std::string where(kFields[static_cast<std::size_t>(field)].name);
    switch (field) {
    case Field::Name: {
        auto text = BoundedString(value, where, kMaxNameBytes);
        if (!text) return Base::Err(std::move(text).error());
        fields.name.text = std::move(*text);
        return {};
    }
    case Field::Description: {
        if (IsNull(value)) {
            fields.description.reset();
            return {};
        }
        auto text = BoundedString(value, where, kMaxDescriptionBytes);
        if (!text) return Base::Err(std::move(text).error());
        if (fields.description) {
            fields.description->text = std::move(*text);
        } else {
            fields.description = Line{"item." + fields.id + ".description", std::move(*text)};
        }
        return {};
    }
    case Field::Slots: {
        auto slots = ReadSlots(value, where);
        if (!slots) return Base::Err(std::move(slots).error());
        fields.slots = std::move(*slots);
        return {};
    }
    case Field::Weapon: {
        if (IsNull(value)) {
            fields.weapon.reset();
            return {};
        }
        auto path = ReadContentPath(value, where);
        if (!path) return Base::Err(std::move(path).error());
        fields.weapon = std::move(*path);
        return {};
    }
    case Field::Stack: {
        if (IsNull(value)) {
            fields.stack.reset();
            return {};
        }
        auto stack = ReadStack(value, where);
        if (!stack) return Base::Err(std::move(stack).error());
        fields.stack = *stack;
        return {};
    }
    case Field::Caliber: {
        if (IsNull(value)) {
            fields.caliber.reset();
            return {};
        }
        auto caliber = BoundedString(value, where, kMaxCaliberBytes);
        if (!caliber) return Base::Err(std::move(caliber).error());
        fields.caliber = std::move(*caliber);
        return {};
    }
    case Field::Container: {
        if (IsNull(value)) {
            fields.container.clear();
            return {};
        }
        auto container = ReadContainer(value, where);
        if (!container) return Base::Err(std::move(container).error());
        fields.container = std::move(*container);
        return {};
    }
    case Field::GroundSize: {
        auto size = ReadGroundSize(value, where);
        if (!size) return Base::Err(std::move(size).error());
        fields.groundSize = *size;
        return {};
    }
    case Field::Color: {
        if (IsNull(value)) {
            fields.color.reset();
            return {};
        }
        auto color = ReadColor(value, where);
        if (!color) return Base::Err(std::move(color).error());
        fields.color = *color;
        return {};
    }
    }
    return Bad(where, "is not a field");
}

// Writing: compact JSON, one value.

void WriteLine(Json::Writer& writer, const Line& line) {
    writer.BeginObject();
    writer.Key("line");
    writer.String(line.line);
    writer.Key("text");
    writer.String(line.text);
    writer.EndObject();
}

void WriteTriple(Json::Writer& writer, const Triple& triple) {
    writer.BeginArray();
    for (const double value : triple) writer.Double(value);
    writer.EndArray();
}

void WriteStrings(Json::Writer& writer, const std::vector<std::string>& strings) {
    writer.BeginArray();
    for (const std::string& text : strings) writer.String(text);
    writer.EndArray();
}

void WriteContainerSlot(Json::Writer& writer, const ContainerSlot& slot) {
    writer.BeginObject();
    writer.Key("name");
    writer.String(slot.name);
    writer.Key("kind");
    writer.String(slot.kind);
    writer.EndObject();
}

void WriteFieldValue(Json::Writer& writer, const ItemFields& fields, const Field field) {
    switch (field) {
    case Field::Name: writer.String(fields.name.text); return;
    case Field::Description: fields.description ? writer.String(fields.description->text) : writer.Null(); return;
    case Field::Slots: WriteStrings(writer, fields.slots); return;
    case Field::Weapon: fields.weapon ? writer.String(*fields.weapon) : writer.Null(); return;
    case Field::Stack: fields.stack ? writer.Uint(*fields.stack) : writer.Null(); return;
    case Field::Caliber: fields.caliber ? writer.String(*fields.caliber) : writer.Null(); return;
    case Field::Container:
        if (fields.container.empty()) {
            writer.Null();
            return;
        }
        writer.BeginArray();
        for (const ContainerSlot& slot : fields.container) WriteContainerSlot(writer, slot);
        writer.EndArray();
        return;
    case Field::GroundSize: WriteTriple(writer, fields.groundSize); return;
    case Field::Color: fields.color ? WriteTriple(writer, *fields.color) : writer.Null(); return;
    }
}

// The member's value from fields, compact. Only called for a member the fields have.
void WriteMember(Json::Writer& writer, const std::string_view key, const ItemFields& fields) {
    if (key == "version") {
        writer.Int(kItemVersion);
    } else if (key == "id") {
        writer.String(fields.id);
    } else if (key == "name") {
        WriteLine(writer, fields.name);
    } else if (key == "description") {
        WriteLine(writer, *fields.description);
    } else if (key == "slots") {
        WriteStrings(writer, fields.slots);
    } else if (key == "weapon") {
        writer.String(*fields.weapon);
    } else if (key == "stack") {
        writer.Uint(*fields.stack);
    } else if (key == "ammo") {
        writer.BeginObject();
        writer.Key("caliber");
        writer.String(*fields.caliber);
        writer.EndObject();
    } else if (key == "ground") {
        writer.BeginObject();
        writer.Key("size");
        WriteTriple(writer, fields.groundSize);
        writer.EndObject();
    } else if (key == "look") {
        writer.BeginObject();
        writer.Key("color");
        WriteTriple(writer, *fields.color);
        writer.EndObject();
    }
}

// Whether the member's part of the fields differs between a and b.
bool MemberDiffers(const std::string_view key, const ItemFields& a, const ItemFields& b) {
    if (key == "id") return a.id != b.id;
    if (key == "name") return a.name != b.name;
    if (key == "description") return a.description != b.description;
    if (key == "slots") return a.slots != b.slots;
    if (key == "weapon") return a.weapon != b.weapon;
    if (key == "stack") return a.stack != b.stack;
    if (key == "ammo") return a.caliber != b.caliber;
    if (key == "container") return a.container != b.container;
    if (key == "ground") return a.groundSize != b.groundSize;
    if (key == "look") return a.color != b.color;
    return false; // version
}

// Whether the fields have the member (look without a colour: only when the file had one and it did not change).
bool HasMember(const std::string_view key, const ItemFields& fields) {
    if (key == "description") return fields.description.has_value();
    if (key == "weapon") return fields.weapon.has_value();
    if (key == "stack") return fields.stack.has_value();
    if (key == "ammo") return fields.caliber.has_value();
    if (key == "container") return !fields.container.empty();
    if (key == "look") return fields.color.has_value();
    return true;
}

std::size_t OrderOf(const std::string_view key) {
    return static_cast<std::size_t>(std::find(kMemberOrder.begin(), kMemberOrder.end(), key) - kMemberOrder.begin());
}

std::string Where(const Error& error) {
    return error.detail + " " + error.message;
}

Error ItemFault(const Error& fault) {
    return Error::Make(ErrorCode::InvalidItem, "not an item file the editor reads", Where(fault));
}

Error ItemFault(const std::string& where, const std::string& why) {
    return Error::Make(ErrorCode::InvalidItem, "not an item file the editor reads", where + " " + why);
}

} // namespace

std::span<const FieldInfo> Fields() noexcept {
    return kFields;
}

const FieldInfo* FindField(const std::string_view name) noexcept {
    for (const FieldInfo& info : kFields) {
        if (info.name == name) return &info;
    }
    return nullptr;
}

Result<void> SetField(ItemFields& fields, const Field field, const Json::Value value) {
    ItemFields changed = fields;
    auto applied = Apply(changed, field, value);
    if (!applied) {
        return Base::Err(Error::Make(ErrorCode::InvalidValue, "the field does not take the value",
                                     Where(applied.error())));
    }
    fields = std::move(changed);
    return {};
}

std::string FieldText(const ItemFields& fields, const Field field) {
    std::string text;
    Json::Writer writer(text);
    WriteFieldValue(writer, fields, field);
    // The fields hold what was read or set from JSON: valid UTF-8 and finite numbers, so writing cannot fail.
    const auto done = writer.Finish();
    GYO_ASSERT(done.has_value());
    return text;
}

std::vector<Problem> CheckRecord(const ItemFields& fields) {
    std::vector<Problem> problems;
    const auto add = [&](std::string field, std::string message) {
        problems.push_back(Problem{fields.id, std::move(field), std::move(message)});
    };
    if (fields.caliber && !fields.stack) add("stack", "ammunition stacks: an item with ammo.caliber has a stack");
    if (fields.weapon && fields.stack) add("stack", "a weapon does not stack: an item with a weapon has no stack");
    if (!fields.container.empty() && fields.stack) {
        add("stack", "a stack holds nothing: an item with a container has no stack");
    }
    return problems;
}

Result<ItemFile> ReadItem(const std::string_view text) {
    const auto document = Json::Parse(text);
    if (!document) {
        return Base::Err(Error::Make(ErrorCode::InvalidItem, "not JSON", Base::CauseDetail(document.error())));
    }
    const auto root = document->Root().AsObject();
    if (!root) return Base::Err(ItemFault("the file", "is not an object"));

    ItemFile file;
    ItemFields& fields = file.fields;
    bool hasName = false;
    bool hasSlots = false;
    bool hasGround = false;
    for (const Json::Member member : *root) {
        const std::string key(member.key);
        if (OrderOf(key) == kMemberOrder.size()) return Base::Err(ItemFault(key, "is not a member of version 4"));
        std::string value;
        Json::Writer writer(value);
        Json::WriteValue(writer, member.value);
        if (auto done = writer.Finish(); !done) {
            return Base::Err(Error::Make(ErrorCode::InvalidItem, "a member cannot be kept", Base::CauseDetail(done.error(), key)));
        }
        file.members.push_back(RawMember{key, std::move(value)});

        Result<void> read{};
        if (key == "version") {
            const auto version = member.value.AsInt64();
            if (!version || *version != kItemVersion) return Base::Err(ItemFault("version", "is not 4"));
        } else if (key == "id") {
            auto id = BoundedString(member.value, "id", kMaxIdBytes);
            if (!id) return Base::Err(ItemFault(id.error()));
            fields.id = std::move(*id);
        } else if (key == "name") {
            auto name = ReadLine(member.value, "name", kMaxNameBytes);
            if (!name) return Base::Err(ItemFault(name.error()));
            fields.name = std::move(*name);
            hasName = true;
        } else if (key == "description") {
            auto description = ReadLine(member.value, "description", kMaxDescriptionBytes);
            if (!description) return Base::Err(ItemFault(description.error()));
            fields.description = std::move(*description);
        } else if (key == "slots") {
            read = Apply(fields, Field::Slots, member.value);
            hasSlots = true;
        } else if (key == "weapon") {
            read = Apply(fields, Field::Weapon, member.value);
        } else if (key == "stack") {
            read = Apply(fields, Field::Stack, member.value);
        } else if (key == "ammo") {
            // The game reads ammo's caliber and nothing else of it.
            const auto ammo = member.value.AsObject();
            if (!ammo) return Base::Err(ItemFault("ammo", "is not an object"));
            auto caliber = Required(*ammo, "caliber", "ammo");
            if (!caliber) return Base::Err(ItemFault(caliber.error()));
            read = Apply(fields, Field::Caliber, *caliber);
        } else if (key == "container") {
            read = Apply(fields, Field::Container, member.value);
            if (read && fields.container.empty()) return Base::Err(ItemFault("container", "names no slot"));
        } else if (key == "ground") {
            auto ground = ObjectOf(member.value, "ground", {"size"});
            if (!ground) return Base::Err(ItemFault(ground.error()));
            auto size = Required(*ground, "size", "ground");
            if (!size) return Base::Err(ItemFault(size.error()));
            read = Apply(fields, Field::GroundSize, *size);
            hasGround = true;
        } else if (key == "look") {
            auto look = ObjectOf(member.value, "look", {"color"});
            if (!look) return Base::Err(ItemFault(look.error()));
            if (const auto color = look->Find("color")) read = Apply(fields, Field::Color, *color);
        }
        if (!read) return Base::Err(ItemFault(read.error()));
    }
    if (fields.id.empty()) return Base::Err(ItemFault("the item", "has no id"));
    if (!hasName) return Base::Err(ItemFault("the item", "has no name"));
    if (!hasSlots) return Base::Err(ItemFault("the item", "has no slots"));
    if (!hasGround) return Base::Err(ItemFault("the item", "has no ground"));
    if (std::find_if(file.members.begin(), file.members.end(), [](const RawMember& m) { return m.key == "version"; }) ==
        file.members.end()) {
        return Base::Err(ItemFault("version", "is missing"));
    }
    return file;
}

Result<std::string> WriteItem(const ItemFields& fields, const ItemFile& read) {
    // The members to write, in order: those read, then each one added at its place in version 4's order.
    std::vector<std::string> keys;
    for (const RawMember& member : read.members) keys.push_back(member.key);
    for (const std::string_view key : kMemberOrder) {
        if (std::find(keys.begin(), keys.end(), key) != keys.end() || !HasMember(key, fields)) continue;
        auto at = keys.begin();
        while (at != keys.end() && OrderOf(*at) < OrderOf(key)) ++at;
        keys.insert(at, std::string(key));
    }

    std::string text = "{\n";
    bool first = true;
    for (const std::string& key : keys) {
        const auto raw = std::find_if(read.members.begin(), read.members.end(),
                                      [&](const RawMember& member) { return member.key == key; });
        // A container is written one slot a line whether it changed or not: its slots hold only strings, so nothing
        // of the file is lost.
        const bool kept = raw != read.members.end() && key != "container" && !MemberDiffers(key, fields, read.fields);
        if (!kept && !HasMember(key, fields)) continue; // gone
        text += first ? "  \"" : ",\n  \"";
        first = false;
        text += key;
        text += "\": ";
        if (kept) {
            text += raw->value;
            continue;
        }
        if (key == "container") {
            // One slot a line.
            text += "[";
            for (std::size_t index = 0; index < fields.container.size(); ++index) {
                std::string slot;
                Json::Writer writer(slot);
                WriteContainerSlot(writer, fields.container[index]);
                if (auto done = writer.Finish(); !done) {
                    return Base::Err(Error::Make(ErrorCode::InvalidValue, "cannot be written as JSON", Base::CauseDetail(done.error(), key)));
                }
                text += index == 0 ? "\n    " : ",\n    ";
                text += slot;
            }
            text += "\n  ]";
            continue;
        }
        std::string value;
        Json::Writer writer(value);
        WriteMember(writer, key, fields);
        if (auto done = writer.Finish(); !done) {
            return Base::Err(Error::Make(ErrorCode::InvalidValue, "cannot be written as JSON", Base::CauseDetail(done.error(), key)));
        }
        text += value;
    }
    text += "\n}\n";
    return text;
}

} // namespace item_editor
