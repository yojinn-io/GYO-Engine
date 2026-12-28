#include "data/FieldTable.hpp"

#include <cmath>
#include <limits>

namespace object_fps_pvp::data {

namespace {

template <typename Value>
[[nodiscard]] bool InRange(const FieldRange& range, const Value value) {
    return (!range.min || value >= static_cast<Value>(*range.min)) && (!range.max || value <= static_cast<Value>(*range.max)) &&
           (!range.above || value > static_cast<Value>(*range.above)) && (!range.nonzero || value != Value{0});
}

// Thrown of a whole number outside its range: what the field says of it, else the range itself.
[[noreturn]] void RefuseWhole(const FieldRange& range, const std::string& refusal, const std::string& at) {
    const auto bound = [](const double value) { return value == kMostUnsigned32 ? std::string("2^32 - 1") : std::to_string(static_cast<std::int64_t>(value)); };
    throw std::runtime_error(at + " " + (!refusal.empty() ? refusal : "is not a whole number from " + bound(*range.min) + " to " + bound(*range.max)));
}

} // namespace

void OnlyFields(const Json::ObjectView& data, const std::vector<std::string_view>& names, const std::string_view what, const std::string& under) {
    try {
        OnlyMembers(data, names, what);
    } catch (const std::runtime_error& failure) {
        std::string unknown;
        for (const auto member : data) {
            if (unknown.empty() && std::find(names.begin(), names.end(), member.key) == names.end()) unknown = member.key;
        }
        throw FieldRefused(under + unknown, failure.what());
    }
}

float ReadFloatField(const FieldRange& range, const std::string& refusal, const Json::Value& value, const std::string& at) {
    if (refusal.empty()) return range.above ? Positive(value, at) : Finite(value, at);
    const float number = Finite(value, at);
    if (!InRange(range, number)) throw std::runtime_error(at + " " + refusal);
    return number;
}

double ReadDoubleField(const FieldRange& range, const std::string& refusal, const Json::Value& value, const std::string& at) {
    const double number = Number(value, at);
    if (!std::isfinite(number) || !InRange(range, number)) throw std::runtime_error(at + " " + refusal);
    return number;
}

std::int64_t ReadIntegerField(const FieldRange& range, const std::string& refusal, const Json::Value& value, const std::string& at) {
    const std::int64_t number = Integer(value, at);
    if (!InRange(range, number)) RefuseWhole(range, refusal, at);
    return number;
}

std::uint32_t ReadUnsignedField(const FieldRange& range, const std::string& refusal, const Json::Value& value, const std::string& at) {
    // A fraction or a negative one is a number out of range, not a kind of its own.
    const auto number = value.AsUint64();
    if (!number || number.value() > std::numeric_limits<std::uint32_t>::max() || !InRange(range, number.value())) RefuseWhole(range, refusal, at);
    return static_cast<std::uint32_t>(number.value());
}

std::uint32_t ReadDecimalField(const FieldRange& range, const int decimals, const std::string& refusal, const Json::Value& value, const std::string& at) {
    const double number = Number(value, at);
    if (!std::isfinite(number) || !InRange(range, number)) throw std::runtime_error(at + " " + refusal);
    double unit = 1.0;
    for (int i = 0; i < decimals; ++i) unit *= 10.0;
    // Asked of the number, as the editor asks it (the data contract, 2): number * unit is off a whole number for many a
    // number of so many decimals (16.1 * 1000), and on one for a number a step beside them.
    const double units = std::round(number * unit);
    if (units / unit != number || units < 0.0 || units > std::numeric_limits<std::uint32_t>::max()) throw std::runtime_error(at + " " + refusal);
    return static_cast<std::uint32_t>(units);
}

std::string ReadTextField(const TextSpec& spec, const Json::Value& value, const std::string& at) {
    std::string text = String(value, at);
    const bool tooLong = spec.maxBytes && text.size() > *spec.maxBytes;
    if (spec.notEmpty && spec.maxBytes && (text.empty() || tooLong)) {
        throw std::runtime_error(at + " is 1 to " + std::to_string(*spec.maxBytes) + " bytes");
    }
    if (tooLong) throw std::runtime_error(at + " is longer than " + std::to_string(*spec.maxBytes) + " bytes");
    if (spec.notEmpty && text.empty()) throw std::runtime_error(at + " is empty");
    return text;
}

std::array<std::uint32_t, 2> ReadSpanField(const FieldRange& range, const std::string& refusal, const Json::Value& value, const std::string& at) {
    const auto pair = value.AsArray();
    if (!pair) throw std::runtime_error(at + " is not an array");
    std::vector<std::uint32_t> ends;
    for (const auto end : pair.value()) ends.push_back(Unsigned32(end, at));
    if (ends.size() != 2) throw std::runtime_error(at + " is not [least, most]");
    if (ends[0] > ends[1]) {
        throw std::runtime_error(at + " [" + std::to_string(ends[0]) + ", " + std::to_string(ends[1]) + "]: the first is more than the second");
    }
    if (!InRange(range, ends[0]) || !InRange(range, ends[1])) throw std::runtime_error(at + " " + refusal);
    return {ends[0], ends[1]};
}

std::string ReadIdField(const std::size_t maxBytes, const Json::Value& value, const std::string& at) {
    std::string id = ReadTextField({.notEmpty = true, .maxBytes = maxBytes}, value, at);
    const auto taken = [](const char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; };
    if (!std::all_of(id.begin(), id.end(), taken)) throw std::runtime_error(at + " '" + id + "' is not only a to z, 0 to 9 and _");
    return id;
}

Math::Vec3 ReadSizeField(const Json::Value& value, const std::string& at) {
    const Math::Vec3 size = Vector3(value, at);
    if (!(size.x > 0.0F && size.y > 0.0F && size.z > 0.0F)) throw std::runtime_error(at + " is not three positive numbers");
    return size;
}

std::size_t ReadChoiceField(const std::vector<FieldChoice>& choices, const Json::Value& value, const std::string& at) {
    const std::string text = String(value, at);
    std::string known;
    for (std::size_t i = 0; i < choices.size(); ++i) {
        if (choices[i].value == text) return i;
        known += (i == 0 ? "'" : " or '") + choices[i].value + "'";
    }
    throw std::runtime_error(at + " is not " + known);
}

void ReadListField(const ListSpec& spec, const Json::Value& value, const std::string& at,
                   const std::function<void(const Json::Value& each, const std::string& eachAt)>& read) {
    const auto list = value.AsArray();
    if (!list) throw std::runtime_error(at + " is not an array");
    const std::size_t count = list.value().Size();
    if ((spec.min && count < *spec.min) || (spec.max && count > *spec.max)) throw std::runtime_error(at + " " + spec.refusal);
    std::vector<std::string> before;
    for (const auto each : list.value()) {
        const std::string eachAt = at + "[" + std::to_string(before.size()) + "]";
        RefusingAt(eachAt, [&] { read(each, eachAt); });
        before.push_back(spec.unique.empty() ? std::string() : String(Member(AsObject(each, eachAt), spec.unique), eachAt));
        const bool again = !spec.unique.empty() && std::find(before.begin(), before.end() - 1, before.back()) != before.end() - 1;
        if (again) throw FieldRefused(eachAt + "." + spec.unique, at + ": two are named '" + before.back() + "'");
    }
}

} // namespace object_fps_pvp::data
