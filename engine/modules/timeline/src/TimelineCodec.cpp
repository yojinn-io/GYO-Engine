#include "engine/timeline/TimelineCodec.hpp"

#include <array>
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <string>
#include <utility>
#include <variant>

#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"

namespace GYO::Engine::Timeline {
namespace {

using Failure = TimelineFileFailure;
template <class T>
using Read = Base::Result<T, Failure>;

Base::Err<Failure> Broken(std::string message, std::string pointer) {
    return Base::Err(Failure::Make(TimelineFileCode::BadField, std::move(message), std::move(pointer)));
}

std::string Field(const std::string& path, const std::string_view key) { return path + "/" + std::string(key); }
std::string Index(const std::string& path, const std::size_t i) { return path + "/" + std::to_string(i); }

// An object whose keys are all among required and optional, with every
// required one present.
Read<Json::ObjectView> Object(const Json::Value& value, const std::string& path,
                              const std::initializer_list<std::string_view> required,
                              const std::initializer_list<std::string_view> optional) {
    const auto object = value.AsObject();
    if (!object) return Broken("not an object", path);
    for (const Json::Member member : *object) {
        bool known = false;
        for (const std::string_view key : required) known = known || key == member.key;
        for (const std::string_view key : optional) known = known || key == member.key;
        if (!known) return Broken("a field the contract does not have", Field(path, member.key));
    }
    for (const std::string_view key : required) {
        if (!object->Find(key)) return Broken("a required field is missing", Field(path, key));
    }
    return *object;
}

Read<float> Number(const Json::Value& value, const std::string& path) {
    const auto number = value.AsDouble();
    if (!number) return Broken("not a number", path);
    return static_cast<float>(*number);
}

Read<std::string> Text(const Json::Value& value, const std::string& path) {
    const auto text = value.AsString();
    if (!text) return Broken("not a string", path);
    return std::string(*text);
}

Read<bool> Flag(const Json::Value& value, const std::string& path) {
    const auto flag = value.AsBool();
    if (!flag) return Broken("not true or false", path);
    return *flag;
}

Read<Json::ArrayView> Array(const Json::Value& value, const std::string& path) {
    const auto array = value.AsArray();
    if (!array) return Broken("not an array", path);
    return *array;
}

template <std::size_t N>
Read<std::array<float, N>> Numbers(const Json::Value& value, const std::string& path) {
    auto array = Array(value, path);
    if (!array) return Base::Err(std::move(array).error());
    if (array->Size() != N) return Broken("not " + std::to_string(N) + " numbers", path);
    std::array<float, N> out{};
    std::size_t i = 0;
    for (const Json::Value item : *array) {
        auto number = Number(item, Index(path, i));
        if (!number) return Base::Err(std::move(number).error());
        out[i++] = *number;
    }
    return out;
}

// One word of a closed set: the index of the word in words.
template <std::size_t N>
Read<std::size_t> Word(const Json::Value& value, const std::string& path, const std::array<std::string_view, N>& words) {
    const auto text = value.AsString();
    if (!text) return Broken("not a string", path);
    for (std::size_t i = 0; i < N; ++i) {
        if (*text == words[i]) return i;
    }
    return Broken("a word the contract does not have", path);
}

// The words of the enums, in their order (value - 1).
constexpr std::array<std::string_view, 2> kWraps{"clamp", "loop"};
constexpr std::array<std::string_view, 6> kTypes{"float", "vec3", "quat", "color", "bool", "string"};
constexpr std::array<std::string_view, 3> kInterps{"step", "linear", "smooth"};

Read<float> ReadValue(const Json::Value& value, const std::string& path, float*) { return Number(value, path); }
Read<Math::Vec3> ReadValue(const Json::Value& value, const std::string& path, Math::Vec3*) {
    auto n = Numbers<3>(value, path);
    if (!n) return Base::Err(std::move(n).error());
    return Math::Vec3{(*n)[0], (*n)[1], (*n)[2]};
}
Read<Math::Quaternion> ReadValue(const Json::Value& value, const std::string& path, Math::Quaternion*) {
    auto n = Numbers<4>(value, path);
    if (!n) return Base::Err(std::move(n).error());
    return Math::Quaternion{(*n)[0], (*n)[1], (*n)[2], (*n)[3]};
}
Read<Color> ReadValue(const Json::Value& value, const std::string& path, Color*) {
    auto n = Numbers<4>(value, path);
    if (!n) return Base::Err(std::move(n).error());
    return Color{(*n)[0], (*n)[1], (*n)[2], (*n)[3]};
}
Read<bool> ReadValue(const Json::Value& value, const std::string& path, bool*) { return Flag(value, path); }
Read<std::string> ReadValue(const Json::Value& value, const std::string& path, std::string*) { return Text(value, path); }

// A key without "interp": Step for Bool and String (the only one they take),
// Linear for the others.
template <class T>
constexpr Interp DefaultInterp() noexcept {
    return std::is_same_v<T, bool> || std::is_same_v<T, std::string> ? Interp::Step : Interp::Linear;
}

template <class T>
Read<CurveValues> ReadKeys(const Json::ArrayView keys, const std::string& path) {
    CurveKeys<T> out;
    std::size_t i = 0;
    for (const Json::Value item : keys) {
        const std::string at = Index(path, i++);
        auto object = Object(item, at, {"t", "value"}, {"interp"});
        if (!object) return Base::Err(std::move(object).error());
        auto t = Number(*object->Find("t"), Field(at, "t"));
        if (!t) return Base::Err(std::move(t).error());
        auto value = ReadValue(*object->Find("value"), Field(at, "value"), static_cast<T*>(nullptr));
        if (!value) return Base::Err(std::move(value).error());
        Interp interp = DefaultInterp<T>();
        if (const auto word = object->Find("interp")) {
            auto index = Word(*word, Field(at, "interp"), kInterps);
            if (!index) return Base::Err(std::move(index).error());
            interp = static_cast<Interp>(*index + 1);
        }
        out.times.push_back(*t);
        out.values.push_back(std::move(value).value());
        out.interps.push_back(interp);
    }
    return CurveValues{std::move(out)};
}

Read<CurveValues> ReadCurve(const ValueType type, const Json::ArrayView keys, const std::string& path) {
    switch (type) {
    case ValueType::Float: return ReadKeys<float>(keys, path);
    case ValueType::Vec3: return ReadKeys<Math::Vec3>(keys, path);
    case ValueType::Quat: return ReadKeys<Math::Quaternion>(keys, path);
    case ValueType::Color: return ReadKeys<Color>(keys, path);
    case ValueType::Bool: return ReadKeys<bool>(keys, path);
    case ValueType::String: return ReadKeys<std::string>(keys, path);
    }
    return Broken("a word the contract does not have", path);
}

Read<Segments> ReadSegments(const Json::ArrayView segments, const std::string& path) {
    Segments out;
    std::size_t i = 0;
    for (const Json::Value item : segments) {
        const std::string at = Index(path, i++);
        auto object = Object(item, at, {"start", "end", "asset"}, {"clip", "offset", "speed", "payload"});
        if (!object) return Base::Err(std::move(object).error());
        Segment segment;
        auto start = Number(*object->Find("start"), Field(at, "start"));
        if (!start) return Base::Err(std::move(start).error());
        auto end = Number(*object->Find("end"), Field(at, "end"));
        if (!end) return Base::Err(std::move(end).error());
        auto asset = Text(*object->Find("asset"), Field(at, "asset"));
        if (!asset) return Base::Err(std::move(asset).error());
        segment.start = *start;
        segment.end = *end;
        segment.asset = std::move(asset).value();
        if (const auto clip = object->Find("clip")) {
            auto text = Text(*clip, Field(at, "clip"));
            if (!text) return Base::Err(std::move(text).error());
            segment.clip = std::move(text).value();
        }
        if (const auto offset = object->Find("offset")) {
            auto number = Number(*offset, Field(at, "offset"));
            if (!number) return Base::Err(std::move(number).error());
            segment.offset = *number;
        }
        if (const auto speed = object->Find("speed")) {
            auto number = Number(*speed, Field(at, "speed"));
            if (!number) return Base::Err(std::move(number).error());
            segment.speed = *number;
        }
        if (const auto payload = object->Find("payload")) {
            auto text = Text(*payload, Field(at, "payload"));
            if (!text) return Base::Err(std::move(text).error());
            segment.payload = std::move(text).value();
        }
        out.push_back(std::move(segment));
    }
    return out;
}

// A track is a curve ("type" and "keys") or segments ("segments"), never both.
Read<Track> ReadTrack(const Json::Value& value, const std::string& path) {
    const auto object = value.AsObject();
    if (!object) return Broken("not an object", path);
    const bool curve = object->Find("keys").has_value();
    auto fields = curve ? Object(value, path, {"kind", "binding", "type", "keys"}, {})
                        : Object(value, path, {"kind", "binding", "segments"}, {});
    if (!fields) return Base::Err(std::move(fields).error());
    Track track;
    auto kind = Text(*fields->Find("kind"), Field(path, "kind"));
    if (!kind) return Base::Err(std::move(kind).error());
    auto binding = Text(*fields->Find("binding"), Field(path, "binding"));
    if (!binding) return Base::Err(std::move(binding).error());
    track.kind = std::move(kind).value();
    track.binding = std::move(binding).value();
    if (curve) {
        auto type = Word(*fields->Find("type"), Field(path, "type"), kTypes);
        if (!type) return Base::Err(std::move(type).error());
        auto keys = Array(*fields->Find("keys"), Field(path, "keys"));
        if (!keys) return Base::Err(std::move(keys).error());
        auto read = ReadCurve(static_cast<ValueType>(*type + 1), *keys, Field(path, "keys"));
        if (!read) return Base::Err(std::move(read).error());
        track.body = std::move(read).value();
    } else {
        auto segments = Array(*fields->Find("segments"), Field(path, "segments"));
        if (!segments) return Base::Err(std::move(segments).error());
        auto read = ReadSegments(*segments, Field(path, "segments"));
        if (!read) return Base::Err(std::move(read).error());
        track.body = std::move(read).value();
    }
    return track;
}

Read<Marker> ReadMarker(const Json::Value& value, const std::string& path) {
    auto object = Object(value, path, {"t", "name"}, {"payload", "on_skip"});
    if (!object) return Base::Err(std::move(object).error());
    Marker marker;
    auto t = Number(*object->Find("t"), Field(path, "t"));
    if (!t) return Base::Err(std::move(t).error());
    auto name = Text(*object->Find("name"), Field(path, "name"));
    if (!name) return Base::Err(std::move(name).error());
    marker.time = *t;
    marker.name = std::move(name).value();
    if (const auto payload = object->Find("payload")) {
        auto text = Text(*payload, Field(path, "payload"));
        if (!text) return Base::Err(std::move(text).error());
        marker.payload = std::move(text).value();
    }
    if (const auto onSkip = object->Find("on_skip")) {
        auto flag = Flag(*onSkip, Field(path, "on_skip"));
        if (!flag) return Base::Err(std::move(flag).error());
        marker.onSkip = *flag;
    }
    return marker;
}

void WriteNumbers(Json::Writer& writer, const std::initializer_list<float> numbers) {
    writer.BeginArray();
    for (const float n : numbers) writer.Double(n);
    writer.EndArray();
}

void WriteValue(Json::Writer& writer, const float v) { writer.Double(v); }
void WriteValue(Json::Writer& writer, const Math::Vec3 v) { WriteNumbers(writer, {v.x, v.y, v.z}); }
void WriteValue(Json::Writer& writer, const Math::Quaternion q) { WriteNumbers(writer, {q.x, q.y, q.z, q.w}); }
void WriteValue(Json::Writer& writer, const Color c) { WriteNumbers(writer, {c.x, c.y, c.z, c.w}); }
void WriteValue(Json::Writer& writer, const bool v) { writer.Bool(v); }
void WriteValue(Json::Writer& writer, const std::string& v) { writer.String(v); }

template <class T>
void WriteKeys(Json::Writer& writer, const CurveKeys<T>& keys) {
    writer.BeginArray();
    for (std::size_t i = 0; i < keys.times.size(); ++i) {
        writer.BeginObject();
        writer.Key("t");
        writer.Double(keys.times[i]);
        writer.Key("value");
        WriteValue(writer, keys.values[i]);
        writer.Key("interp");
        writer.String(kInterps[static_cast<std::size_t>(keys.interps[i]) - 1]);
        writer.EndObject();
    }
    writer.EndArray();
}

} // namespace

Base::Result<Timeline, TimelineFileFailure> ParseTimeline(const std::string_view utf8Json) {
    auto parsed = Json::Parse(utf8Json);
    if (!parsed) {
        return Base::Err(Failure::Make(TimelineFileCode::BadJson, "the text is not JSON", parsed.error().message));
    }
    const Json::Value root = parsed->Root();
    auto object = Object(root, "", {"schema", "version", "duration", "tracks"}, {"wrap", "markers"});
    if (!object) return Base::Err(std::move(object).error());
    const auto schema = object->Find("schema")->AsString();
    const Json::Value versionValue = *object->Find("version");
    const auto version = versionValue.AsInt64();
    const bool schemaMismatch = !schema || *schema != kSchema;
    if (schemaMismatch || !versionValue.IsIntegerLiteral() || !version || *version != kVersion) {
        return Base::Err(Failure::Make(TimelineFileCode::BadVersion,
                                       "not a " + std::string(kSchema) + " document of version " +
                                           std::to_string(kVersion),
                                       schemaMismatch ? "/schema" : "/version"));
    }
    TimelineData data;
    auto duration = Number(*object->Find("duration"), "/duration");
    if (!duration) return Base::Err(std::move(duration).error());
    data.duration = *duration;
    if (const auto wrap = object->Find("wrap")) {
        auto index = Word(*wrap, "/wrap", kWraps);
        if (!index) return Base::Err(std::move(index).error());
        data.wrap = static_cast<Wrap>(*index + 1);
    }
    auto tracks = Array(*object->Find("tracks"), "/tracks");
    if (!tracks) return Base::Err(std::move(tracks).error());
    std::size_t i = 0;
    for (const Json::Value item : *tracks) {
        auto track = ReadTrack(item, Index("/tracks", i++));
        if (!track) return Base::Err(std::move(track).error());
        data.tracks.push_back(std::move(track).value());
    }
    if (const auto markersValue = object->Find("markers")) {
        auto markers = Array(*markersValue, "/markers");
        if (!markers) return Base::Err(std::move(markers).error());
        i = 0;
        for (const Json::Value item : *markers) {
            auto marker = ReadMarker(item, Index("/markers", i++));
            if (!marker) return Base::Err(std::move(marker).error());
            data.markers.push_back(std::move(marker).value());
        }
    }
    auto made = Timeline::Make(std::move(data));
    if (!made) {
        return Base::Err(Failure::Make(TimelineFileCode::BadTimeline, made.error().message,
                                       Base::CauseDetail(made.error())));
    }
    return std::move(made).value();
}

Base::Result<std::string, TimelineFileFailure> SerializeTimeline(const Timeline& timeline) {
    const TimelineData& data = timeline.Data();
    std::string out;
    Json::Writer writer(out, Json::Layout{2, Json::IndentCharacter::Space});
    writer.BeginObject();
    writer.Key("schema");
    writer.String(kSchema);
    writer.Key("version");
    writer.Int(kVersion);
    writer.Key("duration");
    writer.Double(data.duration);
    writer.Key("wrap");
    writer.String(kWraps[static_cast<std::size_t>(data.wrap) - 1]);
    writer.Key("tracks");
    writer.BeginArray();
    for (const Track& track : data.tracks) {
        writer.BeginObject();
        writer.Key("kind");
        writer.String(track.kind);
        writer.Key("binding");
        writer.String(track.binding);
        if (const auto* curve = std::get_if<CurveValues>(&track.body)) {
            writer.Key("type");
            writer.String(kTypes[curve->index()]);
            writer.Key("keys");
            std::visit([&writer](const auto& keys) { WriteKeys(writer, keys); }, *curve);
        } else {
            writer.Key("segments");
            writer.BeginArray();
            for (const Segment& segment : std::get<Segments>(track.body)) {
                writer.BeginObject();
                writer.Key("start");
                writer.Double(segment.start);
                writer.Key("end");
                writer.Double(segment.end);
                writer.Key("asset");
                writer.String(segment.asset);
                writer.Key("clip");
                writer.String(segment.clip);
                writer.Key("offset");
                writer.Double(segment.offset);
                writer.Key("speed");
                writer.Double(segment.speed);
                writer.Key("payload");
                writer.String(segment.payload);
                writer.EndObject();
            }
            writer.EndArray();
        }
        writer.EndObject();
    }
    writer.EndArray();
    writer.Key("markers");
    writer.BeginArray();
    for (const Marker& marker : data.markers) {
        writer.BeginObject();
        writer.Key("t");
        writer.Double(marker.time);
        writer.Key("name");
        writer.String(marker.name);
        writer.Key("payload");
        writer.String(marker.payload);
        writer.Key("on_skip");
        writer.Bool(marker.onSkip);
        writer.EndObject();
    }
    writer.EndArray();
    writer.EndObject();
    // Validate leaves no non-finite number; text that is not UTF-8 remains.
    if (auto finished = writer.Finish(); !finished) {
        return Base::Err(Failure::Make(TimelineFileCode::BadField, "a text field is not valid UTF-8",
                                       finished.error().message));
    }
    out.push_back('\n');
    return out;
}

} // namespace GYO::Engine::Timeline
