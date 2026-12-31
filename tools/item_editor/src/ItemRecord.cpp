#include "item_editor/ItemRecord.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

namespace item_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

constexpr std::array<FieldInfo, 10> kFields{{
    {Field::Name, "name", "the name the player reads", false},
    {Field::Counter, "counter", "the word a number of them is said with", true},
    {Field::Description, "description", "a few words on it", true},
    {Field::Slots, "slots", "the kinds of slot it goes in", false},
    {Field::Weapon, "weapon", "the weapon file it is", true},
    {Field::Stack, "stack", "how many one stack holds", true},
    {Field::Caliber, "caliber", "the ammunition it is", true},
    {Field::Container, "container", "the slots inside it: {name, kind} each", true},
    {Field::GroundSize, "ground_size", "the box it lies in on the ground: width, height, depth in metres", false},
    {Field::Color, "color", "the colour it is drawn in: red, green, blue from 0 to 1", true},
}};

constexpr bool FieldsInOrder() {
    for (std::size_t index = 0; index < kFields.size(); ++index) {
        if (static_cast<std::size_t>(kFields[index].field) != index) return false;
    }
    return true;
}
static_assert(FieldsInOrder(), "kFields is indexed by Field");

// A value the field does not take: why, and the field.
Base::Err<Error> Bad(const std::string_view field, std::string why) {
    return Base::Err(Error::Make(ErrorCode::InvalidValue, std::move(why), std::string(field)));
}

std::string_view NameOf(const Field field) noexcept {
    return kFields[static_cast<std::size_t>(field)].name; // kFields is in Field's order
}

Result<std::string> StringOf(const Json::Value value, const std::string_view field) {
    const auto text = value.AsString();
    if (!text) return Bad(field, "is not a string");
    return std::string(*text);
}

Result<std::string> SlotKindOf(const Json::Value value, const std::string_view field) {
    const auto text = value.AsString();
    if (!text) return Bad(field, "has an element that is not a string");
    return std::string(*text);
}

Result<ContainerSlot> ContainerSlotOf(const Json::Value value, const std::string_view field) {
    const auto object = value.AsObject();
    if (!object) return Bad(field, "has a slot that is not an object");
    ContainerSlot slot;
    bool hasName = false;
    bool hasKind = false;
    for (const Json::Member member : *object) {
        const auto text = member.value.AsString();
        if (member.key == "name" && text) {
            slot.name = std::string(*text);
            hasName = true;
        } else if (member.key == "kind" && text) {
            slot.kind = std::string(*text);
            hasKind = true;
        } else {
            return Bad(field, "has a slot that is not { \"name\": string, \"kind\": string }");
        }
    }
    if (!hasName || !hasKind) return Bad(field, "has a slot that is not { \"name\": string, \"kind\": string }");
    return slot;
}

// The elements of an array, each read by read.
template <class T, class ReadElement>
Result<std::vector<T>> ArrayOf(const Json::Value value, const std::string_view field, ReadElement&& read) {
    const auto array = value.AsArray();
    if (!array) return Bad(field, "is not an array");
    std::vector<T> elements;
    for (const Json::Value element : *array) {
        auto got = read(element, field);
        if (!got) return Base::Err(std::move(got).error());
        elements.push_back(std::move(got).value());
    }
    return elements;
}

Result<Triple> TripleOf(const Json::Value value, const std::string_view field) {
    const auto array = value.AsArray();
    if (!array || array->Size() != 3) return Bad(field, "is not three numbers");
    Triple triple{};
    std::size_t index = 0;
    for (const Json::Value element : *array) {
        const auto number = element.AsDouble();
        if (!number) return Bad(field, "is not three numbers");
        triple[index++] = *number;
    }
    return triple;
}

bool Finite(const Triple& triple) noexcept {
    return std::all_of(triple.begin(), triple.end(), [](const double number) { return std::isfinite(number); });
}

bool IsNull(const Json::Value value) noexcept {
    return value.GetKind() == Json::Kind::Null;
}

// Sets an optional member from value, or clears it on null.
template <class T, class ReadValue>
Result<void> SetOptional(std::optional<T>& member, const Json::Value value, ReadValue&& read) {
    if (IsNull(value)) {
        member.reset();
        return {};
    }
    auto got = read(value);
    if (!got) return Base::Err(std::move(got).error());
    member = std::move(got).value();
    return {};
}

// Applies value to the field's member, reading its type only (CheckField checks the value). On failure fields may be
// partly changed: SetField works on a copy.
Result<void> Apply(ItemFields& fields, const Field field, const Json::Value value) {
    const std::string_view name = NameOf(field);
    switch (field) {
    case Field::Name: {
        auto text = StringOf(value, name);
        if (!text) return Base::Err(std::move(text).error());
        fields.name = std::move(text).value();
        return {};
    }
    case Field::Counter:
        return SetOptional(fields.counter, value, [&](const Json::Value v) { return StringOf(v, name); });
    case Field::Description:
        return SetOptional(fields.description, value, [&](const Json::Value v) { return StringOf(v, name); });
    case Field::Slots: {
        auto slots = ArrayOf<std::string>(value, name, &SlotKindOf);
        if (!slots) return Base::Err(std::move(slots).error());
        fields.slots = std::move(slots).value();
        return {};
    }
    case Field::Weapon:
        return SetOptional(fields.weapon, value, [&](const Json::Value v) { return StringOf(v, name); });
    case Field::Stack:
        return SetOptional(fields.stack, value, [&](const Json::Value v) -> Result<std::uint64_t> {
            const auto number = v.AsUint64();
            if (!number) return Bad(name, "is not a whole number from 0");
            return *number;
        });
    case Field::Caliber:
        return SetOptional(fields.caliber, value, [&](const Json::Value v) { return StringOf(v, name); });
    case Field::Container:
        return SetOptional(fields.container, value,
                           [&](const Json::Value v) { return ArrayOf<ContainerSlot>(v, name, &ContainerSlotOf); });
    case Field::GroundSize: {
        auto size = TripleOf(value, name);
        if (!size) return Base::Err(std::move(size).error());
        fields.groundSize = *size;
        return {};
    }
    case Field::Color: return SetOptional(fields.color, value, [&](const Json::Value v) { return TripleOf(v, name); });
    }
    return Bad(name, "is not a field");
}

// One element changed in a list: change(list, read) with the field's list and how its elements are read.
template <class Change>
Result<void> ChangeList(ItemFields& fields, const Field field, Change&& change) {
    ItemFields changed = fields;
    Result<void> done;
    switch (field) {
    case Field::Slots: done = change(changed.slots, &SlotKindOf); break;
    case Field::Container:
        if (!changed.container) changed.container.emplace();
        done = change(*changed.container, &ContainerSlotOf);
        break;
    default:
        return Base::Err(Error::Make(ErrorCode::UnknownField, "not a list field", std::string(NameOf(field))));
    }
    if (!done) return done;
    fields = std::move(changed);
    return {};
}

Base::Err<Error> OutOfList(const Field field) {
    return Bad(NameOf(field), "has no element at that index");
}

void WriteTriple(Json::Writer& writer, const Triple& triple) {
    writer.BeginArray();
    for (const double number : triple) writer.Double(number);
    writer.EndArray();
}

void WriteOptionalString(Json::Writer& writer, const std::optional<std::string>& text) {
    if (text) {
        writer.String(*text);
    } else {
        writer.Null();
    }
}

} // namespace

std::span<const FieldInfo> Fields() noexcept {
    return kFields;
}

const FieldInfo* FindField(const std::string_view name) noexcept {
    const auto found = std::find_if(kFields.begin(), kFields.end(), [&](const FieldInfo& info) { return info.name == name; });
    return found == kFields.end() ? nullptr : &*found;
}

Result<void> SetField(ItemFields& fields, const Field field, const Json::Value value) {
    ItemFields changed = fields;
    if (auto applied = Apply(changed, field, value); !applied) return Base::Err(std::move(applied).error());
    if (auto checked = CheckField(changed, field); !checked) return checked;
    if (field == Field::Weapon) changed.brokenWeapon.reset();
    fields = std::move(changed);
    return {};
}

Result<void> CheckField(const ItemFields& fields, const Field field) {
    const std::string_view name = NameOf(field);
    switch (field) {
    case Field::Weapon:
        if (fields.weapon && fields.weapon->empty()) return Bad(name, "is an empty path");
        return {};
    case Field::GroundSize:
        if (!Finite(fields.groundSize)) return Bad(name, "is not three finite numbers");
        return {};
    case Field::Color:
        if (!fields.color) return {};
        for (const double channel : *fields.color) {
            if (!(channel >= 0.0 && channel <= 1.0)) return Bad(name, "has a channel not from 0 to 1");
        }
        return {};
    case Field::Name:
    case Field::Counter:
    case Field::Description:
    case Field::Slots:
    case Field::Stack:
    case Field::Caliber:
    case Field::Container: return {};
    }
    return {};
}

Result<void> InsertElement(ItemFields& fields, const Field field, const std::size_t index, const Json::Value element) {
    return ChangeList(fields, field, [&](auto& list, auto read) -> Result<void> {
        if (index > list.size()) return OutOfList(field);
        auto got = read(element, NameOf(field));
        if (!got) return Base::Err(std::move(got).error());
        list.insert(list.begin() + static_cast<std::ptrdiff_t>(index), std::move(got).value());
        return {};
    });
}

Result<void> RemoveElement(ItemFields& fields, const Field field, const std::size_t index) {
    return ChangeList(fields, field, [&](auto& list, auto) -> Result<void> {
        if (index >= list.size()) return OutOfList(field);
        list.erase(list.begin() + static_cast<std::ptrdiff_t>(index));
        return {};
    });
}

Result<void> MoveElement(ItemFields& fields, const Field field, const std::size_t from, const std::size_t to) {
    return ChangeList(fields, field, [&](auto& list, auto) -> Result<void> {
        if (from >= list.size() || to >= list.size()) return OutOfList(field);
        auto moved = std::move(list[from]);
        list.erase(list.begin() + static_cast<std::ptrdiff_t>(from));
        list.insert(list.begin() + static_cast<std::ptrdiff_t>(to), std::move(moved));
        return {};
    });
}

void WriteField(Json::Writer& writer, const ItemFields& fields, const Field field) {
    switch (field) {
    case Field::Name: writer.String(fields.name); return;
    case Field::Counter: WriteOptionalString(writer, fields.counter); return;
    case Field::Description: WriteOptionalString(writer, fields.description); return;
    case Field::Slots:
        writer.BeginArray();
        for (const std::string& kind : fields.slots) writer.String(kind);
        writer.EndArray();
        return;
    case Field::Weapon: WriteOptionalString(writer, fields.weapon); return;
    case Field::Stack:
        if (fields.stack) {
            writer.Uint(*fields.stack);
        } else {
            writer.Null();
        }
        return;
    case Field::Caliber: WriteOptionalString(writer, fields.caliber); return;
    case Field::Container:
        if (!fields.container) {
            writer.Null();
            return;
        }
        writer.BeginArray();
        for (const ContainerSlot& slot : *fields.container) {
            writer.BeginObject();
            writer.Key("name");
            writer.String(slot.name);
            writer.Key("kind");
            writer.String(slot.kind);
            writer.EndObject();
        }
        writer.EndArray();
        return;
    case Field::GroundSize: WriteTriple(writer, fields.groundSize); return;
    case Field::Color:
        if (fields.color) {
            WriteTriple(writer, *fields.color);
        } else {
            writer.Null();
        }
        return;
    }
}

bool HasField(const ItemFields& fields, const Field field) noexcept {
    switch (field) {
    case Field::Counter: return fields.counter.has_value();
    case Field::Description: return fields.description.has_value();
    case Field::Weapon: return fields.weapon.has_value();
    case Field::Stack: return fields.stack.has_value();
    case Field::Caliber: return fields.caliber.has_value();
    case Field::Container: return fields.container.has_value();
    case Field::Color: return fields.color.has_value();
    case Field::Name:
    case Field::Slots:
    case Field::GroundSize: return true;
    }
    return true;
}

std::string FieldText(const ItemFields& fields, const Field field) {
    std::string text;
    Json::Writer writer(text);
    WriteField(writer, fields, field);
    // Only invalid UTF-8 or a number that is not finite can fail here; it is shown as null.
    if (!writer.Finish()) return "null";
    return text;
}

} // namespace item_editor
