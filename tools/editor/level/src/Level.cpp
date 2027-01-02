#include "editor/level/Level.hpp"

#include "editor/foundation/Files.hpp"
#include "editor/foundation/JsonRead.hpp"
#include "editor/level/MapShape.hpp"
#include "editor/level/Spawns.hpp"

#include "LevelWordsText.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Writer.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <utility>

namespace editor::level {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;
using Object = std::shared_ptr<const SceneObject>;

// How large one who starts is shown where the game does not say: it is to be seen and taken hold of.
constexpr PlayerSize kSomeone{.height = 1.8, .radius = 0.3};
constexpr Three kStartColor{0.16, 0.62, 0.68};
constexpr std::string_view kStartKind = "map.spawns"; // no name a game's kind can have

// Of a route's point, for what is said about it: how large it is that goes there only the game knows.
constexpr Math::Vec3 kPointHalf{0.05F, 0.25F, 0.05F};

Kind KindOfStartsFor(const PlayerSize& player) {
    const auto [height, radius] = player;
    Kind kind;
    kind.kind = kStartKind;
    for (const auto& [language, into] : {std::pair{Language::Japanese, &kind.label.ja}, {Language::English, &kind.label.en}}) *into = AllWords().Text("spawn.name", language);
    kind.icon = "spawn";
    kind.at = kSpawnAt;
    kind.yaw = kSpawnYaw;
    kind.box = {.size = Three{2 * radius, height, 2 * radius}, .pivot = {0.5, 0, 0.5}, .color = kStartColor};
    return kind;
}

Object StartAt(const std::uint64_t id, const Placement& place) {
    std::string text = "{\"id\":" + std::to_string(id) + R"(,"set":")" + std::string(kStartKind) + R"(","data":)" + *WithPlace(R"({"yaw":0})", place) + "}";
    auto start = SceneObject::Read(std::move(text), "", id);
    GYO_ASSERT(start.has_value());
    return std::move(*start);
}

Error UnknownOne(std::string message, std::string detail) {
    return Error::Make(ErrorCode::Unknown, std::move(message), std::move(detail));
}

Result<const MapEntry*> MapWithScene(const Project& project, const std::string_view map) {
    const auto entry = std::ranges::find(project.maps, map, &MapEntry::id);
    if (entry == project.maps.end()) return Base::Err(UnknownOne("the game has no such map", std::string(map)));
    if (!entry->scene) return Base::Err(UnknownOne("the map names no scene file, so nothing can be placed in it", entry->file));
    return &*entry;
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
             const FileVersion base, const FileVersion draft)
    : project_(std::move(project)), workspace_(std::move(workspace)), map_(std::move(map)), startKind_(KindOfStartsFor(project_->player.value_or(kSomeone))), solid_(std::move(solid)),
      file_(std::move(file)), base_(base), history_(file_.Objects(), !draft), backup_(Workspace::OneMoreOf(*map_.scene)) {
    if (draft) draft_ = Drafted{history_.Last().number, draft};
}

Result<Level> Level::Open(std::shared_ptr<const Project> project, Workspace workspace, const std::string_view map) {
    const auto entry = MapWithScene(*project, map); // before its files are read: there may be much of them
    if (!entry) return Base::Err(entry.error());
    const auto shape = ReadShape(*project, **entry);
    if (!shape) return Base::Err(shape.error());
    return Open(std::move(project), std::move(workspace), map, SolidOf(*shape));
}

Result<Level> Level::Open(std::shared_ptr<const Project> project, Workspace workspace, const std::string_view map, Solid walls) {
    const auto found = MapWithScene(*project, map);
    if (!found) return Base::Err(found.error());
    const MapEntry* const entry = *found;
    const auto text = ReadText(project->PathOf(*entry->scene));
    if (!text) return Base::Err(text.error());
    auto file = SceneFile::Read(*text);
    if (!file) return Base::Err(std::move(file).error());
    const auto draft = workspace.Read(KeptKind::Draft, *entry->scene);
    if (!draft) return Base::Err(draft.error());
    FileVersion base = VersionOf(*text);
    FileVersion version = *draft ? VersionOf((*draft)->text) : FileVersion{};
    if (version && (version == base || version == (*draft)->base)) {
        // Already in the game's file, or without a change of its own: its save did not get to its end. Left there, it
        // would be another's once the file changes; if it cannot go, the map opens all the same.
        static_cast<void>(workspace.Drop(KeptKind::Draft, *entry->scene));
        version.reset();
    }
    if (version) {
        auto kept = SceneFile::Read((*draft)->text);
        if (!kept) return Base::Err(std::move(kept).error());
        kept->UseMarksOf(*file);
        file = std::move(kept);
        base = (*draft)->base;
    }
    Level level(std::move(project), std::move(workspace), *entry, std::move(walls), std::move(*file), base, version);
    for (const std::string& name : level.workspace_.AllOf(KeptKind::Backup, *level.map_.scene)) {
        auto left = level.workspace_.Read(KeptKind::Backup, name);
        if (!left) {
            level.unread_.push_back(level.workspace_.PathOf(KeptKind::Backup, name));
        } else if (*left) {
            const FileVersion kept = VersionOf((*left)->text);
            // What is open has it all, or it has no change of its own.
            if (kept == (version ? version : base) || kept == (*left)->base) static_cast<void>(level.workspace_.Drop(KeptKind::Backup, name));
            else level.left_.push_back({name, std::move(**left)});
        }
    }
    return level;
}

void Level::Use(std::shared_ptr<const Project> project) {
    project_ = std::move(project);
    startKind_ = KindOfStartsFor(project_->player.value_or(kSomeone));
}

void Level::UseMap(MapEntry map, const bool canMove) {
    map_ = std::move(map);
    starts_.clear();
    for (std::size_t i = 0; canMove && i < map_.spawns.size(); ++i) starts_.push_back(StartAt(IdOfStart(i), map_.spawns[i]));
}

Object Level::Thing(const std::uint64_t id) const {
    const auto start = StartOf(id);
    if (!start) return Objects().Find(id);
    return *start < starts_.size() ? starts_[*start] : nullptr;
}

std::vector<Object> Level::Things() const {
    std::vector<Object> things = Objects().objects;
    things.insert(things.end(), starts_.begin(), starts_.end());
    return things;
}

const Kind* Level::KindOf(const SceneObject& thing) const {
    return StartOf(thing.Id()) ? &startKind_ : project_->description.FindKind(thing.Kind());
}

Result<Object> Level::Find(const std::uint64_t id) const {
    auto object = Objects().Find(id);
    if (!object) return Base::Err(UnknownOne("the map has no such object", std::to_string(id)));
    return object;
}

Result<Object> Level::PutAt(const SceneObject& object, const Placement& place, const double turn) const {
    const Kind* kind = KindOf(object);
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
    const auto [at, yaw] = AsWritten(place);
    if (!std::ranges::all_of(at, IsInReach) || !IsInReach(yaw.value_or(0))) {
        return Base::Err(Error::Make(ErrorCode::CannotPlace, "no map is that large", std::to_string(object.Id())));
    }
    if (StartOf(object.Id())) return StartAt(object.Id(), {at, yaw ? yaw : now->yaw});
    const bool isMoved = !now || (now->at != at && now->at != place.at);
    if (isMoved) {
        if (auto written = write(kind->at, TextOfPlace(at)); !written) return Base::Err(std::move(written).error());
    }
    if (now) {
        auto taken = WithPointsMoved(*project_, object, std::move(text), now->at, isMoved ? at : now->at, turn);
        if (!taken) return Base::Err(std::move(taken).error());
        text = std::move(*taken);
    }
    if (yaw && (!now || (now->yaw != yaw && now->yaw != place.yaw))) {
        if (auto written = write(kind->yaw, TextOfAngle(*yaw)); !written) return Base::Err(std::move(written).error());
    }
    return SceneObject::Read(std::move(text), std::to_string(object.Id()));
}

std::optional<ObjectBox> Level::BoxOf(const SceneObject& object) const {
    const Kind* kind = KindOf(object);
    return kind != nullptr ? level::BoxOf(*kind, object.Data()) : std::nullopt;
}

bool Level::Fits(const SceneObject& object) const {
    if (StartOf(object.Id())) return solid_.Fits(StarterAt(project_->player.value_or(PlayerSize{}), ToVec3(PlaceOf(startKind_, object.Data())->at)));
    const auto box = BoxOf(object);
    return !box || solid_.Fits(*box);
}

Result<Object> Level::Placed(const SceneObject& object, const Placement& place, const double turn) const {
    auto placed = PutAt(object, place, turn);
    if (placed && !Fits(**placed)) {
        return Base::Err(Error::Make(ErrorCode::CannotPlace, "it would be in a wall or in the ground", TextOfPlace(place.at)));
    }
    return placed;
}

Result<Object> Level::Made(const std::string_view kind, const std::string_view data, Scene all) const {
    // What a save has taken may be in the game's file before it says so.
    if (saving_) std::ranges::copy(saving_->step.state.objects, std::back_inserter(all.objects));
    const auto id = file_.NextId(project_->description, all, kind);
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
    return SceneObject::Read(std::move(text), std::to_string(*id));
}

Result<Object> Level::NewOne(const std::string_view kind, const Placement& place) const {
    const Kind* known = project_->description.FindKind(kind);
    if (known == nullptr) return Base::Err(UnknownOne("the game's description has no such kind", std::string(kind)));
    const auto data = NewValues(*known, AsWritten(place), project_->lists, project_->recordAt);
    return data ? Made(kind, *data, Objects()) : Base::Err(data.error());
}

Result<std::vector<Object>> Level::CopiesOf(const std::span<const std::uint64_t> ids) const {
    std::vector<Object> copies;
    Scene all = Objects();
    std::size_t starts = starts_.size();
    for (const std::uint64_t id : ids) {
        if (const Object start = StartOf(id) ? Thing(id) : nullptr) {
            copies.push_back(StartAt(IdOfStart(starts++), *PlaceOf(startKind_, start->Data())));
            continue;
        }
        const auto object = Find(id);
        if (!object) return Base::Err(object.error());
        // The members around the data are not all the copy's: LinkCopies says which links are.
        auto copy = Made((*object)->Kind(), detail::TextOf(*(*object)->Root().AsObject()->Find("data")), all);
        if (!copy) return Base::Err(std::move(copy).error());
        all.objects.push_back(*copy);
        copies.push_back(std::move(*copy));
    }
    return copies;
}

Result<std::uint64_t> Level::Append(const Result<Object>& made, const Placement& place) {
    if (!made) return Base::Err(made.error());
    auto placed = Placed(**made, place);
    if (!placed) return Base::Err(std::move(placed).error());
    Scene next = Objects();
    next.objects.push_back(std::move(*placed));
    history_.Commit(std::move(next));
    return (*made)->Id();
}

void Level::Replace(const std::uint64_t id, Object object) {
    Scene next = Objects();
    *std::ranges::find(next.objects, id, [](const Object& one) { return one->Id(); }) = std::move(object);
    history_.Commit(std::move(next));
}

Result<std::uint64_t> Level::Add(const std::string_view kind, const Placement& place) {
    return Append(NewOne(kind, place), place);
}

Result<std::uint64_t> Level::Copy(const std::uint64_t id, const Placement& place, const double turn) {
    auto copies = CopiesOf({&id, 1});
    if (!copies) return Base::Err(std::move(copies).error());
    auto placed = Placed(*copies->front(), place, turn);
    if (!placed) return Base::Err(std::move(placed).error());
    const std::pair copied{id, (*placed)->Id()};
    Scene next = Objects();
    next.objects.push_back(std::move(*placed));
    history_.Commit(WithCopiedLinks(project_->description, next, {&copied, 1}));
    return copied.second;
}

Result<void> Level::Move(const std::uint64_t id, const Placement& place, const double turn) {
    const auto object = Find(id);
    if (!object) return Base::Err(object.error());
    auto placed = Placed(**object, place, turn);
    if (!placed) return Base::Err(std::move(placed).error());
    Replace(id, std::move(*placed));
    return {};
}

Result<void> Level::Set(const std::uint64_t id, const std::string_view field, const std::string_view value) {
    const auto object = Find(id);
    if (!object) return Base::Err(object.error());
    const Kind* kind = project_->description.FindKind((*object)->Kind());
    if (kind == nullptr) return Base::Err(UnknownOne("the game's description has no such kind", (*object)->Kind()));
    const Field* known = FindField(kind->fields, *(*object)->Root().AsObject()->Find("data"), field);
    if (known == nullptr) return Base::Err(UnknownOne("the kind has no such field", std::string(field)));
    if (known->type == FieldType::Raw) return Base::Err(UnknownOne("the editor does not know what the field holds", std::string(field)));
    const auto given = Json::Parse(value);
    if (!given) return Base::Err(detail::Invalid("not a JSON value", Base::CauseDetail(given.error(), field)));
    const bool isNull = given->Root().GetKind() == Json::Kind::Null;
    auto text = detail::WithMember((*object)->Text(), "data." + std::string(field), isNull ? std::nullopt : std::optional(value));
    if (!text) return Base::Err(std::move(text).error());
    // Its route goes along, however it is moved.
    const auto to = detail::ThreeNumbers(given->Root());
    if (const auto from = field == kind->at && to ? PlaceOf(*kind, (*object)->Data()) : std::nullopt) {
        text = WithPointsMoved(*project_, **object, std::move(*text), from->at, *to, 0);
        if (!text) return Base::Err(std::move(text).error());
    }
    auto changed = SceneObject::Read(std::move(*text), std::to_string(id));
    if (!changed) return Base::Err(std::move(changed).error());
    Replace(id, std::move(*changed));
    return {};
}

Result<void> Level::ChangeRoute(const std::uint64_t id, const RouteEdit& edit) {
    const auto object = Find(id);
    if (!object) return Base::Err(object.error());
    auto changed = WithRoute(*project_, Objects(), **object, edit);
    if (!changed) return Base::Err(std::move(changed).error());
    if ((*changed)->Text() == (*object)->Text()) return {};
    Replace(id, std::move(*changed));
    return {};
}

LinkNote Level::Take(Linked linked) {
    history_.Commit(std::move(linked.scene));
    return std::move(linked.note);
}

Result<LinkNote> Level::Remove(const std::uint64_t id) {
    if (const auto object = Find(id); !object) return Base::Err(object.error());
    return Take(Without(project_->description, Objects(), id));
}

Result<LinkNote> Level::Connect(const std::uint64_t from, const std::uint64_t to, const std::optional<LinkAct>& act, const Link* const instead) {
    auto linked = Connected(project_->description, Objects(), from, to, act, instead);
    if (!linked) return Base::Err(std::move(linked).error());
    return Take(std::move(*linked));
}

Result<LinkNote> Level::Disconnect(const std::uint64_t from, const std::string_view at) {
    auto linked = Disconnected(project_->description, Objects(), from, at);
    if (!linked) return Base::Err(std::move(linked).error());
    return Take(std::move(*linked));
}

void Level::LinkCopies(const std::span<const std::pair<std::uint64_t, std::uint64_t>> copies) {
    history_.Commit(WithCopiedLinks(project_->description, Objects(), copies));
}

bool Level::IsOnMap(const Math::Vec3 point) const {
    return point.x >= 0 && point.z >= 0 && (!map_.width || point.x <= *map_.width) && (!map_.depth || point.z <= *map_.depth);
}

std::optional<Math::Vec3> Level::StandingBy(const Math::Vec3 point) const {
    constexpr int kSteps = 8; // to each side
    constexpr float kStep = 0.25F;
    // The ground a point lies on is under this.
    constexpr float kOver = 0.1F;
    // What Fits lets pass, and the game may not.
    constexpr float kApart = 0.002F;
    std::vector<ObjectBox> things;
    for (const Object& object : Objects().objects) {
        if (const auto box = BoxOf(*object)) things.push_back(*box);
    }
    std::vector<Math::Vec3> aside;
    for (int x = -kSteps; x <= kSteps; ++x) {
        for (int z = -kSteps; z <= kSteps; ++z) {
            if (x * x + z * z <= kSteps * kSteps) aside.push_back(Math::Vec3{static_cast<float>(x), 0, static_cast<float>(z)} * kStep);
        }
    }
    std::ranges::stable_sort(aside, {}, [](const Math::Vec3 by) { return Math::Dot(by, by); });
    // Without its size the point itself is looked at, and the game sees to the rest.
    const PlayerSize player = project_->player.value_or(PlayerSize{});
    const Math::Vec3 half{static_cast<float>(player.radius), static_cast<float>(player.height) / 2, static_cast<float>(player.radius)};
    std::optional<Math::Vec3> nearest;
    float farthest = std::numeric_limits<float>::infinity();
    for (const Math::Vec3 by : aside) {
        if (Math::Length(by) >= farthest) break;
        const auto foot = solid_.GroundAt({point + by + Math::Vec3{0, kOver, 0}, {0, -1, 0}});
        if (!foot || !IsOnMap(*foot - half) || !IsOnMap(*foot + half)) continue;
        if (Math::Length(*foot - point) >= farthest) continue;
        const ObjectBox body = BodyAt(player, *foot, kApart);
        const Solid person({{body.center - body.half, body.center + body.half}}, std::nullopt);
        if (!solid_.Fits(body) || !std::ranges::all_of(things, [&](const ObjectBox& thing) { return person.Fits(thing); })) continue;
        nearest = foot;
        farthest = Math::Length(*foot - point);
    }
    return nearest;
}

Problems Level::Check(const Scene& scene) const {
    Problems problems;
    for (const Object& object : scene.objects) {
        const Kind* kind = project_->description.FindKind(object->Kind());
        if (kind == nullptr) continue; // the description may be older than the game, which will say
        Problems found = CheckValues(kind->fields, object->Data(), project_->lists, project_->recordAt);
        const auto look = [&](const ObjectBox& box, const std::string& member) {
            const auto warn = [&](const char* word) {
                found.push_back({.severity = Severity::Warning, .member = member, .message = Phrase{word, {}}});
            };
            if (!solid_.Fits(box)) warn("level.in_wall");
            else if (!IsOnMap(box.center)) warn("level.off_map");
            else if (!solid_.Holds(box)) warn("level.in_air");
        };
        if (const auto box = BoxOf(*object)) look(*box, kind->at);
        if (const auto route = RouteOf(*project_, *object)) {
            for (std::size_t i = 0; i < route->points.size(); ++i) look({ToVec3(route->points[i]) + Math::Vec3{0, kPointHalf.y, 0}, kPointHalf, 0}, PlaceOfPoint(*kind->route, i));
        }
        for (Problem& problem : found) {
            problem.path = *map_.scene;
            problem.object = object->Id();
            problems.push_back(std::move(problem));
        }
    }
    Grounds grounds{.walls = solid_, .player = project_->player.value_or(PlayerSize{})};
    if (map_.width) grounds.width = static_cast<float>(*map_.width);
    if (map_.depth) grounds.depth = static_cast<float>(*map_.depth);
    if (map_.killHeight) grounds.killHeight = static_cast<float>(*map_.killHeight);
    for (std::size_t i = 0; i < map_.spawns.size(); ++i) {
        const char* const why = WhyNoStart(grounds, map_.spawns[i].at);
        if (why == nullptr) continue;
        problems.push_back({.severity = Severity::Warning, .path = map_.file, .member = detail::JoinPlace(kSpawns, i), .message = Phrase{why, {{"number", std::to_string(i + 1)}}}});
    }
    return problems;
}

KeptIn Level::WhereKept() const {
    if (draft_) return history_.IsAt(draft_->step) ? KeptIn::Draft : KeptIn::Nowhere;
    return history_.Unsaved() ? KeptIn::Nowhere : KeptIn::File;
}

Result<Candidate> Level::Written() const {
    auto text = file_.Write(history_.Last().state);
    if (!text) return Base::Err(std::move(text).error());
    return Candidate{*map_.scene, std::move(*text)};
}

Result<std::vector<SaveRequest>> Level::BeginSave() {
    const History<Scene>::Step& step = history_.Last();
    auto text = file_.Write(step.state);
    if (!text) return Base::Err(std::move(text).error());
    // A file that cannot be read is the save's to say, with the draft kept.
    const auto there = VersionOfFile(project_->PathOf(*map_.scene));
    const bool isInFile = there && *there == base_ && VersionOf(*text) == base_;
    if (isInFile) {
        // Only the draft from here goes: there may be one by the command line since.
        const auto draft = workspace_.Read(KeptKind::Draft, *map_.scene);
        if (draft_ && draft && *draft && VersionOf((*draft)->text) == draft_->version) {
            if (auto dropped = workspace_.Drop(KeptKind::Draft, *map_.scene); !dropped) return Base::Err(std::move(dropped).error());
        }
        draft_.reset();
    } else if (const auto theirs = TheirDraft(); theirs && theirs->text != *text) {
        return Base::Err(Error::Make(ErrorCode::ChangedOutside, "another draft of the map has been kept meanwhile", DraftPath()));
    }
    std::vector<SaveRequest> requests{{*map_.scene, {*text, base_}, isInFile}};
    saving_ = Taken{step, std::move(*text), isInFile, draft_};
    if (!isInFile) draft_ = Drafted{step.number, VersionOf(saving_->text)};
    return requests;
}

void Level::EndSave(const PendingSave::Outcomes* const outcomes) {
    if (!saving_) return;
    Taken taken = *std::exchange(saving_, std::nullopt);
    if (outcomes == nullptr) {
        // It may have been written before another's could not be.
        const auto kept = workspace_.Read(KeptKind::Draft, *map_.scene);
        const FileVersion version = VersionOf(taken.text);
        if (!taken.isInFile && kept && *kept && VersionOf((*kept)->text) == version) draft_ = Drafted{0, version}; // of no step here
        else draft_ = taken.draft;
        return;
    }
    GYO_ASSERT(taken.isInFile || outcomes->contains(*map_.scene)); // every one asked for has an end
    const auto outcome = OutcomeIn(*outcomes);
    if (outcome && outcome->state == SaveState::Saved) SavedAs(taken.step, std::move(taken.text), outcome->base);
}

Result<SaveOutcome> Level::OutcomeIn(const PendingSave::Outcomes& outcomes) const {
    const auto mine = outcomes.find(*map_.scene);
    return mine != outcomes.end() ? mine->second : SaveOutcome{SaveState::Saved, {"save.done", {}}, base_};
}

void Level::SavedAs(const History<Scene>::Step& step, std::string text, const FileVersion base) {
    file_.Saved(step.state, std::move(text));
    history_.MarkSaved(step.number);
    base_ = base;
    draft_.reset();
}

std::optional<Kept> Level::TheirDraft() const {
    // One that cannot be read is no version of the map.
    const auto draft = workspace_.Read(KeptKind::Draft, *map_.scene);
    if (!draft || !*draft) return std::nullopt;
    const FileVersion version = VersionOf((*draft)->text);
    // The file's own is what a save left that could not take its draft away.
    if (version == base_ || (draft_ && version == draft_->version)) return std::nullopt;
    return **draft;
}

bool Level::ChangedOutside() const {
    const auto there = VersionOfFile(project_->PathOf(*map_.scene));
    return there && *there != base_;
}

Result<std::optional<Level::Theirs>> Level::LookOutside() {
    const auto kept = workspace_.Read(KeptKind::Draft, *map_.scene);
    if (draft_ && kept && (!*kept || VersionOf((*kept)->text) != draft_->version)) draft_->step = 0; // of no step here
    auto draft = TheirDraft();
    auto text = draft ? Result<std::string>(std::move(draft->text)) : ReadText(project_->PathOf(*map_.scene));
    if (!text) return Base::Err(std::move(text).error());
    const FileVersion version = VersionOf(*text);
    if (!draft && version == base_) return std::nullopt;
    if (const auto mine = Written(); !draft && mine && mine->text == *text) {
        SavedAs(history_.Last(), std::move(*text), version);
        return std::nullopt;
    }
    const auto file = SceneFile::Read(*text);
    if (!file) return Base::Err(file.error());
    return Theirs{draft.has_value(), file->Objects()};
}

Result<std::string> Level::SetAside(const Kept& kept) const {
    const std::string name = *map_.scene + "." + std::to_string(*VersionOf(kept.text));
    if (auto done = workspace_.Keep(KeptKind::SetAside, name, kept); !done) return Base::Err(std::move(done).error());
    return workspace_.PathOf(KeptKind::SetAside, name);
}

Result<void> Level::KeepMine() {
    if (const auto theirs = TheirDraft()) {
        auto aside = SetAside(*theirs);
        if (!aside) return Base::Err(std::move(aside).error());
        aside_ = std::move(*aside);
        draft_ = Drafted{0, VersionOf(theirs->text)}; // of no step here
        return {};
    }
    const auto theirs = ReadTextIfPresent(project_->PathOf(*map_.scene));
    if (!theirs) return Base::Err(theirs.error());
    const FileVersion version = *theirs ? VersionOf(**theirs) : FileVersion{};
    if (version == base_) return {};
    if (*theirs) {
        auto aside = SetAside({**theirs, version});
        if (!aside) return Base::Err(std::move(aside).error());
        aside_ = std::move(*aside);
        // The ids they gave are used, also when what has them goes.
        if (const auto file = SceneFile::Read(**theirs)) file_.AddMarksOf(*file);
    }
    base_ = version;
    return {};
}

Result<Level> Level::TakeTheirs() const {
    const auto mine = Written();
    if (!mine) return Base::Err(mine.error());
    auto aside = SetAside({mine->text, base_});
    if (!aside) return Base::Err(std::move(aside).error());
    if (!TheirDraft()) {
        // Mine is the draft until there is one to take.
        const auto text = ReadText(project_->PathOf(*map_.scene));
        if (!text) return Base::Err(text.error());
        if (const auto file = SceneFile::Read(*text); !file) return Base::Err(file.error());
        if (auto dropped = workspace_.Drop(KeptKind::Draft, *map_.scene); !dropped) return Base::Err(std::move(dropped).error());
    }
    // Mine is set aside: the backup of it is not one that was left.
    if (backedUp_) static_cast<void>(workspace_.Drop(KeptKind::Backup, backup_));
    auto theirs = Open(project_, workspace_, map_.id, solid_);
    if (theirs) theirs->aside_ = std::move(*aside);
    return theirs;
}

Result<void> Level::BackUp(const PendingSave::Clock::time_point now) {
    if (WhereKept() != KeptIn::Nowhere) {
        unkeptSince_.reset();
        DropBackup();
        return {};
    }
    if (!unkeptSince_) unkeptSince_ = now;
    if (now - *unkeptSince_ < kBackupEvery) return {};
    unkeptSince_ = now;
    if (backedUp_ == StepNumber()) {
        // Another window may have taken it up.
        const auto there = VersionOfFile(workspace_.PathOf(KeptKind::Backup, backup_));
        if (there && *there) return {};
    }
    return BackUpNow();
}

Result<void> Level::BackUpNow() {
    auto text = Written();
    if (!text) return Base::Err(std::move(text).error());
    return KeepBackup({std::move(text->text), base_});
}

Result<void> Level::KeepBackup(const Kept& kept) {
    if (auto done = workspace_.Keep(KeptKind::Backup, backup_, kept); !done) return done;
    backedUp_ = StepNumber();
    return {};
}

void Level::DropBackup() {
    // One that stays is asked about the next time.
    if (std::exchange(backedUp_, std::nullopt)) static_cast<void>(workspace_.Drop(KeptKind::Backup, backup_));
}

Result<Kept> Level::ReadLeft() const {
    // The window it is of may have gone on since: the last there is of it goes away with the answer.
    auto now = workspace_.Read(KeptKind::Backup, left_.front().name);
    if (!now) return Base::Err(std::move(now).error());
    return *now ? std::move(**now) : left_.front().kept;
}

Result<void> Level::TakeUpLeft() {
    // It would end with a version for a document that is another by then.
    if (saving_) return Base::Err(Error::Make(ErrorCode::Busy, "a save goes on"));
    const auto left = ReadLeft();
    if (!left) return Base::Err(left.error());
    auto file = SceneFile::Read(left->text);
    if (!file) return Base::Err(std::move(file).error());
    if (WhereKept() != KeptIn::File) {
        const auto here = Written();
        if (!here) return Base::Err(here.error());
        auto aside = SetAside({here->text, base_});
        if (!aside) return Base::Err(std::move(aside).error());
        aside_ = std::move(*aside);
    }
    // Before the one that was left goes: there is always one of the two.
    if (auto done = KeepBackup(*left); !done) return done;
    file->AddMarksOf(file_);
    file_ = std::move(*file);
    history_ = History<Scene>(file_.Objects(), false);
    backedUp_ = StepNumber();
    base_ = left->base;
    if (draft_) draft_->step = 0; // of no step here
    DropLeft();
    return {};
}

Result<void> Level::SetLeftAside() {
    const auto left = ReadLeft();
    if (!left) return Base::Err(left.error());
    auto aside = SetAside(*left);
    if (!aside) return Base::Err(std::move(aside).error());
    aside_ = std::move(*aside);
    DropLeft();
    return {};
}

void Level::DropLeft() {
    static_cast<void>(workspace_.Drop(KeptKind::Backup, left_.front().name));
    left_.erase(left_.begin());
}

} // namespace editor::level
