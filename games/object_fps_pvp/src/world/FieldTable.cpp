#include "world/FieldTable.hpp"

#include <cmath>

namespace object_fps_pvp::world {

namespace {

template <typename Value>
[[nodiscard]] bool InRange(const FieldRange& range, const Value value) {
    return (!range.min || value >= static_cast<Value>(*range.min)) && (!range.max || value <= static_cast<Value>(*range.max)) &&
           (!range.above || value > static_cast<Value>(*range.above)) && (!range.nonzero || value != Value{0});
}

} // namespace

void OnlyFields(const Json::ObjectView& data, const std::vector<std::string_view>& names, const std::string_view what, const std::string& under) {
    try {
        data::OnlyMembers(data, names, what);
    } catch (const std::runtime_error& failure) {
        std::string unknown;
        for (const auto member : data) {
            if (unknown.empty() && std::find(names.begin(), names.end(), member.key) == names.end()) unknown = member.key;
        }
        throw FieldRefused(under + unknown, failure.what());
    }
}

float ReadFloatField(const FieldRange& range, const std::string& refusal, const Json::Value& value, const std::string& at) {
    if (refusal.empty()) return range.above ? data::Positive(value, at) : data::Finite(value, at);
    const float number = data::Finite(value, at);
    if (!InRange(range, number)) throw std::runtime_error(refusal);
    return number;
}

double ReadDoubleField(const FieldRange& range, const std::string& refusal, const Json::Value& value, const std::string& at) {
    const double number = data::Number(value, at);
    if (!std::isfinite(number) || !InRange(range, number)) throw std::runtime_error(refusal);
    return number;
}

std::int64_t ReadIntegerField(const FieldRange& range, const std::string& refusal, const Json::Value& value, const std::string& at) {
    const std::int64_t number = data::Integer(value, at);
    if (!InRange(range, number)) throw std::runtime_error(refusal);
    return number;
}

std::uint32_t ReadUnsignedField(const FieldRange& range, const std::string& refusal, const Json::Value& value, const std::string& at) {
    const std::uint32_t number = data::Unsigned32(value, at);
    if (!InRange(range, number)) throw std::runtime_error(refusal);
    return number;
}

std::string ReadTextField(const std::size_t maxBytes, const Json::Value& value, const std::string& at) {
    std::string text = data::String(value, at);
    if (text.size() > maxBytes) throw std::runtime_error(at + " is longer than " + std::to_string(maxBytes) + " bytes");
    return text;
}

std::string ReadIdField(const std::size_t maxBytes, const Json::Value& value, const std::string& at) {
    std::string id = data::String(value, at);
    if (!data::IsLineName(id) || id.size() > maxBytes) {
        throw std::runtime_error(at + " is not 1 to " + std::to_string(maxBytes) + " of a to z, 0 to 9 and _");
    }
    return id;
}

Math::Vec3 ReadSizeField(const Json::Value& value, const std::string& at) {
    const Math::Vec3 size = data::Vector3(value, at);
    if (!(size.x > 0.0F && size.y > 0.0F && size.z > 0.0F)) throw std::runtime_error(at + " is not three positive numbers");
    return size;
}

std::size_t ReadChoiceField(const std::vector<FieldChoice>& choices, const Json::Value& value, const std::string& at) {
    const std::string text = data::String(value, at);
    std::string known;
    for (std::size_t i = 0; i < choices.size(); ++i) {
        if (choices[i].value == text) return i;
        known += (i == 0 ? "'" : " or '") + choices[i].value + "'";
    }
    throw std::runtime_error(at + " is not " + known);
}

} // namespace object_fps_pvp::world
