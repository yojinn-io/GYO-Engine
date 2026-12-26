#include "editor/level/Level.hpp"

#include "editor/foundation/Files.hpp"
#include "editor/foundation/JsonRead.hpp"

#include "LevelWordsText.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Writer.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace editor::level {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
using Object = std::shared_ptr<const SceneObject>;

// To a tenth of a millimetre, and angles as the files have them (-1.5707963): turned a quarter and back, a thing's line
// is what it was.
constexpr double kPlaces = 1e4;
constexpr double kAnglePlaces = 1e7;

double Rounded(const double value, const double places) {
    return std::round(value * places) / places + 0.0; // no -0.0
}

std::string TextOfPlace(const Three& at) {
    std::string text;
    Json::Writer writer(text);
    writer.BeginArray();
    for (const double number : at) writer.Double(number);
    writer.EndArray();
    GYO_ASSERT(writer.Finish().has_value());
    return text;
}

std::string TextOfAngle(const double angle) {
    std::string text;
    Json::Writer writer(text);
    writer.Double(angle);
    GYO_ASSERT(writer.Finish().has_value());
    return text;
}

const Field* FieldAt(const Kind& kind, const std::string_view path) {
    const std::vector<Field>* fields = &kind.fields;
    for (std::string_view rest = path;;) {
        const std::size_t dot = rest.find('.');
        const auto field = std::ranges::find(*fields, rest.substr(0, dot), &Field::name);
        if (field == fields->end()) return nullptr;
        if (dot == std::string_view::npos) return &*field;
        fields = &field->fields;
        rest.remove_prefix(dot + 1);
    }
}

Error UnknownOne(std::string message, std::string detail) {
    return Error::Make(ErrorCode::Unknown, std::move(message), std::move(detail));
}

} // namespace

const Words& AllWords() {
    static const Words words = [] {
        const auto own = Words::Parse(detail::LevelWordsText());
        GYO_ASSERT(own.has_value()); // part of the program, as the foundation's
        auto both = Words::Foundation().With(*own);
        GYO_ASSERT(both.has_value());
        return std::move(*both);
    }();
    return words;
}

Level::Level(std::shared_ptr<const Project> project, Workspace workspace, MapEntry map, Solid solid, SceneFile file,
             const FileVersion base, const bool fromDraft)
    : project_(std::move(project)), workspace_(std::move(workspace)), map_(std::move(map)), solid_(std::move(solid)),
      file_(std::move(file)), base_(base), fromDraft_(fromDraft), history_(file_.Objects(), !fromDraft) {}

Result<Level> Level::Open(std::shared_ptr<const Project> project, Workspace workspace, const std::string_view map) {
    const auto entry = std::ranges::find(project->maps, map, &MapEntry::id);
    if (entry == project->maps.end()) return Base::Err(UnknownOne("the game has no such map", std::string(map)));
    if (!entry->scene) return Base::Err(UnknownOne("the map names no scene file, so nothing can be placed in it", entry->file));
    auto solid = ReadSolid(*project, *entry);
    if (!solid) return Base::Err(std::move(solid).error());
    const auto text = ReadText(project->PathOf(*entry->scene));
    if (!text) return Base::Err(text.error());
    auto file = SceneFile::Read(*text);
    if (!file) return Base::Err(std::move(file).error());
    const auto draft = workspace.Read(KeptKind::Draft, *entry->scene);
    if (!draft) return Base::Err(draft.error());
    FileVersion base = VersionOf(*text);
    if (*draft) {
        auto kept = SceneFile::Read((*draft)->text);
        if (!kept) return Base::Err(std::move(kept).error());
        kept->UseMarksOf(*file);
        file = std::move(kept);
        base = (*draft)->base;
    }
    return Level(std::move(project), std::move(workspace), *entry, std::move(*solid), std::move(*file), base, draft->has_value());
}

Result<Object> Level::Find(const std::uint64_t id) const {
    auto object = Objects().Find(id);
    if (!object) return Base::Err(UnknownOne("the map has no such object", std::to_string(id)));
    return object;
}

Result<Object> Level::Placed(const SceneObject& object, const Placement& place) const {
    const Kind* kind = project_->description.FindKind(object.Kind());
    if (kind == nullptr) return Base::Err(UnknownOne("the game's description has no such kind", object.Kind()));
    std::string text = object.Text();
    const auto write = [&](const std::string& member, const std::string& value) -> Result<void> {
        auto changed = detail::WithMember(text, "data." + member, value);
        if (!changed) return Base::Err(std::move(changed).error());
        text = std::move(*changed);
        return {};
    };
    // What is not another number stays as it was written.
    const auto now = PlaceOf(*kind, object.Data());
    Three at = place.at;
    for (double& number : at) number = Rounded(number, kPlaces);
    if (!now || now->at != at) {
        if (auto written = write(kind->at, TextOfPlace(at)); !written) return Base::Err(std::move(written).error());
    }
    if (place.yaw) {
        const double yaw = Rounded(*place.yaw, kAnglePlaces);
        if (!now || now->yaw != yaw) {
            if (auto written = write(kind->yaw, TextOfAngle(yaw)); !written) return Base::Err(std::move(written).error());
        }
    }
    auto placed = SceneObject::Read(std::move(text), std::to_string(object.Id()));
    if (!placed) return placed;
    const auto box = BoxOf(*kind, (*placed)->Data());
    if (box && !solid_.Fits(*box)) {
        return Base::Err(Error::Make(ErrorCode::CannotPlace, "it would be in a wall or in the ground", TextOfPlace(at)));
    }
    return placed;
}

Result<std::uint64_t> Level::Append(const std::string_view kind, const std::string_view data, const Placement& place) {
    const auto id = file_.NextId(project_->description, Objects(), kind);
    if (!id) return Base::Err(Error::Make(ErrorCode::CannotPlace, "there is no id left", std::string(kind)));
    std::string text;
    Json::Writer writer(text);
    writer.BeginObject();
    writer.Key("id");
    writer.Uint(*id);
    writer.Key("set");
    writer.String(kind);
    writer.Key("data");
    const auto values = Json::Parse(data);
    GYO_ASSERT(values.has_value()); // written by this editor, or read before
    Json::WriteValue(writer, values->Root());
    writer.EndObject();
    if (auto finished = writer.Finish(); !finished) {
        return Base::Err(detail::Invalid("the object cannot be written", Base::CauseDetail(finished.error(), kind)));
    }
    const auto made = SceneObject::Read(std::move(text), std::to_string(*id));
    if (!made) return Base::Err(made.error());
    auto placed = Placed(**made, place);
    if (!placed) return Base::Err(std::move(placed).error());
    Scene next = Objects();
    next.objects.push_back(std::move(*placed));
    history_.Commit(std::move(next));
    return *id;
}

void Level::Replace(const std::uint64_t id, Object object) {
    Scene next = Objects();
    *std::ranges::find(next.objects, id, [](const Object& one) { return one->Id(); }) = std::move(object);
    history_.Commit(std::move(next));
}

Result<std::uint64_t> Level::Add(const std::string_view kind, const Placement& place) {
    const Kind* known = project_->description.FindKind(kind);
    if (known == nullptr) return Base::Err(UnknownOne("the game's description has no such kind", std::string(kind)));
    const auto data = NewValues(*known, place, project_->lists);
    if (!data) return Base::Err(data.error());
    return Append(kind, *data, place);
}

Result<std::uint64_t> Level::Copy(const std::uint64_t id, const Placement& place) {
    const auto object = Find(id);
    if (!object) return Base::Err(object.error());
    // The members around the data are the original's own: what refers to it does not refer to the copy.
    return Append((*object)->Kind(), detail::TextOf(*(*object)->Root().AsObject()->Find("data")), place);
}

Result<void> Level::Move(const std::uint64_t id, const Placement& place) {
    const auto object = Find(id);
    if (!object) return Base::Err(object.error());
    auto placed = Placed(**object, place);
    if (!placed) return Base::Err(std::move(placed).error());
    Replace(id, std::move(*placed));
    return {};
}

Result<void> Level::Set(const std::uint64_t id, const std::string_view field, const std::string_view value) {
    const auto object = Find(id);
    if (!object) return Base::Err(object.error());
    const Kind* kind = project_->description.FindKind((*object)->Kind());
    if (kind == nullptr) return Base::Err(UnknownOne("the game's description has no such kind", (*object)->Kind()));
    if (FieldAt(*kind, field) == nullptr) return Base::Err(UnknownOne("the kind has no such field", std::string(field)));
    auto text = detail::WithMember((*object)->Text(), "data." + std::string(field), value == "null" ? "" : value);
    if (!text) return Base::Err(std::move(text).error());
    auto changed = SceneObject::Read(std::move(*text), std::to_string(id));
    if (!changed) return Base::Err(std::move(changed).error());
    Replace(id, std::move(*changed));
    return {};
}

Result<void> Level::Remove(const std::uint64_t id) {
    if (const auto object = Find(id); !object) return Base::Err(object.error());
    Scene next = Objects();
    std::erase_if(next.objects, [&](const Object& one) { return one->Id() == id; });
    history_.Commit(std::move(next));
    return {};
}

Problems Level::Check(const Scene& scene) const {
    Problems problems;
    for (const Object& object : scene.objects) {
        const Kind* kind = project_->description.FindKind(object->Kind());
        if (kind == nullptr) continue; // the description may be older than the game, which will say
        Problems found = CheckValues(kind->fields, object->Data(), project_->lists);
        const auto box = BoxOf(*kind, object->Data());
        if (box && !solid_.Fits(*box)) {
            found.push_back({.severity = Severity::Warning, .member = kind->at, .message = Phrase{"level.in_wall", {}}});
        }
        for (Problem& problem : found) {
            problem.path = *map_.scene;
            problem.object = object->Id();
            problems.push_back(std::move(problem));
        }
    }
    return problems;
}

Result<Candidate> Level::Written() const {
    auto text = file_.Write(Objects());
    if (!text) return Base::Err(std::move(text).error());
    return Candidate{*map_.scene, std::move(*text)};
}

Result<void> Level::Save(PendingSave::Ask ask, const PendingSave::Clock::time_point now) {
    if (saving_) return Base::Err(Error::Make(ErrorCode::Busy, "the save before this one goes on"));
    const History<Scene>::Step& step = history_.Last();
    auto text = file_.Write(step.state);
    if (!text) return Base::Err(std::move(text).error());
    auto save = PendingSave::Begin(workspace_, {*map_.scene, project_->PathOf(*map_.scene), {*text, base_}}, Check(step.state), std::move(ask), now);
    if (!save) return Base::Err(std::move(save).error());
    saving_ = Taken{std::move(*save), step, std::move(*text)};
    return {};
}

std::optional<Result<SaveOutcome>> Level::PollSave(const PendingSave::Clock::time_point now) {
    if (!saving_) return std::nullopt;
    auto outcome = saving_->save.Poll(now);
    if (!outcome) return std::nullopt;
    if (*outcome && (*outcome)->state == SaveState::Saved) {
        file_.Saved(saving_->step.state, std::move(saving_->text));
        history_.MarkSaved(saving_->step.number);
        base_ = (*outcome)->base;
        fromDraft_ = false;
    }
    saving_.reset();
    return outcome;
}

} // namespace editor::level
