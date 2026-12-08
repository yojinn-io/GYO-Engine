#include "engine/animation/ProfileDocument.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <limits>
#include <string>
#include <utility>

#include "engine/json/Document.hpp"

namespace GYO::Engine::Animation {
namespace {

using Failure = ProfileFileFailure;
template <class T>
using Read = Base::Result<T, Failure>;

Base::Err<Failure> Broken(std::string message, std::string pointer) {
    return Base::Err(Failure::Make(ProfileFileCode::BadField, std::move(message), std::move(pointer)));
}

std::string Field(const std::string& path, const std::string_view key) { return path + "/" + std::string(key); }
std::string Index(const std::string& path, const std::size_t i) { return path + "/" + std::to_string(i); }

// An object whose keys are all among required and optional, with every required one present.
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
    if (!(std::abs(*number) <= std::numeric_limits<float>::max())) return Broken("a number past the range of a float", path);
    return static_cast<float>(*number);
}

Read<std::string> Name(const Json::Value& value, const std::string& path) {
    const auto text = value.AsString();
    if (!text) return Broken("not a string", path);
    if (text->empty()) return Broken("an empty name", path);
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

Read<std::vector<std::string>> Names(const Json::Value& value, const std::string& path) {
    auto array = Array(value, path);
    if (!array) return Base::Err(std::move(array).error());
    std::vector<std::string> out;
    std::size_t i = 0;
    for (const Json::Value item : *array) {
        auto name = Name(item, Index(path, i++));
        if (!name) return Base::Err(std::move(name).error());
        out.push_back(std::move(name).value());
    }
    return out;
}

template <class E>
struct WordOf final {
    std::string_view word;
    E value;
};

// One word of a closed set: the value the table pairs with it.
template <class E, std::size_t N>
Read<E> Word(const Json::Value& value, const std::string& path, const std::array<WordOf<E>, N>& table) {
    const auto text = value.AsString();
    if (!text) return Broken("not a string", path);
    for (const WordOf<E>& entry : table) {
        if (*text == entry.word) return entry.value;
    }
    return Broken("a word the contract does not have", path);
}

constexpr std::array<WordOf<Blend>, 2> kBlends{{{"override", Blend::Override}, {"additive", Blend::Additive}}};
constexpr std::array<WordOf<Math::TimeWrap>, 2> kWraps{{{"clamp", Math::TimeWrap::Clamp}, {"loop", Math::TimeWrap::Loop}}};
constexpr std::array<WordOf<TimeMode>, 4> kModes{{{"seconds", TimeMode::Seconds},
                                                  {"phase", TimeMode::Phase},
                                                  {"progress", TimeMode::Progress},
                                                  {"still", TimeMode::Still}}};

Read<Blend> ReadBlend(const Json::Value& value, const std::string& path) { return Word(value, path, kBlends); }

Read<ClipName> ReadClip(const Json::Value& value, const std::string& path) {
    auto object = Object(value, path, {"library", "clip"}, {});
    if (!object) return Base::Err(std::move(object).error());
    auto library = Name(*object->Find("library"), Field(path, "library"));
    if (!library) return Base::Err(std::move(library).error());
    auto clip = Name(*object->Find("clip"), Field(path, "clip"));
    if (!clip) return Base::Err(std::move(clip).error());
    return ClipName{std::move(library).value(), std::move(clip).value()};
}

Read<TimeSpec> ReadTime(const Json::Value& value, const std::string& path) {
    const auto object = value.AsObject();
    if (!object) return Broken("not an object", path);
    const auto modeValue = object->Find("mode");
    if (!modeValue) return Broken("a required field is missing", Field(path, "mode"));
    auto mode = Word(*modeValue, Field(path, "mode"), kModes);
    if (!mode) return Base::Err(std::move(mode).error());
    TimeSpec time;
    time.mode = *mode;
    switch (time.mode) {
    case TimeMode::Seconds: {
        auto fields = Object(value, path, {"mode", "clock", "wrap"}, {});
        if (!fields) return Base::Err(std::move(fields).error());
        auto wrap = Word(*fields->Find("wrap"), Field(path, "wrap"), kWraps);
        if (!wrap) return Base::Err(std::move(wrap).error());
        time.wrap = *wrap;
        break;
    }
    case TimeMode::Phase:
    case TimeMode::Progress: {
        auto fields = Object(value, path, {"mode", "clock"}, {});
        if (!fields) return Base::Err(std::move(fields).error());
        break;
    }
    case TimeMode::Still: {
        auto fields = Object(value, path, {"mode", "at"}, {});
        if (!fields) return Base::Err(std::move(fields).error());
        auto at = Number(*fields->Find("at"), Field(path, "at"));
        if (!at) return Base::Err(std::move(at).error());
        time.at = *at;
        return time;
    }
    }
    auto clock = Name(*object->Find("clock"), Field(path, "clock"));
    if (!clock) return Base::Err(std::move(clock).error());
    time.clock = std::move(clock).value();
    return time;
}

Read<SourceSpec> ReadSource(const Json::Value& value, const std::string& path) {
    auto object = Object(value, path, {"time"}, {"clip", "variants", "blend1d"});
    if (!object) return Base::Err(std::move(object).error());
    const auto clip = object->Find("clip");
    const auto variants = object->Find("variants");
    const auto blend = object->Find("blend1d");
    if (int{clip.has_value()} + int{variants.has_value()} + int{blend.has_value()} != 1) {
        return Broken("not exactly one of clip, variants, blend1d", path);
    }
    SourceSpec source;
    if (clip) {
        source.kind = SourceKind::Clip;
        auto one = ReadClip(*clip, Field(path, "clip"));
        if (!one) return Base::Err(std::move(one).error());
        source.clips.push_back(std::move(one).value());
    } else if (variants) {
        source.kind = SourceKind::Variants;
        const std::string at = Field(path, "variants");
        auto fields = Object(*variants, at, {"by", "clips"}, {});
        if (!fields) return Base::Err(std::move(fields).error());
        auto by = Name(*fields->Find("by"), Field(at, "by"));
        if (!by) return Base::Err(std::move(by).error());
        source.variant = std::move(by).value();
        auto clips = Array(*fields->Find("clips"), Field(at, "clips"));
        if (!clips) return Base::Err(std::move(clips).error());
        if (clips->Size() == 0) return Broken("no clip", Field(at, "clips"));
        std::size_t i = 0;
        for (const Json::Value item : *clips) {
            auto one = ReadClip(item, Index(Field(at, "clips"), i++));
            if (!one) return Base::Err(std::move(one).error());
            source.clips.push_back(std::move(one).value());
        }
    } else {
        source.kind = SourceKind::Blend1D;
        const std::string at = Field(path, "blend1d");
        auto fields = Object(*blend, at, {"param", "points"}, {});
        if (!fields) return Base::Err(std::move(fields).error());
        auto param = Name(*fields->Find("param"), Field(at, "param"));
        if (!param) return Base::Err(std::move(param).error());
        source.param = std::move(param).value();
        auto points = Array(*fields->Find("points"), Field(at, "points"));
        if (!points) return Base::Err(std::move(points).error());
        std::size_t i = 0;
        for (const Json::Value item : *points) {
            const std::string point = Index(Field(at, "points"), i++);
            auto pointFields = Object(item, point, {"at", "clip"}, {});
            if (!pointFields) return Base::Err(std::move(pointFields).error());
            auto position = Number(*pointFields->Find("at"), Field(point, "at"));
            if (!position) return Base::Err(std::move(position).error());
            auto one = ReadClip(*pointFields->Find("clip"), Field(point, "clip"));
            if (!one) return Base::Err(std::move(one).error());
            source.points.push_back({*position, std::move(one).value()});
        }
    }
    auto time = ReadTime(*object->Find("time"), Field(path, "time"));
    if (!time) return Base::Err(std::move(time).error());
    source.time = std::move(time).value();
    return source;
}

Read<ReferenceSpec> ReadReference(const Json::Value& value, const std::string& path) {
    if (const auto word = value.AsString()) {
        if (*word != "baked") return Broken("a word the contract does not have", path);
        return ReferenceSpec{ReferenceKind::Baked, 0.0F, {}};
    }
    auto object = Object(value, path, {}, {"same_clip_at", "clip_at"});
    if (!object) return Base::Err(std::move(object).error());
    const auto same = object->Find("same_clip_at");
    const auto other = object->Find("clip_at");
    if (same.has_value() == other.has_value()) return Broken("not exactly one of same_clip_at, clip_at", path);
    if (same) {
        auto at = Number(*same, Field(path, "same_clip_at"));
        if (!at) return Base::Err(std::move(at).error());
        return ReferenceSpec{ReferenceKind::SameClipAt, *at, {}};
    }
    const std::string at = Field(path, "clip_at");
    auto fields = Object(*other, at, {"library", "clip", "at"}, {});
    if (!fields) return Base::Err(std::move(fields).error());
    auto library = Name(*fields->Find("library"), Field(at, "library"));
    if (!library) return Base::Err(std::move(library).error());
    auto clip = Name(*fields->Find("clip"), Field(at, "clip"));
    if (!clip) return Base::Err(std::move(clip).error());
    auto time = Number(*fields->Find("at"), Field(at, "at"));
    if (!time) return Base::Err(std::move(time).error());
    return ReferenceSpec{ReferenceKind::ClipAt, *time, {std::move(library).value(), std::move(clip).value()}};
}

Read<RuleSpec> ReadRule(const Json::Value& value, const std::string& path) {
    auto object = Object(value, path, {"id", "layer", "source"},
                         {"when", "priority", "mask", "blend", "reference", "fade_seconds", "suppresses"});
    if (!object) return Base::Err(std::move(object).error());
    RuleSpec rule;
    auto id = Name(*object->Find("id"), Field(path, "id"));
    if (!id) return Base::Err(std::move(id).error());
    rule.id = std::move(id).value();
    auto layer = Name(*object->Find("layer"), Field(path, "layer"));
    if (!layer) return Base::Err(std::move(layer).error());
    rule.layer = std::move(layer).value();
    if (const auto when = object->Find("when")) {
        const std::string at = Field(path, "when");
        const auto conditions = when->AsObject();
        if (!conditions) return Broken("not an object", at);
        for (const Json::Member member : *conditions) {
            const std::string key = Field(at, member.key);
            if (member.key.empty()) return Broken("an empty name", key);
            std::vector<std::string> values;
            if (member.value.AsString()) {
                auto one = Name(member.value, key);
                if (!one) return Base::Err(std::move(one).error());
                values.push_back(std::move(one).value());
            } else {
                auto many = Names(member.value, key);
                if (!many) return Base::Err(std::move(many).error());
                if (many->empty()) return Broken("no value", key);
                values = std::move(many).value();
            }
            rule.when.emplace_back(std::string(member.key), std::move(values));
        }
    }
    if (const auto priority = object->Find("priority")) {
        const auto whole = priority->AsInt64();
        if (!priority->IsIntegerLiteral() || !whole || *whole < std::numeric_limits<std::int32_t>::min() ||
            *whole > std::numeric_limits<std::int32_t>::max()) {
            return Broken("not a whole number of 32 bits", Field(path, "priority"));
        }
        rule.priority = static_cast<std::int32_t>(*whole);
    }
    auto source = ReadSource(*object->Find("source"), Field(path, "source"));
    if (!source) return Base::Err(std::move(source).error());
    rule.source = std::move(source).value();
    if (const auto mask = object->Find("mask")) {
        auto name = Name(*mask, Field(path, "mask"));
        if (!name) return Base::Err(std::move(name).error());
        rule.mask = std::move(name).value();
    }
    if (const auto blend = object->Find("blend")) {
        auto read = ReadBlend(*blend, Field(path, "blend"));
        if (!read) return Base::Err(std::move(read).error());
        rule.blend = *read;
    }
    if (const auto reference = object->Find("reference")) {
        auto read = ReadReference(*reference, Field(path, "reference"));
        if (!read) return Base::Err(std::move(read).error());
        rule.reference = std::move(read).value();
    }
    if (const auto fade = object->Find("fade_seconds")) {
        auto seconds = Number(*fade, Field(path, "fade_seconds"));
        if (!seconds) return Base::Err(std::move(seconds).error());
        rule.fadeSeconds = *seconds;
    }
    if (const auto suppresses = object->Find("suppresses")) {
        const std::string at = Field(path, "suppresses");
        if (const auto word = suppresses->AsString()) {
            if (*word != "*") return Broken("not \"*\" or an array of layer names", at);
            rule.suppressesAll = true;
        } else {
            auto names = Names(*suppresses, at);
            if (!names) return Base::Err(std::move(names).error());
            rule.suppresses = std::move(names).value();
        }
    }
    return rule;
}

Read<std::vector<RuleSpec>> ReadRules(const Json::Value& value, const std::string& path) {
    auto array = Array(value, path);
    if (!array) return Base::Err(std::move(array).error());
    std::vector<RuleSpec> rules;
    std::size_t i = 0;
    for (const Json::Value item : *array) {
        auto rule = ReadRule(item, Index(path, i++));
        if (!rule) return Base::Err(std::move(rule).error());
        rules.push_back(std::move(rule).value());
    }
    return rules;
}

Read<LayerSpec> ReadLayer(const Json::Value& value, const std::string& path) {
    auto object = Object(value, path, {"name"}, {"mask", "blend", "weight", "fade_seconds", "required"});
    if (!object) return Base::Err(std::move(object).error());
    LayerSpec layer;
    auto name = Name(*object->Find("name"), Field(path, "name"));
    if (!name) return Base::Err(std::move(name).error());
    layer.name = std::move(name).value();
    if (const auto mask = object->Find("mask")) {
        auto read = Name(*mask, Field(path, "mask"));
        if (!read) return Base::Err(std::move(read).error());
        layer.mask = std::move(read).value();
    }
    if (const auto blend = object->Find("blend")) {
        auto read = ReadBlend(*blend, Field(path, "blend"));
        if (!read) return Base::Err(std::move(read).error());
        layer.blend = *read;
    }
    if (const auto weight = object->Find("weight")) {
        const std::string at = Field(path, "weight");
        if (weight->AsObject()) {
            auto fields = Object(*weight, at, {"param"}, {});
            if (!fields) return Base::Err(std::move(fields).error());
            auto param = Name(*fields->Find("param"), Field(at, "param"));
            if (!param) return Base::Err(std::move(param).error());
            layer.weightParam = std::move(param).value();
        } else {
            auto number = Number(*weight, at);
            if (!number) return Broken("not a number or {\"param\": name}", at);
            layer.weight = *number;
        }
    }
    if (const auto fade = object->Find("fade_seconds")) {
        auto seconds = Number(*fade, Field(path, "fade_seconds"));
        if (!seconds) return Base::Err(std::move(seconds).error());
        layer.fadeSeconds = *seconds;
    }
    if (const auto required = object->Find("required")) {
        auto flag = Flag(*required, Field(path, "required"));
        if (!flag) return Base::Err(std::move(flag).error());
        layer.required = *flag;
    }
    return layer;
}

Read<DimensionSpec> ReadDimension(const Json::Value& value, const std::string& path) {
    auto object = Object(value, path, {"name", "values"}, {"open"});
    if (!object) return Base::Err(std::move(object).error());
    DimensionSpec dimension;
    auto name = Name(*object->Find("name"), Field(path, "name"));
    if (!name) return Base::Err(std::move(name).error());
    dimension.name = std::move(name).value();
    auto values = Names(*object->Find("values"), Field(path, "values"));
    if (!values) return Base::Err(std::move(values).error());
    if (values->empty()) return Broken("no value", Field(path, "values"));
    dimension.values = std::move(values).value();
    if (const auto open = object->Find("open")) {
        auto flag = Flag(*open, Field(path, "open"));
        if (!flag) return Base::Err(std::move(flag).error());
        dimension.open = *flag;
    }
    return dimension;
}

// The document's top object after its schema and version are checked.
Read<Json::ObjectView> Top(const Json::Document& document, const std::string_view schema,
                           const std::initializer_list<std::string_view> required,
                           const std::initializer_list<std::string_view> optional) {
    auto object = Object(document.Root(), "", required, optional);
    if (!object) return Base::Err(std::move(object).error());
    const auto name = object->Find("schema")->AsString();
    const Json::Value versionValue = *object->Find("version");
    const auto version = versionValue.AsInt64();
    const bool schemaMismatch = !name || *name != schema;
    if (schemaMismatch || !versionValue.IsIntegerLiteral() || !version || *version != kProfileVersion) {
        return Base::Err(Failure::Make(ProfileFileCode::BadVersion,
                                       "not a " + std::string(schema) + " document of version " +
                                           std::to_string(kProfileVersion),
                                       schemaMismatch ? "/schema" : "/version"));
    }
    return *object;
}

Read<Json::Document> Document(const std::string_view utf8Json) {
    auto parsed = Json::Parse(utf8Json);
    if (!parsed) return Base::Err(Failure::Make(ProfileFileCode::BadJson, "the text is not JSON", parsed.error().message));
    return std::move(parsed).value();
}

} // namespace

Base::Result<ProfileDocument, ProfileFileFailure> ParseProfile(const std::string_view utf8Json) {
    auto document = Document(utf8Json);
    if (!document) return Base::Err(std::move(document).error());
    auto object = Top(*document, kProfileSchema, {"schema", "version", "layers", "rules"},
                      {"dimensions", "params", "clocks", "variants"});
    if (!object) return Base::Err(std::move(object).error());
    ProfileDocument profile;
    if (const auto dimensions = object->Find("dimensions")) {
        auto array = Array(*dimensions, "/dimensions");
        if (!array) return Base::Err(std::move(array).error());
        std::size_t i = 0;
        for (const Json::Value item : *array) {
            auto dimension = ReadDimension(item, Index("/dimensions", i++));
            if (!dimension) return Base::Err(std::move(dimension).error());
            profile.dimensions.push_back(std::move(dimension).value());
        }
    }
    const std::pair<std::string_view, std::vector<std::string>*> lists[] = {
        {"params", &profile.params}, {"clocks", &profile.clocks}, {"variants", &profile.variants}};
    for (const auto& [key, list] : lists) {
        if (const auto value = object->Find(key)) {
            auto names = Names(*value, "/" + std::string(key));
            if (!names) return Base::Err(std::move(names).error());
            *list = std::move(names).value();
        }
    }
    auto layers = Array(*object->Find("layers"), "/layers");
    if (!layers) return Base::Err(std::move(layers).error());
    std::size_t i = 0;
    for (const Json::Value item : *layers) {
        auto layer = ReadLayer(item, Index("/layers", i++));
        if (!layer) return Base::Err(std::move(layer).error());
        profile.layers.push_back(std::move(layer).value());
    }
    auto rules = ReadRules(*object->Find("rules"), "/rules");
    if (!rules) return Base::Err(std::move(rules).error());
    profile.rules = std::move(rules).value();
    return profile;
}

Base::Result<RulesDocument, ProfileFileFailure> ParseRules(const std::string_view utf8Json) {
    auto document = Document(utf8Json);
    if (!document) return Base::Err(std::move(document).error());
    auto object = Top(*document, kRulesSchema, {"schema", "version", "rules"}, {});
    if (!object) return Base::Err(std::move(object).error());
    auto rules = ReadRules(*object->Find("rules"), "/rules");
    if (!rules) return Base::Err(std::move(rules).error());
    return RulesDocument{std::move(rules).value()};
}

} // namespace GYO::Engine::Animation
