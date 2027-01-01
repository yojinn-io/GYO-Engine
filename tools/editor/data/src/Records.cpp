#include "editor/data/Records.hpp"

#include "DataWordsText.hpp"
#include "editor/foundation/Files.hpp"
#include "editor/foundation/JsonRead.hpp"

#include "engine/asset/ContentPath.hpp"
#include "engine/base/Assert.hpp"

#include <algorithm>
#include <set>
#include <utility>

namespace editor::data {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

// The name for people that a record says itself; empty without one.
std::string OwnTitle(const Entry& entry) {
    const std::string& title = entry.kind->title;
    if (title.empty() || !entry.content) return {};
    const auto line = detail::RequireObject(entry.content->Data(), title, "");
    return line ? detail::StringOr(*line, "text") : detail::StringOr(entry.content->Data(), title);
}

// Those of the things of a scene that are of a kind the description has.
template <class Do>
void VisitThings(const Json::ArrayView& things, const Description& description, const Do& visit) {
    for (const Json::Value value : things) {
        const auto thing = value.AsObject();
        if (!thing) continue;
        const auto id = detail::RequireUint(*thing, "id", "");
        const Kind* const kind = description.FindKind(detail::StringOr(*thing, "set"));
        const auto data = detail::RequireObject(*thing, "data", "");
        if (id && kind != nullptr && data) visit(*id, *kind, *thing->Find("data"));
    }
}

} // namespace

const Words& OwnWords() {
    static const Words words = [] {
        auto own = Words::Parse(detail::DataWordsText());
        GYO_ASSERT(own.has_value()); // part of the program
        return std::move(*own);
    }();
    return words;
}

const Words& AllWords() {
    static const Words words = [] {
        auto both = Words::Foundation().With(OwnWords());
        GYO_ASSERT(both.has_value());
        return std::move(*both);
    }();
    return words;
}

Records Records::Read(std::shared_ptr<const Project> project) {
    Records all(std::move(project));
    all.Derive();
    return all;
}

Records Records::With(const Changes& changes) const {
    Records all(project_);
    all.files_ = files_;
    for (const auto& [path, content] : changes) all.files_.insert_or_assign(path, File{content, {}});
    all.Derive();
    return all;
}

const Records::File& Records::FileAt(const std::string& path) {
    const auto [found, isNew] = files_.try_emplace(path);
    File& file = found->second;
    if (!isNew) return file;
    const std::string native = project_->PathOf(path);
    const auto text = ReadTextIfPresent(native);
    if (!text) {
        file.why = Base::Describe(text.error());
    } else if (*text) {
        auto content = FileContent::Read(**text, path);
        if (content) file.content = std::move(*content);
        else file.why = Base::Describe(content.error());
    }
    return file;
}

void Records::Derive() {
    const Description& description = project_->description;
    lists_ = project_->lists;
    for (const RecordKind& kind : description.records) ListEntries(kind);
    // Every kind's are known by now: one may refer to any other.
    for (const RecordKind& kind : description.records) CheckEntries(kind);
    CheckLines();
    std::set<std::string> scenes; // two maps may have one
    for (const MapEntry& map : project_->maps) {
        if (map.scene && scenes.insert(*map.scene).second) NoteScene(*map.scene);
    }
}

void Records::SayNoFile(const std::string& path, const File& file, const Severity severity, const Problem& namedAt) {
    Problem problem = file.why.empty() ? namedAt : Problem{.path = path};
    problem.severity = severity;
    problem.message = Phrase{file.why.empty() ? "records.not_there" : "records.unread", {{"file", path}}};
    problem.detail = file.why;
    problems_.push_back(std::move(problem));
}

void Records::ListEntries(const RecordKind& kind) {
    if (kind.IsOneFile()) { // no list: nothing refers to it
        const File& file = FileAt(kind.file);
        if (!file.content) SayNoFile(kind.file, file, Severity::Error, {.path = kind.file});
        entries_[kind.name] = {{&kind, kind.file, kind.file, {}, file.content}};
        return;
    }
    lists_.erase(ListKey(kind.name, false)); // the project's, where a list has the same name
    const File& index = FileAt(kind.index);
    if (!index.content) return SayNoFile(kind.index, index, Severity::Error, {.path = kind.index});
    const auto names = detail::RequireArray(index.content->Data(), kind.member, "");
    if (!names) {
        problems_.push_back({.path = kind.index, .member = kind.member, .message = Phrase{"records.unread", {{"file", kind.index}}},
                             .detail = Base::Describe(names.error())});
        return;
    }
    std::vector<Entry>& entries = entries_[kind.name];
    // An id that is not found may be of one whose id is not known: then nothing can be said about it.
    bool knowsIds = !kind.id.empty();
    std::size_t place = 0;
    for (const Json::Value written : *names) {
        const Problem here{.path = kind.index, .member = detail::JoinPlace(kind.member, place++)};
        const auto say = [&](Phrase message) {
            problems_.push_back(here);
            problems_.back().message = std::move(message);
        };
        const auto name = written.AsString();
        const auto path = name ? Asset::ResolveReferencePath(kind.index, *name) : std::nullopt;
        if (!path) {
            say({"records.not_a_file", {}});
            knowsIds = false;
            continue;
        }
        if (std::ranges::find(entries, *path, &Entry::path) != entries.end()) {
            say({"records.listed_twice", {{"file", *path}}});
            continue;
        }
        const File& file = FileAt(*path);
        std::string id;
        if (!file.content) SayNoFile(*path, file, Severity::Error, here);
        else if (!kind.id.empty()) id = detail::StringOr(file.content->Data(), kind.id);
        knowsIds &= !id.empty();
        entries.push_back({&kind, std::string(*name), *path, std::move(id), file.content});
    }
    // Also of no entries: then no reference to one is right.
    std::vector<std::string>& files = lists_[ListKey(kind.name, true)];
    for (const Entry& entry : entries) files.push_back(entry.name);
    if (!knowsIds) return;
    std::vector<std::string>& ids = lists_[ListKey(kind.name, false)];
    for (const Entry& entry : entries) ids.push_back(entry.id);
}

void Records::CheckEntries(const RecordKind& kind) {
    const std::vector<Entry>* const entries = Of(kind.name);
    if (entries == nullptr) return;
    for (const Entry& entry : *entries) {
        if (!entry.content) continue;
        const Entry* const first = entry.id.empty() ? &entry : Find(kind.name, entry.id, false);
        if (first != &entry) {
            problems_.push_back({.path = entry.path, .member = kind.id,
                                 .message = Phrase{"records.same_id", {{"id", entry.id}, {"file", first->path}}}});
        }
        for (Problem& problem : CheckValues(kind.fields, entry.content->Data(), lists_, At())) {
            problem.path = entry.path;
            problems_.push_back(std::move(problem));
        }
        NoteNamed(kind.fields, entry.content->Data(), {entry.path, {}, {}});
    }
}

void Records::CheckLines() {
    struct Said final {
        std::string text;
        std::string path;
    };
    std::map<std::string, Said> lines;
    for (const RecordKind& kind : project_->description.records) {
        const std::vector<Entry>* const entries = Of(kind.name);
        if (entries == nullptr) continue;
        for (const Entry& entry : *entries) {
            if (!entry.content) continue;
            VisitValues(kind.fields, entry.content->Data(), [&](const Field& field, const Json::Value& value, const std::string& member) {
                const auto object = value.AsObject();
                if (field.type != FieldType::Line || !object) return;
                const std::string line = detail::StringOr(*object, "line");
                const std::string text = detail::StringOr(*object, "text");
                if (line.empty() || text.empty()) return; // said already
                const auto [said, isNew] = lines.try_emplace(line, Said{text, entry.path});
                if (isNew || said->second.text == text) return;
                problems_.push_back({.path = entry.path, .member = detail::Join(member, "line"),
                                     .message = Phrase{"records.same_line", {{"line", line}, {"file", said->second.path}}}});
            });
        }
    }
}

void Records::NoteNamed(const std::vector<Field>& fields, const Json::ObjectView& data, const Use& from) {
    VisitValues(fields, data, [&](const Field& field, const Json::Value& value, const std::string& member) {
        if (field.type != FieldType::Reference) return;
        if (const auto name = value.AsString()) named_.push_back({field.list, field.byFile, std::string(*name), {from.path, from.object, member}});
    });
}

void Records::NoteScene(const std::string& scene) {
    const File& file = FileAt(scene);
    if (!file.content) return SayNoFile(scene, file, Severity::Warning, {.path = scene});
    // Only the outer form of a scene is needed; what is wrong with one is the level workspace's to say.
    const auto things = detail::RequireArray(file.content->Data(), "objects", "");
    if (!things) {
        problems_.push_back({.severity = Severity::Warning, .path = scene, .message = Phrase{"records.unread", {{"file", scene}}},
                             .detail = Base::Describe(things.error())});
        return;
    }
    VisitThings(*things, project_->description, [&](const std::uint64_t id, const Kind& kind, const Json::Value data) {
        NoteNamed(kind.fields, *data.AsObject(), {scene, id, {}});
    });
}

bool Records::IsScene(const std::string_view path) const {
    return std::ranges::any_of(project_->maps, [&](const MapEntry& map) { return map.scene == path; });
}

Problems Records::WrongInScene(const std::string_view scene) const {
    const auto file = files_.find(scene);
    if (!IsScene(scene) || file == files_.end() || !file->second.content) return {};
    const auto things = detail::RequireArray(file->second.content->Data(), "objects", "");
    if (!things) return {};
    Problems wrong;
    VisitThings(*things, project_->description, [&](const std::uint64_t id, const Kind& kind, const Json::Value data) {
        for (Problem& problem : CheckValues(kind.fields, *data.AsObject(), lists_, At())) {
            problem.path = scene;
            problem.object = id;
            wrong.push_back(std::move(problem));
        }
    });
    return wrong;
}

std::optional<Records::Thing> Records::ThingAt(const std::string_view scene, const std::uint64_t id) const {
    const auto file = files_.find(scene);
    if (file == files_.end() || !file->second.content) return std::nullopt;
    const auto things = detail::RequireArray(file->second.content->Data(), "objects", "");
    std::optional<Thing> found;
    if (!things) return found;
    VisitThings(*things, project_->description, [&](const std::uint64_t one, const Kind& kind, const Json::Value data) {
        if (one == id && !found) found = Thing{&kind, data};
    });
    return found;
}

std::vector<std::string> Records::NamedIn(const std::string_view path, const std::optional<std::uint64_t> object,
                                          const std::string_view under) const {
    std::vector<std::string> files;
    for (const Named& named : named_) {
        const std::string_view member = named.where.member;
        const bool isUnder = under.empty() || (member.starts_with(under) && (member.size() == under.size() || member[under.size()] == '.' || member[under.size()] == '['));
        if (named.where.path != path || named.where.object != object || !isUnder) continue;
        if (const Entry* const entry = Find(named.list, named.value, named.byFile)) files.push_back(entry->path);
    }
    return files;
}

const std::vector<Entry>* Records::Of(const std::string_view kind) const noexcept {
    const auto found = entries_.find(kind);
    return found == entries_.end() ? nullptr : &found->second;
}

const Entry* Records::Find(const std::string_view kind, const std::string_view value, const bool byFile) const noexcept {
    const std::vector<Entry>* const entries = Of(kind);
    if (entries == nullptr || value.empty()) return nullptr;
    const auto found = std::ranges::find(*entries, value, byFile ? &Entry::name : &Entry::id);
    return found == entries->end() ? nullptr : &*found;
}

RecordAt Records::At() const {
    return [this](const std::string& list, const bool byFile, const std::string_view value) -> std::optional<Json::ObjectView> {
        const Entry* const entry = Find(list, value, byFile);
        return entry == nullptr || !entry->content ? std::nullopt : std::optional(entry->content->Data());
    };
}

const Entry* Records::EntryAt(const std::string_view path) const noexcept {
    for (const RecordKind& kind : Kinds().records) {
        const std::vector<Entry>* const entries = Of(kind.name);
        if (entries == nullptr) continue;
        if (const auto entry = std::ranges::find(*entries, path, &Entry::path); entry != entries->end()) return &*entry;
    }
    return nullptr;
}

std::string Records::TitleOf(const Entry& entry) const {
    std::string title = OwnTitle(entry);
    const auto& by = entry.kind->titleOf;
    const std::vector<Entry>* const others = by ? Of(by->record) : nullptr;
    if (title.empty() && others != nullptr) {
        for (const Use& use : UsesOf(entry)) {
            const auto other = std::ranges::find(*others, use.path, &Entry::path);
            if (use.member != by->field || other == others->end()) continue;
            title = OwnTitle(*other);
            break;
        }
    }
    if (!title.empty()) return title;
    return entry.id.empty() ? entry.name : entry.id;
}

std::vector<Use> Records::UsesOf(const Entry& entry) const {
    std::vector<Use> uses;
    for (const Named& named : named_) {
        const std::string& value = named.byFile ? entry.name : entry.id;
        if (named.list == entry.kind->name && !value.empty() && named.value == value) uses.push_back(named.where);
    }
    return uses;
}

namespace {

// A number the description allows there; none when it does not, or when there is none.
std::optional<double> NumberAt(const Records& records, const Entry& in, const std::string& place) {
    const Json::Value root = in.content->Root();
    const Field* const of = FindField(in.kind->fields, root, place);
    const auto value = FindValue(root, place);
    if (of == nullptr || !value || !CheckValue(*of, *value, records.Lists()).empty()) return std::nullopt;
    const auto written = value->AsDouble();
    return written ? std::optional(*written) : std::nullopt;
}

} // namespace

std::optional<double> GroupVolume(const Records& records, const std::string& group) {
    const auto& groups = records.Kinds().soundGroups;
    if (!groups) return 1;
    const std::vector<Entry>* const files = records.Of(groups->record);
    return files != nullptr && files->front().content ? NumberAt(records, files->front(), groups->field + "." + group) : std::nullopt;
}

Listened ListenTo(const Records& records, const Entry& entry, const Field& field, const std::string_view member) {
    const std::string beside(member.substr(0, member.rfind('.') + 1));
    const auto volume = NumberAt(records, entry, beside + field.listen->volume);
    if (!volume) return {.silent = "data.bad_volume"};
    const auto named = FindValue(entry.content->Root(), beside + field.listen->group);
    const auto name = named ? named->AsString() : Json::JsonResult<std::string_view>(std::string_view());
    const auto size = name ? GroupVolume(records, std::string(*name)) : std::nullopt;
    if (!size && records.Kinds().soundGroups) return {.silent = "data.group_silent"};
    return {.gain = *volume * size.value_or(1)};
}

} // namespace editor::data
