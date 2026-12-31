#include "editor/assets/Soundings.hpp"

#include "JsonIn.hpp"
#include "editor/assets/Shown.hpp"
#include "editor/foundation/Files.hpp"
#include "editor/foundation/JsonRead.hpp"

#include "engine/audio/WavLoader.hpp"
#include "engine/base/Error.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <iterator>
#include <set>
#include <utility>

namespace editor::assets {
namespace {

namespace Audio = GYO::Engine::Audio;
namespace Base = GYO::Engine::Base;
namespace Catalogs = GYO::Engine::Asset;

using Values = std::vector<std::pair<std::string, std::string>>;

constexpr double kFinest = 0.001;
constexpr double kVersion = 2; // of both formats
constexpr const char* kNoMarkers = R"({"schema": "gyo.anim_events", "version": 2, "clips": []})";

// A thousandth of a second, or of the loudness, is finer than anybody hears.
std::string NumberOf(const double value) {
    std::array<char, 32> text{};
    const auto end = std::to_chars(text.data(), text.data() + text.size(), std::round(value * 1000) / 1000).ptr;
    std::string number(text.data(), end);
    return number.find_first_of(".e") == std::string::npos ? number + ".0" : number;
}

std::string TextOf(const SoundAt& sound) {
    return R"({"sound_asset_id": )" + detail::Quoted(sound.id) + R"(, "sync_seconds": )" + NumberOf(sound.sync) + R"(, "gain": )" + NumberOf(sound.gain) +
           R"(, "group": )" + detail::Quoted(sound.group) + "}";
}

// A name with a '.' in it cannot be walked to as a member.
std::string StemOf(const std::string& id) {
    std::string stem = id.substr(id.find_last_of('.') + 1);
    return stem.empty() ? "sound" : stem;
}

bool IsSame(const std::string& one, const std::string& other) {
    if (one == other) return true;
    const auto first = Json::Parse(one);
    const auto second = Json::Parse(other);
    return first && second && detail::TextOf(first->Root()) == detail::TextOf(second->Root());
}

// The names that a moment has anywhere in the set, and those that something sounds at.
std::set<std::string, std::less<>> NamesIn(const ClipPlace& of, const SoundingTexts& texts) {
    std::set<std::string, std::less<>> names;
    for (const auto* const events : {&of.kind->markers->events, &of.kind->sounds->events}) {
        for (const AssetEvent& one : *events) names.insert(one.event);
    }
    const auto collect = [&](const auto& self, const Json::Value& value) -> void {
        if (const auto object = value.AsObject()) {
            if (const std::string event = detail::StringOr(*object, "event"); !event.empty()) names.insert(event);
            for (const Json::Member member : *object) self(self, member.value);
        }
        if (const auto list = value.AsArray()) {
            for (const Json::Value one : *list) self(self, one);
        }
    };
    if (const auto markers = Json::Parse(texts.markers.value_or("{}"))) collect(collect, markers->Root());
    if (const auto sounds = Json::Parse(texts.sounds.value_or("{}"))) {
        if (const auto events = ObjectIn(In(ObjectIn(sounds->Root()), "events"))) {
            for (const Json::Member member : *events) names.emplace(member.key);
        }
    }
    return names;
}

const Catalogs::CatalogEntry* EntryOf(const Catalogs::Content& content, const std::string& id) {
    for (const Catalogs::Catalog& catalog : content.catalogs) {
        const auto entry = std::ranges::find_if(catalog.assets, [&](const Catalogs::CatalogEntry& one) { return one.id.Text() == id; });
        if (entry != catalog.assets.end()) return &*entry;
    }
    return nullptr;
}

} // namespace

// ---- changing the texts

void SoundingEdit::Set(std::string& text, const std::string& place, const std::optional<std::string_view> value) {
    if (error_) return;
    auto changed = detail::WithMember(text, place, value);
    if (changed) text = std::move(*changed);
    else error_ = changed.error();
}

void SoundingEdit::NeedMarkers() {
    if (!texts_.markers) texts_.markers = kNoMarkers;
    Set(texts_.from, of_.kind->sounds->markersMember, detail::Quoted(of_.files.markers.id));
}

void SoundingEdit::AddEvent(const double seconds, const std::string_view event) {
    NeedMarkers();
    const std::string written = R"({"seconds": )" + NumberOf(seconds) + R"(, "event": )" + detail::Quoted(event) + "}";
    const auto markers = Json::Parse(*texts_.markers);
    const auto clips = markers ? ListIn(ObjectIn(markers->Root()), "clips") : std::nullopt;
    std::size_t index = 0;
    for (auto at = clips ? clips->begin() : Json::ArrayView::Iterator(); clips && at != clips->end(); ++at, ++index) {
        const auto entry = ObjectIn(*at);
        if (!entry || detail::StringOr(*entry, "model_asset_id") != of_.model || detail::StringOr(*entry, "clip") != of_.clip) continue;
        const auto events = ListIn(entry, "events");
        return Set(*texts_.markers, detail::JoinPlace(detail::Join(detail::JoinPlace("clips", index), "events"), events ? events->Size() : 0), written);
    }
    Set(*texts_.markers, detail::JoinPlace("clips", index),
        R"({"model_asset_id": )" + detail::Quoted(of_.model) + R"(, "clip": )" + detail::Quoted(of_.clip) + R"(, "events": [)" + written + "]}");
}

SoundingEdit& SoundingEdit::AddSound(const double seconds, const SoundAt& sound) {
    const std::string stem = StemOf(sound.id);
    const auto names = NamesIn(of_, texts_);
    std::string name = stem;
    for (int number = 2; names.contains(name); ++number) name = stem + "_" + std::to_string(number);
    AddEvent(seconds, name);
    return SetSound(name, sound);
}

SoundingEdit& SoundingEdit::SetSound(const std::string_view event, const SoundAt& sound) {
    if (!texts_.sounds) texts_.sounds = R"({"schema": "gyo.event_sounds", "version": 2, "animation_events_asset_id": )" + detail::Quoted(of_.files.markers.id) + R"(, "events": {}})";
    // The sounds' file names the markers', which is to be there also for a moment that is of no clip.
    NeedMarkers();
    Set(texts_.from, of_.kind->sounds->soundsMember, detail::Quoted(of_.files.sounds.id));
    Set(*texts_.sounds, detail::Join("events", event), TextOf(sound));
    return *this;
}

SoundingEdit& SoundingEdit::AddMarker(const double seconds, const std::string_view event) {
    AddEvent(seconds, event);
    return *this;
}

SoundingEdit& SoundingEdit::MoveTo(const Moment& moment, const double seconds) {
    Set(*texts_.markers, detail::Join(moment.place, "seconds"), NumberOf(seconds));
    return *this;
}

SoundingEdit& SoundingEdit::Rename(const Moment& moment, const std::string_view event) {
    Set(*texts_.markers, detail::Join(moment.place, "event"), detail::Quoted(event));
    return *this;
}

SoundingEdit& SoundingEdit::TakeSound(const Moment& moment) {
    if (texts_.sounds) Set(*texts_.sounds, detail::Join("events", moment.event), std::nullopt);
    return moment.known == nullptr && !moment.place.empty() ? TakeMarker(moment) : *this;
}

SoundingEdit& SoundingEdit::TakeMarker(const Moment& moment) {
    Set(*texts_.markers, moment.place, std::nullopt);
    return *this;
}

Result<SoundingTexts> SoundingEdit::Done() && {
    if (error_) return Base::Err(std::move(*error_));
    for (std::optional<std::string>* const text : {&texts_.markers, &texts_.sounds}) {
        if (*text) **text = detail::Printed(Json::Parse(**text)->Root());
    }
    texts_.from = detail::Printed(Json::Parse(texts_.from)->Root());
    return std::move(texts_);
}

std::optional<SoundingFiles> SoundingOf(const Project& project, const Asset& clip) {
    if (clip.isPicture || !clip.kind->sounds) return std::nullopt;
    return project.description.SoundingWith(PlaceOf(clip.kind->markers->place, clip.owner, {}, {}).path);
}

std::size_t MarkersOf(const SoundingTexts& texts, const std::string_view event) {
    std::size_t count = 0;
    const auto markers = Json::Parse(texts.markers.value_or("{}"));
    const auto clips = markers ? ListIn(ObjectIn(markers->Root()), "clips") : std::nullopt;
    if (!clips) return count;
    for (const Json::Value clip : *clips) {
        const auto events = ListIn(ObjectIn(clip), "events");
        if (!events) continue;
        for (const Json::Value one : *events) {
            const auto object = ObjectIn(one);
            if (object && detail::StringOr(*object, "event") == event) ++count;
        }
    }
    return count;
}

// ---- what is wrong with them

namespace {

// wrong: a member, a word, its values.
void CheckMarkers(const Project& project, const Catalogs::Content& content, const Json::ArrayView& clips, ClipLengths& lengths, const auto& wrong) {
    std::size_t index = 0;
    for (const Json::Value value : clips) {
        const std::string place = detail::JoinPlace("clips", index++);
        const auto entry = ObjectIn(value);
        const auto events = ListIn(entry, "events");
        if (!events) {
            wrong(place, "sounding.unread");
            continue;
        }
        const std::string name = detail::StringOr(*entry, "clip");
        const auto* const file = EntryOf(content, detail::StringOr(*entry, "model_asset_id"));
        const auto* const known = file != nullptr ? &lengths.Of(project.PathOf(file->path)) : nullptr;
        const auto clip = known != nullptr && *known ? (*known)->find(name) : ClipLengths::Lengths::const_iterator();
        if (known == nullptr || !*known || clip == (*known)->end()) {
            wrong(place, "sounding.no_clip", Values{{"clip", name}});
            continue;
        }
        const double length = clip->second;
        std::size_t at = 0;
        for (const Json::Value one : *events) {
            const std::string where = detail::JoinPlace(detail::Join(place, "events"), at++);
            const auto event = ObjectIn(one);
            const std::string called = event ? detail::StringOr(*event, "event") : std::string();
            const double seconds = event ? NumberOr(*event, "seconds", -1) : -1;
            if (called.empty()) wrong(where, "sounding.unread");
            else if (seconds < 0 || seconds > length + kFinest) wrong(detail::Join(where, "seconds"), "sounding.beyond", Values{{"name", called}, {"long", NumberOf(length)}});
        }
    }
}

void CheckSounds(const Catalogs::Content& content, const AssetSounds& kind, const Json::ObjectView& events, const auto& wrong) {
    for (const Json::Member member : events) {
        const std::string place = detail::Join("events", member.key);
        const auto entry = ObjectIn(member.value);
        if (!entry) {
            wrong(place, "sounding.unread");
            continue;
        }
        const std::string id = detail::StringOr(*entry, "sound_asset_id");
        const auto* const sound = EntryOf(content, id);
        if (sound == nullptr || sound->type != Audio::WavLoader::kTypeName) wrong(detail::Join(place, "sound_asset_id"), "sounding.no_sound", Values{{"id", id}});
        const double gain = NumberOr(*entry, "gain", -1);
        if (gain < 0 || gain > kMostGain) wrong(detail::Join(place, "gain"), "sounding.bad_gain");
        if (entry->Find("sync_seconds") && NumberOr(*entry, "sync_seconds", -1) < 0) wrong(detail::Join(place, "sync_seconds"), "sounding.bad_sync");
        if (std::ranges::find(kind.groups, detail::StringOr(*entry, "group")) == kind.groups.end()) wrong(detail::Join(place, "group"), "sounding.no_group");
    }
}

} // namespace

Problems CheckSounding(const Project& project, const Catalogs::Content& content, const SoundingFiles& files, const std::vector<Candidate>& candidates,
                       ClipLengths& lengths) {
    Problems problems;
    const auto textOf = [&](const std::string& path) -> std::optional<std::string> {
        const auto mine = std::ranges::find(candidates, path, &Candidate::path);
        if (mine != candidates.end()) return mine->text;
        auto there = ReadTextIfPresent(project.PathOf(path));
        return there ? std::move(*there) : std::nullopt;
    };
    const auto wrong = [&](const std::string& path, const std::string& member, const char* word, std::vector<std::pair<std::string, std::string>> values = {}) {
        problems.push_back({.path = path, .member = member, .message = Phrase{word, std::move(values)}});
    };
    // The document of a file that is there and is of the format.
    const auto read = [&](const std::string& path) -> std::optional<Json::Document> {
        const auto text = textOf(path);
        if (!text) return std::nullopt;
        auto document = Json::Parse(*text);
        const auto root = document ? ObjectIn(document->Root()) : std::nullopt;
        if (root && NumberOr(*root, "version", 0) == kVersion) return std::move(*document);
        wrong(path, {}, "sounding.unread");
        return std::nullopt;
    };
    if (const auto document = read(files.markers.path)) {
        const std::string& path = files.markers.path;
        const auto clips = ListIn(ObjectIn(document->Root()), "clips");
        if (!clips) wrong(path, "clips", "sounding.unread");
        else CheckMarkers(project, content, *clips, lengths, [&](auto&&... said) { wrong(path, std::forward<decltype(said)>(said)...); });
    }
    if (const auto document = read(files.sounds.path)) {
        const std::string& path = files.sounds.path;
        const auto events = ObjectIn(In(ObjectIn(document->Root()), "events"));
        if (!events) wrong(path, "events", "sounding.unread");
        else CheckSounds(content, *files.kind, *events, [&](auto&&... said) { wrong(path, std::forward<decltype(said)>(said)...); });
    }
    return problems;
}

PendingSave::Ask Checking(std::shared_ptr<const Project> project, PendingSave::Ask ask) {
    return [project = std::move(project), ask = std::move(ask)](const std::vector<Candidate>& candidates) {
        auto answer = ask(candidates);
        // As they are now: a sound may have been brought in after the project was read.
        const auto content = Catalogs::ReadContent(project->content);
        if (!answer || !content) return answer;
        std::set<std::string> done;
        ClipLengths lengths; // its own: this is asked beside the window
        for (const Candidate& one : candidates) {
            const auto files = project->description.SoundingWith(one.path);
            if (files && done.insert(files->from).second) std::ranges::move(CheckSounding(*project, *content, *files, candidates, lengths), std::back_inserter(answer->problems));
        }
        return answer;
    };
}

// ---- what is open

Result<SoundingTexts> Soundings::OnDisk(const SoundingFiles& files, std::map<std::string, FileVersion>& bases) const {
    SoundingTexts texts;
    const auto read = [&](const std::string& path) {
        auto text = ReadTextIfPresent(project_->PathOf(path));
        if (text) bases.insert_or_assign(path, *text ? VersionOf(**text) : FileVersion());
        return text;
    };
    auto markers = read(files.markers.path);
    if (!markers) return Base::Err(markers.error());
    auto sounds = read(files.sounds.path);
    if (!sounds) return Base::Err(sounds.error());
    auto from = read(files.from);
    if (!from) return Base::Err(from.error());
    if (!*from) return Base::Err(Error::Make(ErrorCode::ReadFailed, "the file that names a set's sounds is not there", files.from));
    return SoundingTexts{std::move(*markers), std::move(*sounds), std::move(**from)};
}

Result<SoundingTexts> Soundings::Read(const SoundingFiles& files) {
    if (const auto open = sets_.find(files.from); open != sets_.end()) return open->second.history.Current();
    std::map<std::string, FileVersion> bases;
    auto disk = OnDisk(files, bases);
    if (!disk) return disk;
    std::map<std::string, Kept> drafts;
    bool isOfThese = true; // as the files are; one the save wrote before it stopped is as well
    for (const std::string& path : {files.markers.path, files.sounds.path, files.from}) {
        auto draft = workspace_.Read(KeptKind::Draft, path);
        if (!draft) return Base::Err(std::move(draft).error());
        if (!*draft) continue;
        isOfThese = isOfThese && (bases.at(path) == (*draft)->base || bases.at(path) == VersionOf((*draft)->text));
        drafts.emplace(path, std::move(**draft));
    }
    SoundingTexts now = *disk;
    for (auto& [path, draft] : drafts) {
        if (isOfThese) {
            (path == files.from ? now.from : (path == files.markers.path ? now.markers : now.sounds).emplace()) = std::move(draft.text);
            continue;
        }
        // A save would refuse them for good, and one of them without the others says nothing.
        const std::string name = Workspace::OneMoreOf(path);
        auto aside = workspace_.Keep(KeptKind::SetAside, name, draft);
        if (aside) aside = workspace_.Drop(KeptKind::Draft, path);
        if (!aside) return Base::Err(std::move(aside).error());
        wrong_.push_back({.severity = Severity::Warning, .path = path,
                          .message = Phrase{"save.draft_set_aside", {{"file", path}, {"aside", workspace_.PathOf(KeptKind::SetAside, name)}}}});
    }
    Set set{files, std::move(*disk), std::move(bases), History<SoundingTexts>(now)};
    if (!Differences(set).empty()) set.kept = set.history.Last().number;
    sets_.emplace(files.from, std::move(set));
    return now;
}

void Soundings::Follow(std::shared_ptr<const Project> project) {
    project_ = std::move(project);
    for (const std::string& path : workspace_.AllOf(KeptKind::Draft)) {
        if (const auto files = project_->description.SoundingWith(path)) static_cast<void>(Read(*files)); // one that cannot be read is said when it is looked at
    }
    std::erase_if(sets_, [&](auto& one) {
        Set& set = one.second;
        const auto files = project_->description.SoundingWith(one.first);
        if (!files) return true;
        set.files = *files; // it points into the description
        std::map<std::string, FileVersion> bases;
        const auto disk = OnDisk(set.files, bases);
        return Differences(set).empty() && disk && *disk != set.disk; // read again when it is looked at
    });
}

void Soundings::Change(const SoundingFiles& files, SoundingTexts texts) {
    Set& set = sets_.at(files.from);
    // One that says what the file says is the file, however either is laid out.
    if (set.disk.markers && texts.markers && IsSame(*set.disk.markers, *texts.markers)) texts.markers = set.disk.markers;
    if (set.disk.sounds && texts.sounds && IsSame(*set.disk.sounds, *texts.sounds)) texts.sounds = set.disk.sounds;
    if (IsSame(set.disk.from, texts.from)) texts.from = set.disk.from;
    set.history.Commit(std::move(texts));
}

bool Soundings::CanUndo(const std::string& from) const {
    const auto set = sets_.find(from);
    return set != sets_.end() && set->second.history.CanUndo();
}

bool Soundings::CanRedo(const std::string& from) const {
    const auto set = sets_.find(from);
    return set != sets_.end() && set->second.history.CanRedo();
}

std::vector<SavePlan::Write> Soundings::Differences(const Set& set) {
    std::vector<SavePlan::Write> changed;
    const SoundingTexts& now = set.history.Current();
    if (now.markers != set.disk.markers) changed.push_back({set.files.markers.path, now.markers});
    if (now.sounds != set.disk.sounds) changed.push_back({set.files.sounds.path, now.sounds});
    if (now.from != set.disk.from) changed.push_back({set.files.from, now.from});
    return changed;
}

KeptIn Soundings::WhereKept() const {
    KeptIn kept = KeptIn::File;
    for (const auto& [from, set] : sets_) {
        if (!Differences(set).empty()) kept = std::max(kept, IsKept(set) ? KeptIn::Draft : KeptIn::Nowhere);
    }
    return kept;
}

std::vector<Candidate> Soundings::Changed() const {
    std::vector<Candidate> changed;
    for (const auto& [from, set] : sets_) {
        for (SavePlan::Write& one : Differences(set)) {
            if (one.text) changed.push_back({std::move(one.path), std::move(*one.text)});
        }
    }
    return changed;
}

Result<std::vector<SaveRequest>> Soundings::BeginSave() {
    std::vector<SaveRequest> requests;
    for (auto& [from, set] : sets_) {
        set.history.EndTransaction(); // what is written is of a step
        const auto changed = Differences(set);
        for (const std::string& path : {set.files.markers.path, set.files.sounds.path, set.files.from}) {
            const auto mine = std::ranges::find(changed, path, &SavePlan::Write::path);
            const bool isChanged = mine != changed.end();
            if (isChanged) requests.push_back({path, {mine->text.value_or(std::string()), set.bases.at(path)}, false, !mine->text});
            if (isChanged && mine->text) continue;
            if (auto dropped = workspace_.Drop(KeptKind::Draft, path); !dropped) return Base::Err(std::move(dropped).error());
        }
        set.saving = set.history.Current();
        if (changed.empty()) set.kept.reset();
        else set.kept = set.history.Last().number;
    }
    return requests;
}

void Soundings::EndSave(const PendingSave::Outcomes* const outcomes) {
    if (outcomes == nullptr) {
        for (auto& [from, set] : sets_) {
            if (!Differences(set).empty()) set.kept = 0;
        }
        return;
    }
    wrong_.clear();
    for (auto& [from, set] : sets_) {
        const auto hear = [&](const std::string& path, auto& disk, const auto& saved) {
            const auto one = outcomes->find(path);
            if (one == outcomes->end() || !one->second) return;
            const SaveOutcome& outcome = *one->second;
            set.bases.insert_or_assign(path, outcome.base);
            if (outcome.state == SaveState::Saved) {
                disk = saved;
                return;
            }
            wrong_.push_back({.severity = Severity::Warning, .path = path, .message = outcome.why});
            std::ranges::copy(outcome.problems, std::back_inserter(wrong_));
        };
        hear(set.files.markers.path, set.disk.markers, set.saving.markers);
        hear(set.files.sounds.path, set.disk.sounds, set.saving.sounds);
        hear(set.files.from, set.disk.from, set.saving.from);
        if (Differences(set).empty()) set.kept.reset();
    }
}

} // namespace editor::assets
