#include "data/JsonFields.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace object_fps_pvp::data {

namespace Json = GYO::Engine::Json;

namespace {

[[noreturn]] void Fail(const std::string_view what, const Json::JsonError& error) {
    std::string message{what};
    message += ": ";
    message += error.message;
    if (!error.detail.empty()) {
        message += " (";
        message += error.detail;
        message += ')';
    }
    throw std::runtime_error(message);
}

} // namespace

Json::Document ParseDocument(const std::string_view text) {
    auto document = Json::Parse(text);
    if (!document) Fail("not JSON", document.error());
    return std::move(document).value();
}

Json::ObjectView AsObject(const Json::Value& value, const std::string_view what) {
    const auto object = value.AsObject();
    if (!object) Fail(what, object.error());
    return object.value();
}

Json::Value Member(const Json::ObjectView& object, const std::string_view key) {
    const auto value = object.Find(key);
    if (!value) throw std::runtime_error("missing member " + std::string{key});
    return *value;
}

bool HasMember(const Json::ObjectView& object, const std::string_view key) {
    return object.Find(key).has_value();
}

double Number(const Json::Value& value, const std::string_view what) {
    const auto number = value.AsDouble();
    if (!number) Fail(what, number.error());
    return number.value();
}

std::int64_t Integer(const Json::Value& value, const std::string_view what) {
    const auto number = value.AsInt64();
    if (!number) Fail(what, number.error());
    return number.value();
}

std::uint64_t Unsigned(const Json::Value& value, const std::string_view what) {
    const auto number = value.AsUint64();
    if (!number) Fail(what, number.error());
    return number.value();
}

std::uint32_t Unsigned32(const Json::Value& value, const std::string_view what) {
    const std::uint64_t number = Unsigned(value, what);
    if (number > std::numeric_limits<std::uint32_t>::max()) throw std::runtime_error(std::string{what} + " is too large");
    return static_cast<std::uint32_t>(number);
}

std::string String(const Json::Value& value, const std::string_view what) {
    const auto text = value.AsString();
    if (!text) Fail(what, text.error());
    return std::string{text.value()};
}

bool Boolean(const Json::Value& value, const std::string_view what) {
    const auto flag = value.AsBool();
    if (!flag) Fail(what, flag.error());
    return flag.value();
}

float Finite(const Json::Value& value, const std::string_view what) {
    const auto number = static_cast<float>(Number(value, what));
    if (!std::isfinite(number)) throw std::runtime_error(std::string{what} + " is not finite");
    return number;
}

GYO::Engine::Math::Vec3 Vector3(const Json::Value& value, const std::string_view what) {
    const auto array = value.AsArray();
    if (!array || array.value().Size() != 3) throw std::runtime_error(std::string{what} + " is three numbers");
    float v[3]{};
    std::size_t i = 0;
    for (const auto item : array.value()) v[i++] = Finite(item, what);
    return {v[0], v[1], v[2]};
}

GYO::Engine::Math::Vec3 Color(const Json::Value& value, const std::string_view what) {
    const GYO::Engine::Math::Vec3 color = Vector3(value, what);
    for (const float channel : {color.x, color.y, color.z}) {
        if (channel < 0.0F || channel > 1.0F) throw std::runtime_error("a " + std::string{what} + " channel is not 0 to 1");
    }
    return color;
}

void OnlyMembers(const Json::ObjectView& object, const std::initializer_list<std::string_view> names, const std::string_view what) {
    OnlyMembers(object, std::span<const std::string_view>(names.begin(), names.size()), what);
}

void OnlyMembers(const Json::ObjectView& object, const std::span<const std::string_view> names, const std::string_view what) {
    for (const auto member : object) {
        bool known = false;
        for (const std::string_view name : names) known = known || member.key == name;
        if (!known) throw std::runtime_error(std::string{what} + " takes no '" + std::string(member.key) + "'");
    }
}

float Positive(const Json::Value& value, const std::string_view what) {
    const auto number = static_cast<float>(Number(value, what));
    if (!std::isfinite(number) || number <= 0) throw std::runtime_error(std::string{what} + " is not a finite positive number");
    return number;
}

float NonNegative(const Json::Value& value, const std::string_view what) {
    const float number = Finite(value, what);
    if (number < 0) throw std::runtime_error(std::string{what} + " is below 0");
    return number;
}

double PositiveSeconds(const Json::Value& value, const std::string_view what) {
    const double seconds = Number(value, what);
    if (!std::isfinite(seconds) || !(seconds > 0)) throw std::runtime_error(std::string{what} + " is not a finite positive number");
    return seconds;
}

std::uint32_t MilliPoints(const Json::Value& value, const std::string_view what) {
    const double milli = Number(value, what) * 1000.0;
    if (!std::isfinite(milli) || milli < 0 || milli > 4'294'967'295.0 || milli != std::floor(milli)) {
        throw std::runtime_error(std::string{what} + " is not a whole number of milli-points from 0 to 2^32 - 1");
    }
    return static_cast<std::uint32_t>(milli);
}

float Share(const Json::Value& value, const std::string_view what) {
    const double number = Number(value, what);
    if (!(number >= 0.0 && number <= 1.0)) throw std::runtime_error(std::string{what} + " is not from 0 to 1");
    return static_cast<float>(number);
}

float PositiveOr(const Json::ObjectView& object, const std::string_view key, const float fallback) {
    return HasMember(object, key) ? Positive(Member(object, key), key) : fallback;
}

std::string ContentPath(const Json::Value& value, const std::string_view what) {
    std::string path = String(value, what);
    std::size_t start = 0;
    while (true) {
        const std::size_t end = path.find('/', start);
        const std::string_view part = std::string_view(path).substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (part.empty() || part == "." || part == ".." || part.find_first_of("\\:") != std::string_view::npos) {
            throw std::runtime_error(std::string{what} + " is not a path inside the content: " + path);
        }
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return path;
}

std::string PlainFileName(const Json::Value& value, const std::string_view what) {
    std::string name = String(value, what);
    if (name.empty() || name == "." || name == ".." || name.find_first_of("/\\:") != std::string::npos) {
        throw std::runtime_error(std::string{what} + " is not a plain file name: " + name);
    }
    return name;
}

bool IsLineName(const std::string_view name) noexcept {
    return !name.empty() && std::all_of(name.begin(), name.end(), [](const char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
    });
}

std::vector<std::string> ParseFileList(const std::string_view text, const std::string_view member, const std::string_view noun,
                                       const std::string_view entry, const EmptyList empty) {
    const auto document = ParseDocument(text);
    const auto json = AsObject(document.Root(), "the " + std::string{noun} + " list");
    if (Integer(Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
    const auto files = Member(json, member).AsArray();
    if (!files) throw std::runtime_error(std::string{member} + " is not an array");
    std::vector<std::string> names;
    for (const auto item : files.value()) names.push_back(PlainFileName(item, entry));
    if (names.empty() && empty == EmptyList::Refused) throw std::runtime_error("the list names no " + std::string{noun});
    return names;
}

} // namespace object_fps_pvp::data
