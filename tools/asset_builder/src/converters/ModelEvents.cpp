// gyo.model_events version 1 (the model viewer's document) to object_fps_pvp's gyo.anim_events version 2 and
// gyo.event_sounds version 2. The document's own rules are the model viewer's, read again here; the outputs' members
// and the values the game takes are the game's (its event sounds reader and the clip it plays), kept here and held
// equal to the game's by the alignment test.
#include "ModelEvents.hpp"

#include "Loaders.hpp"

#include "engine/audio/AudioFormat.hpp"
#include "engine/audio/Clip.hpp"
#include "engine/asset/ContentPath.hpp"
#include "engine/asset/TextLoader.hpp"
#include "engine/json/Writer.hpp"
#include "engine/model/ModelData.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace asset_builder::detail {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Audio = GYO::Engine::Audio;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Model = GYO::Engine::Model;

// The game reads both outputs as text.
constexpr OutputFormat kAnimEvents{"anim_events", "gyo.anim_events", 2, Asset::TextLoader::kTypeName};
constexpr OutputFormat kEventSounds{"event_sounds", "gyo.event_sounds", 2, Asset::TextLoader::kTypeName};
constexpr std::array<OutputFormat, 2> kOutputs{kAnimEvents, kEventSounds};
// The game's sound settings (a content path): the file whose groups an event sound's group must be one of.
constexpr std::string_view kSoundSettings = "sound_settings";
constexpr std::array<std::string_view, 1> kParameters{kSoundSettings};

// The highest gain the game's event sounds take (its reader's range [0, 4]).
constexpr int kGameMaxGain = 4;

// A number with the text it was written as: the outputs carry the text, the checks use the value.
struct Number final {
    double value{};
    std::string text;
};

struct Event final {
    Number seconds;
    std::string name;
};

struct ClipEvents final {
    std::string model; // a path relative to the document
    std::string clip;
    std::vector<Event> events;
};

struct EventSound final {
    std::string event;
    std::string sound; // a path relative to the document
    std::optional<Number> syncSeconds;
    Number gain;
    std::optional<std::string> group;
};

struct Document final {
    std::vector<ClipEvents> clips;
    std::vector<EventSound> sounds;
};

Error Invalid(std::string message, std::string where) {
    return Error::Make(ErrorCode::InvalidDocument, std::move(message), std::move(where));
}

Error Refused(std::string message, std::string where) {
    return Error::Make(ErrorCode::GameRule, std::move(message), std::move(where));
}

std::string At(const std::string& where, const std::string_view member) {
    return where.empty() ? std::string(member) : where + "." + std::string(member);
}

std::string At(const std::string& where, const std::size_t index) { return where + "[" + std::to_string(index) + "]"; }

bool Seconds(const double value) noexcept { return std::isfinite(value) && value >= 0.0; }

// ---- Reading the document (the model viewer's rules) ----

Result<Json::ObjectView> ObjectWith(const Json::Value value, const std::string& where,
                                    const std::initializer_list<std::string_view> required,
                                    const std::initializer_list<std::string_view> optional) {
    const auto object = value.AsObject();
    if (!object) return Base::Err(Invalid("not an object", where.empty() ? "the document" : where));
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

Result<std::string> NameAt(const Json::ObjectView object, const std::string_view name, const std::string& where) {
    const auto text = object.Find(name)->AsString();
    if (!text) return Base::Err(Invalid("not a string", At(where, name)));
    if (text->empty()) return Base::Err(Invalid("empty", At(where, name)));
    return std::string(*text);
}

Result<Number> NumberAt(const Json::ObjectView object, const std::string_view name, const std::string& where) {
    const Json::Value value = *object.Find(name);
    const auto number = value.AsDouble();
    const auto text = value.AsNumberText();
    if (!number || !text) return Base::Err(Invalid("not a number", At(where, name)));
    return Number{*number, std::string(*text)};
}

// A path in the document's form (T3 7.7.3, revision 4): '/'-separated segments, none empty or ".", ".." only as a
// run at the start, not absolute ('/' first, or ':' second). One file has one spelling; where it leads (not above the
// content root, a registered file, no '\\') is the reference's resolution.
bool IsDocumentPath(const std::string_view path) noexcept {
    if (path.empty() || path.front() == '/' || (path.size() >= 2 && path[1] == ':')) return false;
    bool leading = true;
    std::size_t start = 0;
    while (true) {
        const std::size_t slash = path.find('/', start);
        const std::string_view segment = path.substr(start, slash == std::string_view::npos ? slash : slash - start);
        if (segment.empty() || segment == ".") return false;
        if (segment == "..") {
            if (!leading) return false;
        } else {
            leading = false;
        }
        if (slash == std::string_view::npos) return true;
        start = slash + 1;
    }
}

Result<std::string> PathAt(const Json::ObjectView object, const std::string_view name, const std::string& where) {
    auto path = NameAt(object, name, where);
    if (!path) return Base::Err(std::move(path).error());
    if (!IsDocumentPath(*path)) return Base::Err(Invalid("not a path in the document's form", At(where, name) + ": " + *path));
    return path;
}

Result<ClipEvents> ReadClip(const Json::Value value, const std::string& where) {
    auto object = ObjectWith(value, where, {"model", "clip", "events"}, {});
    if (!object) return Base::Err(std::move(object).error());
    ClipEvents clip;
    auto model = PathAt(*object, "model", where);
    if (!model) return Base::Err(std::move(model).error());
    clip.model = std::move(model).value();
    auto name = NameAt(*object, "clip", where);
    if (!name) return Base::Err(std::move(name).error());
    clip.clip = std::move(name).value();
    const std::string eventsAt = At(where, "events");
    const auto events = object->Find("events")->AsArray();
    if (!events) return Base::Err(Invalid("not an array", eventsAt));
    if (events->Size() == 0) return Base::Err(Invalid("a clip has at least one event", eventsAt));
    std::size_t index = 0;
    for (const Json::Value item : *events) {
        const std::string eventAt = At(eventsAt, index++);
        auto event = ObjectWith(item, eventAt, {"seconds", "event"}, {});
        if (!event) return Base::Err(std::move(event).error());
        auto seconds = NumberAt(*event, "seconds", eventAt);
        if (!seconds) return Base::Err(std::move(seconds).error());
        if (!Seconds(seconds->value)) return Base::Err(Invalid("not finite or negative", At(eventAt, "seconds")));
        if (!clip.events.empty() && seconds->value < clip.events.back().seconds.value) {
            return Base::Err(Invalid("before the event above it", At(eventAt, "seconds")));
        }
        auto eventName = NameAt(*event, "event", eventAt);
        if (!eventName) return Base::Err(std::move(eventName).error());
        clip.events.push_back({std::move(seconds).value(), std::move(eventName).value()});
    }
    return clip;
}

Result<EventSound> ReadSound(const std::string_view event, const Json::Value value, const std::string& where) {
    if (event.empty()) return Base::Err(Invalid("an event name is not empty", where));
    auto object = ObjectWith(value, where, {"sound", "gain"}, {"sync_seconds", "group"});
    if (!object) return Base::Err(std::move(object).error());
    EventSound sound;
    sound.event = std::string(event);
    auto path = PathAt(*object, "sound", where);
    if (!path) return Base::Err(std::move(path).error());
    sound.sound = std::move(path).value();
    auto gain = NumberAt(*object, "gain", where);
    if (!gain) return Base::Err(std::move(gain).error());
    if (!std::isfinite(gain->value) || gain->value < 0.0 || gain->value > static_cast<double>(Audio::kMaxGain)) {
        return Base::Err(Invalid("not in [0, " + std::to_string(Audio::kMaxGain) + "]", At(where, "gain")));
    }
    sound.gain = std::move(gain).value();
    if (object->Find("sync_seconds")) {
        auto sync = NumberAt(*object, "sync_seconds", where);
        if (!sync) return Base::Err(std::move(sync).error());
        if (!Seconds(sync->value)) return Base::Err(Invalid("not finite or negative", At(where, "sync_seconds")));
        sound.syncSeconds = std::move(sync).value();
    }
    if (object->Find("group")) {
        auto group = NameAt(*object, "group", where);
        if (!group) return Base::Err(std::move(group).error());
        sound.group = std::move(group).value();
    }
    return sound;
}

Result<Document> ReadDocument(const Json::Value root) {
    auto object = ObjectWith(root, "", {"schema", "version", "clips", "sounds"}, {"preview_mesh"});
    if (!object) return Base::Err(std::move(object).error());
    if (object->Find("preview_mesh")) {
        // Only the viewer's preview: a path, not read here.
        if (auto mesh = PathAt(*object, "preview_mesh", ""); !mesh) return Base::Err(std::move(mesh).error());
    }
    Document document;
    const auto clips = object->Find("clips")->AsArray();
    if (!clips) return Base::Err(Invalid("not an array", "clips"));
    std::size_t index = 0;
    for (const Json::Value value : *clips) {
        const std::string where = At("clips", index++);
        auto clip = ReadClip(value, where);
        if (!clip) return Base::Err(std::move(clip).error());
        for (const ClipEvents& other : document.clips) {
            if (other.model == clip->model && other.clip == clip->clip) {
                return Base::Err(Invalid("this model and clip are already listed", where));
            }
        }
        document.clips.push_back(std::move(clip).value());
    }
    const auto sounds = object->Find("sounds")->AsObject();
    if (!sounds) return Base::Err(Invalid("not an object", "sounds"));
    for (const Json::Member member : *sounds) {
        auto sound = ReadSound(member.key, member.value, At("sounds", member.key));
        if (!sound) return Base::Err(std::move(sound).error());
        document.sounds.push_back(std::move(sound).value());
    }
    return document;
}

// ---- The game's rules ----

using Groups = std::set<std::string, std::less<>>;

// The group names of the game's sound settings: the keys of its "groups"; none when it has no groups section (the game
// then sounds none of a weapon's event sounds and reads none of them, so their groups are not checked).
Result<std::optional<Groups>> GroupsOf(ConvertInput& input) {
    const std::string& path = *input.build.Parameter(kSoundSettings);
    const std::string where = "params." + std::string(kSoundSettings) + ": " + path;
    if (!Asset::IsRelativeContentPath(path)) {
        return Base::Err(Error::Make(ErrorCode::InvalidManifest, "not a relative content path", where));
    }
    auto bytes = input.files.Read(path);
    if (!bytes) return Base::Err(std::move(bytes).error());
    auto document = Json::Parse(AsText(*bytes));
    if (!document) return Base::Err(Invalid("the sound settings are not JSON", where));
    const auto root = document->Root().AsObject();
    if (!root) return Base::Err(Invalid("the sound settings are not an object", where));
    const std::optional<Json::Value> value = root->Find("groups");
    if (!value) return std::optional<Groups>();
    const auto object = value->AsObject();
    if (!object) return Base::Err(Invalid("the sound settings' groups are not an object", where));
    Groups groups;
    for (const Json::Member member : *object) groups.emplace(member.key);
    return std::optional<Groups>(std::move(groups));
}

// The checks of an event sound the game's reader makes, on the values as it reads them (float).
Result<void> CheckGameSound(const EventSound& sound, const std::optional<Groups>& groups, const std::string& where) {
    const auto gain = static_cast<float>(sound.gain.value);
    if (!(gain >= 0.0F && gain <= static_cast<float>(kGameMaxGain))) {
        return Base::Err(Refused("the game takes gains in [0, " + std::to_string(kGameMaxGain) + "]",
                                 At(where, "gain") + ": " + sound.gain.text));
    }
    if (sound.syncSeconds && !std::isfinite(static_cast<float>(sound.syncSeconds->value))) {
        return Base::Err(Refused("the game reads sync seconds as a finite float", At(where, "sync_seconds")));
    }
    if (!sound.group) return Base::Err(Refused("the game needs a group", At(where, "group")));
    if (groups && !groups->contains(*sound.group)) {
        return Base::Err(Refused("not a group of the sound settings", At(where, "group") + ": " + *sound.group));
    }
    return {};
}

// ---- Writing the outputs (the shipped files' layout: a member a line, an event or a sound a line) ----

Result<std::string> Quoted(const std::string_view text) {
    std::string out;
    Json::Writer writer(out);
    writer.String(text);
    if (auto done = writer.Finish(); !done) return Base::Err(Invalid("cannot be written as JSON", std::string(text)));
    return out;
}

// The first members of an output: its schema and version (both names plain JSON strings).
std::string Head(const OutputFormat& format) {
    return "{\n  \"schema\": \"" + std::string(format.format) + "\",\n  \"version\": " + std::to_string(format.version);
}

struct Line final {
    std::vector<std::pair<std::string_view, std::string>> members; // key, value as JSON text

    [[nodiscard]] std::string Text() const {
        std::string text = "{ ";
        for (std::size_t index = 0; index < members.size(); ++index) {
            if (index > 0) text += ", ";
            text += "\"" + std::string(members[index].first) + "\": " + members[index].second;
        }
        return text + " }";
    }
};

Result<std::string> AnimEventsText(const Document& document, const std::vector<std::string>& modelIds) {
    std::string text = Head(kAnimEvents) + ",\n  \"clips\": [";
    for (std::size_t c = 0; c < document.clips.size(); ++c) {
        const ClipEvents& clip = document.clips[c];
        auto id = Quoted(modelIds[c]);
        if (!id) return Base::Err(std::move(id).error());
        auto name = Quoted(clip.clip);
        if (!name) return Base::Err(std::move(name).error());
        text += (c == 0 ? "\n" : ",\n");
        text += "    {\n      \"model_asset_id\": " + *id + ",\n      \"clip\": " + *name + ",\n      \"events\": [\n";
        for (std::size_t e = 0; e < clip.events.size(); ++e) {
            auto event = Quoted(clip.events[e].name);
            if (!event) return Base::Err(std::move(event).error());
            text += "        " + Line{{{"seconds", clip.events[e].seconds.text}, {"event", *event}}}.Text();
            text += e + 1 < clip.events.size() ? ",\n" : "\n";
        }
        text += "      ]\n    }";
    }
    text += document.clips.empty() ? "]\n}\n" : "\n  ]\n}\n";
    return text;
}

Result<std::string> EventSoundsText(const Document& document, const std::vector<std::string>& soundIds,
                                    const std::string& animationEventsId) {
    auto animationEvents = Quoted(animationEventsId);
    if (!animationEvents) return Base::Err(std::move(animationEvents).error());
    std::string text = Head(kEventSounds) + ",\n  \"animation_events_asset_id\": " + *animationEvents + ",\n  \"events\": {";
    for (std::size_t s = 0; s < document.sounds.size(); ++s) {
        const EventSound& sound = document.sounds[s];
        auto event = Quoted(sound.event);
        if (!event) return Base::Err(std::move(event).error());
        auto id = Quoted(soundIds[s]);
        if (!id) return Base::Err(std::move(id).error());
        auto group = Quoted(*sound.group);
        if (!group) return Base::Err(std::move(group).error());
        Line line;
        line.members.emplace_back("sound_asset_id", *id);
        if (sound.syncSeconds) line.members.emplace_back("sync_seconds", sound.syncSeconds->text);
        line.members.emplace_back("gain", sound.gain.text);
        line.members.emplace_back("group", *group);
        text += (s == 0 ? "\n    " : ",\n    ") + *event + ": " + line.Text();
    }
    text += document.sounds.empty() ? "}\n}\n" : "\n  }\n}\n";
    return text;
}

Result<std::vector<ConvertedOutput>> Convert(ConvertInput& input) {
    auto document = ReadDocument(input.source.Root());
    if (!document) return Base::Err(std::move(document).error());
    std::map<std::string, Model::ModelData, std::less<>> models; // by content path: a model several clips name, loaded once

    // Every clip's model: registered as a model, loading under its settings, with the clip, the events in its length.
    std::vector<std::string> modelIds;
    for (std::size_t c = 0; c < document->clips.size(); ++c) {
        const ClipEvents& clip = document->clips[c];
        const std::string where = At("clips", c);
        auto entry = input.Reference<Model::ModelData>(clip.model, At(where, "model"));
        if (!entry) return Base::Err(std::move(entry).error());
        auto found = models.find((*entry)->path);
        if (found == models.end()) {
            auto bytes = input.files.Read((*entry)->path);
            if (!bytes) return Base::Err(std::move(bytes).error());
            auto model = LoadModel(**entry, *bytes, ErrorCode::InvalidReference);
            if (!model) return Base::Err(std::move(model).error());
            found = models.emplace((*entry)->path, std::move(model).value()).first;
        }
        const Model::ModelData& model = found->second;
        const std::optional<std::uint32_t> index = model.FindClip(clip.clip);
        if (!index) return Base::Err(Invalid("the model has no such clip", At(where, "clip") + ": " + clip.clip));
        const double duration = model.clips[*index].duration;
        for (std::size_t e = 0; e < clip.events.size(); ++e) {
            if (clip.events[e].seconds.value > duration) {
                return Base::Err(Invalid("after the clip's end (" + std::to_string(duration) + " s)",
                                         At(At(At(where, "events"), e), "seconds")));
            }
        }
        modelIds.push_back((*entry)->id.Text());
    }

    // Every sound: registered as a sound in the game's format, and what the game's reader takes.
    auto groups = GroupsOf(input);
    if (!groups) return Base::Err(std::move(groups).error());
    std::vector<std::string> soundIds;
    for (const EventSound& sound : document->sounds) {
        const std::string where = At("sounds", sound.event);
        auto entry = input.Reference<Audio::Clip>(sound.sound, At(where, "sound"));
        if (!entry) return Base::Err(std::move(entry).error());
        auto bytes = input.files.Read((*entry)->path);
        if (!bytes) return Base::Err(std::move(bytes).error());
        if (auto loaded = CheckAsLoaded(**entry, *bytes, ErrorCode::InvalidReference); !loaded) {
            return Base::Err(std::move(loaded).error());
        }
        if (auto checked = CheckGameSound(sound, *groups, where); !checked) return Base::Err(std::move(checked).error());
        soundIds.push_back((*entry)->id.Text());
    }

    auto animEvents = AnimEventsText(*document, modelIds);
    if (!animEvents) return Base::Err(std::move(animEvents).error());
    auto eventSounds = EventSoundsText(*document, soundIds, input.build.Output(kAnimEvents.role)->id);
    if (!eventSounds) return Base::Err(std::move(eventSounds).error());
    std::vector<ConvertedOutput> outputs;
    outputs.push_back({kAnimEvents.role, std::move(animEvents).value()});
    outputs.push_back({kEventSounds.role, std::move(eventSounds).value()});
    return outputs;
}

} // namespace

const Converter& ModelEventsConverter() {
    static const Converter converter{"gyo.model_events", 1, kOutputs, kParameters, &Convert};
    return converter;
}

} // namespace asset_builder::detail
