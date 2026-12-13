#include "model_viewer/ModelEvents.hpp"

#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <initializer_list>
#include <utility>

namespace model_viewer {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

Error Invalid(std::string message, std::string where) {
    return Error::Make(ErrorCode::InvalidDocument, std::move(message), std::move(where));
}

bool SameBits(const double left, const double right) noexcept {
    return std::bit_cast<std::uint64_t>(left) == std::bit_cast<std::uint64_t>(right);
}

bool SameBits(const std::optional<double>& left, const std::optional<double>& right) noexcept {
    return left.has_value() == right.has_value() && (!left || SameBits(*left, *right));
}

bool Seconds(const double value) noexcept { return std::isfinite(value) && value >= 0.0; }

std::string At(const std::string& where, const std::string_view member) { return where + "." + std::string(member); }

std::string At(const std::string& where, const std::size_t index) { return where + "[" + std::to_string(index) + "]"; }


// ---- reading

// An object with only the members named (required or optional), or InvalidDocument at where.
Result<Json::ObjectView> ObjectWith(const Json::Value value, const std::string& where,
                                    std::initializer_list<std::string_view> required,
                                    std::initializer_list<std::string_view> optional) {
    const auto object = value.AsObject();
    if (!object) return Base::Err(Invalid("not an object", where));
    for (const Json::Member member : *object) {
        const bool known = std::find(required.begin(), required.end(), member.key) != required.end() ||
                           std::find(optional.begin(), optional.end(), member.key) != optional.end();
        if (!known) return Base::Err(Invalid("a member this version does not have", At(where, member.key)));
    }
    for (const std::string_view name : required) {
        if (!object->Find(name)) return Base::Err(Invalid("missing", At(where, name)));
    }
    return *object;
}

Result<std::string> StringAt(const Json::ObjectView object, const std::string_view name, const std::string& where) {
    const auto text = object.Find(name)->AsString();
    if (!text) return Base::Err(Invalid("not a string", At(where, name)));
    return std::string(*text);
}

Result<double> NumberAt(const Json::ObjectView object, const std::string_view name, const std::string& where) {
    const auto number = object.Find(name)->AsDouble();
    if (!number) return Base::Err(Invalid("not a number", At(where, name)));
    return *number;
}

Result<ClipEvents> ReadClip(const Json::Value value, const std::string& where) {
    auto object = ObjectWith(value, where, {"model", "clip", "events"}, {});
    if (!object) return Base::Err(std::move(object).error());
    ClipEvents clip;
    auto model = StringAt(*object, "model", where);
    if (!model) return Base::Err(std::move(model).error());
    auto name = StringAt(*object, "clip", where);
    if (!name) return Base::Err(std::move(name).error());
    clip.model = std::move(model).value();
    clip.clip = std::move(name).value();
    const std::string eventsAt = At(where, "events");
    const auto events = object->Find("events")->AsArray();
    if (!events) return Base::Err(Invalid("not an array", eventsAt));
    std::size_t index = 0;
    for (const Json::Value item : *events) {
        const std::string eventAt = At(eventsAt, index++);
        auto event = ObjectWith(item, eventAt, {"seconds", "event"}, {});
        if (!event) return Base::Err(std::move(event).error());
        auto seconds = NumberAt(*event, "seconds", eventAt);
        if (!seconds) return Base::Err(std::move(seconds).error());
        auto eventName = StringAt(*event, "event", eventAt);
        if (!eventName) return Base::Err(std::move(eventName).error());
        clip.events.push_back({.seconds = *seconds, .name = std::move(eventName).value()});
    }
    return clip;
}

Result<EventSound> ReadSound(const Json::Value value, const std::string& where) {
    auto object = ObjectWith(value, where, {"sound", "gain"}, {"sync_seconds", "group"});
    if (!object) return Base::Err(std::move(object).error());
    EventSound sound;
    auto path = StringAt(*object, "sound", where);
    if (!path) return Base::Err(std::move(path).error());
    sound.sound = std::move(path).value();
    auto gain = NumberAt(*object, "gain", where);
    if (!gain) return Base::Err(std::move(gain).error());
    sound.gain = *gain;
    if (object->Find("sync_seconds")) {
        auto sync = NumberAt(*object, "sync_seconds", where);
        if (!sync) return Base::Err(std::move(sync).error());
        sound.syncSeconds = *sync;
    }
    if (object->Find("group")) {
        auto group = StringAt(*object, "group", where);
        if (!group) return Base::Err(std::move(group).error());
        sound.group = std::move(group).value();
    }
    return sound;
}

// ---- writing

void WriteClip(Json::Writer& writer, const ClipEvents& clip) {
    writer.BeginObject();
    writer.Key("model");
    writer.String(clip.model);
    writer.Key("clip");
    writer.String(clip.clip);
    writer.Key("events");
    writer.BeginArray();
    for (const Event& event : clip.events) {
        writer.BeginObject();
        writer.Key("seconds");
        writer.Double(event.seconds);
        writer.Key("event");
        writer.String(event.name);
        writer.EndObject();
    }
    writer.EndArray();
    writer.EndObject();
}

void WriteSound(Json::Writer& writer, const EventSound& sound) {
    writer.BeginObject();
    writer.Key("sound");
    writer.String(sound.sound);
    if (sound.syncSeconds) {
        writer.Key("sync_seconds");
        writer.Double(*sound.syncSeconds);
    }
    writer.Key("gain");
    writer.Double(sound.gain);
    if (sound.group) {
        writer.Key("group");
        writer.String(*sound.group);
    }
    writer.EndObject();
}

} // namespace

const ClipEvents* ModelEvents::FindClip(const std::string_view model, const std::string_view clip) const noexcept {
    const auto found = std::find_if(clips.begin(), clips.end(),
                                    [&](const ClipEvents& each) { return each.model == model && each.clip == clip; });
    return found == clips.end() ? nullptr : &*found;
}

const NamedSound* ModelEvents::FindSound(const std::string_view event) const noexcept {
    const auto found =
        std::find_if(sounds.begin(), sounds.end(), [&](const NamedSound& each) { return each.event == event; });
    return found == sounds.end() ? nullptr : &*found;
}

bool operator==(const ModelEvents& left, const ModelEvents& right) noexcept {
    const auto sameEvent = [](const Event& a, const Event& b) { return SameBits(a.seconds, b.seconds) && a.name == b.name; };
    const auto sameClip = [&](const ClipEvents& a, const ClipEvents& b) {
        return a.model == b.model && a.clip == b.clip &&
               std::equal(a.events.begin(), a.events.end(), b.events.begin(), b.events.end(), sameEvent);
    };
    const auto sameSound = [](const NamedSound& a, const NamedSound& b) {
        return a.event == b.event && a.sound.sound == b.sound.sound && SameBits(a.sound.syncSeconds, b.sound.syncSeconds) &&
               SameBits(a.sound.gain, b.sound.gain) && a.sound.group == b.sound.group;
    };
    return left.previewMesh == right.previewMesh &&
           std::equal(left.clips.begin(), left.clips.end(), right.clips.begin(), right.clips.end(), sameClip) &&
           std::equal(left.sounds.begin(), left.sounds.end(), right.sounds.begin(), right.sounds.end(), sameSound);
}

Result<void> CheckEvent(const Event& event, const std::string& where) {
    if (!Seconds(event.seconds)) {
        return Base::Err(Invalid("not a finite number of seconds at or after 0", At(where, "seconds")));
    }
    if (event.name.empty()) return Base::Err(Invalid("an empty event name", At(where, "event")));
    return {};
}

Result<void> CheckEventSound(const std::string_view event, const EventSound& sound, const std::string& where) {
    if (event.empty()) return Base::Err(Invalid("an empty event name", where));
    if (sound.syncSeconds && !Seconds(*sound.syncSeconds)) {
        return Base::Err(Invalid("not a finite number of seconds at or after 0", At(where, "sync_seconds")));
    }
    if (!std::isfinite(sound.gain) || sound.gain < 0.0 || sound.gain > kMaxGain) {
        return Base::Err(Invalid("a gain below 0 or above what the mixer plays", At(where, "gain")));
    }
    if (sound.group && sound.group->empty()) return Base::Err(Invalid("an empty group", At(where, "group")));
    return {};
}

Result<void> CheckModelEvents(const ModelEvents& events) {
    for (std::size_t c = 0; c < events.clips.size(); ++c) {
        const ClipEvents& clip = events.clips[c];
        const std::string where = At("clips", c);
        if (clip.clip.empty()) return Base::Err(Invalid("an empty clip name", At(where, "clip")));
        if (events.FindClip(clip.model, clip.clip) != &clip) {
            return Base::Err(Invalid("the model's clip has an entry before", where));
        }
        if (clip.events.empty()) return Base::Err(Invalid("a clip without events", At(where, "events")));
        for (std::size_t e = 0; e < clip.events.size(); ++e) {
            const Event& event = clip.events[e];
            const std::string eventAt = At(At(where, "events"), e);
            if (auto checked = CheckEvent(event, eventAt); !checked) return checked;
            if (e > 0 && event.seconds < clip.events[e - 1].seconds) {
                return Base::Err(Invalid("before the event above it", At(eventAt, "seconds")));
            }
        }
    }
    for (const NamedSound& named : events.sounds) {
        const std::string where = At(std::string("sounds"), named.event);
        if (auto checked = CheckEventSound(named.event, named.sound, where); !checked) return checked;
        if (events.FindSound(named.event) != &named) return Base::Err(Invalid("the event has a sound before", where));
    }
    return {};
}

Result<std::string> ModelEventsText(const ModelEvents& events) {
    std::string text;
    Json::Writer writer(text, {.indent = 2});
    writer.BeginObject();
    writer.Key("schema");
    writer.String(kFormat);
    writer.Key("version");
    writer.Uint(kVersion);
    if (events.previewMesh) {
        writer.Key("preview_mesh");
        writer.String(*events.previewMesh);
    }
    writer.Key("clips");
    writer.BeginArray();
    for (const ClipEvents& clip : events.clips) WriteClip(writer, clip);
    writer.EndArray();
    writer.Key("sounds");
    writer.BeginObject();
    for (const NamedSound& named : events.sounds) {
        writer.Key(named.event);
        WriteSound(writer, named.sound);
    }
    writer.EndObject();
    writer.EndObject();
    if (auto finished = writer.Finish(); !finished) {
        return Base::Err(Invalid("the document cannot be written", Base::Describe(finished.error())));
    }
    return text + "\n";
}

Result<ModelEvents> ParseModelEvents(const std::string_view text) {
    const auto document = Json::Parse(text);
    if (!document) return Base::Err(Invalid("not JSON", Base::Describe(document.error())));
    auto root = ObjectWith(document->Root(), "the document", {"schema", "version", "clips", "sounds"}, {"preview_mesh"});
    if (!root) return Base::Err(std::move(root).error());
    if (const auto schema = root->Find("schema")->AsString(); !schema || *schema != kFormat) {
        return Base::Err(Invalid("not a gyo.model_events document", "schema"));
    }
    if (const auto version = root->Find("version")->AsUint64(); !version || *version != kVersion) {
        return Base::Err(Invalid("a version this viewer does not read", "version"));
    }
    ModelEvents events;
    if (root->Find("preview_mesh")) {
        auto mesh = StringAt(*root, "preview_mesh", "the document");
        if (!mesh) return Base::Err(Invalid("not a string", "preview_mesh"));
        events.previewMesh = std::move(mesh).value();
    }
    const auto clips = root->Find("clips")->AsArray();
    if (!clips) return Base::Err(Invalid("not an array", "clips"));
    std::size_t index = 0;
    for (const Json::Value item : *clips) {
        auto clip = ReadClip(item, At(std::string("clips"), index++));
        if (!clip) return Base::Err(std::move(clip).error());
        events.clips.push_back(std::move(clip).value());
    }
    const auto sounds = root->Find("sounds")->AsObject();
    if (!sounds) return Base::Err(Invalid("not an object", "sounds"));
    for (const Json::Member member : *sounds) {
        auto sound = ReadSound(member.value, At(std::string("sounds"), member.key));
        if (!sound) return Base::Err(std::move(sound).error());
        events.sounds.push_back({.event = std::string(member.key), .sound = std::move(sound).value()});
    }
    if (auto checked = CheckModelEvents(events); !checked) return Base::Err(std::move(checked).error());
    return events;
}

void BrokenFields::Add(PathField field, std::string problem) {
    Clear(field);
    fields_.emplace_back(std::move(field), std::move(problem));
}

const std::string* BrokenFields::ProblemOf(const PathField& field) const noexcept {
    const auto found = std::find_if(fields_.begin(), fields_.end(), [&](const auto& each) { return each.first == field; });
    return found != fields_.end() ? &found->second : nullptr;
}

void BrokenFields::Clear(const PathField& field) {
    std::erase_if(fields_, [&](const auto& each) { return each.first == field; });
}

} // namespace model_viewer
