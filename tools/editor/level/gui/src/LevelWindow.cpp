#include "editor/level/gui/LevelWindow.hpp"

#include "Models.hpp"

#include "editor/foundation/JsonRead.hpp"
#include "editor/foundation/gui/Icons.hpp"
#include "editor/level/Picking.hpp"
#include "editor/level/gui/RoutePanel.hpp"

#include "engine/base/Assert.hpp"
#include "engine/shell/ObjectText.hpp"

#include <misc/cpp/imgui_stdlib.h>

#include <imgui_internal.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <ranges>
#include <utility>

namespace editor::level::gui {
namespace {

namespace Base = GYO::Engine::Base;
namespace Gui = editor::gui;
namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace color = editor::gui::color;

constexpr float kLabelReach = 60.0F;
constexpr float kLabelRise = 6.0F; // over the thing, in pixels
constexpr float kDotApart = 14.0F; // from the name, to its middle
constexpr float kDotsApart = 26.0F; // where there are two
constexpr float kOverGround = 0.02F;
constexpr float kAskedWidth = 400.0F;
constexpr float kUnderFoot = 34.0F; // the plate of the held one, in pixels
// How long the arrows are, in parts of how far away they stand.
constexpr float kHandleSize = 0.13F;
constexpr ImU32 kChosenBehind = (color::kChosen & ~IM_COL32_A_MASK) | IM_COL32(0, 0, 0, 110); // a point of its route is
constexpr R::Color8 kArrowColor{250, 250, 250, 255};
constexpr R::Color8 kNoColor{160, 160, 160, 255};
constexpr R::Color8 kRefusedColor{225, 60, 50, 255};
// How long nothing changes before the game is asked, in seconds.
constexpr float kStill = 1.0F;

// A link of one's own.
bool CanBegin(const Kind& kind) { return !kind.events.empty() || kind.onOff; }

R::Color8 ColorOf(const Kind& kind, const Json::ObjectView& data) {
    std::optional<Three> rgb;
    if (const auto* fixed = std::get_if<Three>(&kind.box.color)) rgb = *fixed;
    else if (const auto value = data.Find(std::get<std::string>(kind.box.color))) rgb = detail::ThreeNumbers(*value);
    if (!rgb) return kNoColor;
    const auto part = [&](const std::size_t i) { return static_cast<std::uint8_t>(std::lround(std::clamp((*rgb)[i], 0.0, 1.0) * 255)); };
    return {part(0), part(1), part(2), 255};
}

Json::Value DataOf(const SceneObject& object) { return *object.Root().AsObject()->Find("data"); }

} // namespace

Result<LevelWindow> LevelWindow::Open(std::shared_ptr<const Project> project, Workspace workspace, const std::string& map) {
    const auto entry = std::ranges::find(project->maps, map, &MapEntry::id);
    if (entry == project->maps.end()) return Base::Err(Error::Make(ErrorCode::Unknown, "the game has no such map", map));
    auto shape = ReadShape(*project, *entry);
    if (!shape) return Base::Err(std::move(shape).error());
    const auto player = project->player;
    auto level = Level::Open(std::move(project), std::move(workspace), map, SolidOf(*shape));
    if (!level) return Base::Err(std::move(level).error());
    MapView view(std::move(*shape), level->Map(), player, level->Walls());
    return LevelWindow(Session{std::move(*level), {}}, std::move(view));
}

LevelWindow::LevelWindow(Session session, MapView view)
    : session_(std::move(session)), watch_({See(Document().Game().PathOf(*Document().Map().scene)), See(Document().DraftPath())}), view_(std::move(view)), listed_(Document().Map()) {
    Follow(session_.level.Shared());
    order_ = StepOrder(StepsOfThings(), {});
    Opened();
    Refresh();
}

void LevelWindow::Opened() {
    if (Document().WhereKept() == KeptIn::Draft && !Document().ChangedOutside()) notice_ = Notice{{"level.draft_open", {}}, {}};
    unread_.clear();
    for (const std::string& one : Document().UnreadBackups()) unread_ += (unread_.empty() ? "" : "\n") + one;
}

void LevelWindow::Follow(std::shared_ptr<const Project> project) {
    const auto entry = std::ranges::find(project->maps, Document().Map().id, &MapEntry::id);
    mapChanged_ = entry == project->maps.end() || !entry->IsSamePlace(Document().Map());
    notReopened_.reset();
    const Project& before = Document().Game();
    if (project->content != before.content || project->description.product != before.description.product) {
        mapChanged_ = true; // this one stays with its own files until then
        return;
    }
    if (!mapChanged_) listed_ = *entry;
    session_.level.Use(std::move(project));
    FollowFile();
    mouse_.GiveUpPress(); // what it is on may be there no more
    whyNoNew_.clear();
    for (const Kind& kind : Document().Game().description.kinds) whyNoNew_.push_back(WhyNoNew(kind, Document().Game().lists, Document().Game().recordAt));
    checked_ = false;
    AskAgain();
}

void LevelWindow::Use(std::unique_ptr<MapFile> file) {
    file_ = std::move(file);
    order_ = StepOrder(StepsOfThings(), StepsOfFile());
    FollowFile();
}

void LevelWindow::FollowFile() {
    const auto own = file_ ? file_->Read() : std::nullopt;
    const MapEntry& from = own ? *own : listed_;
    // What else it says is another map, which is opened again.
    MapEntry now = Document().Map();
    now.width = from.width;
    now.depth = from.depth;
    now.killHeight = from.killHeight;
    now.spawns = from.spawns;
    const bool areNew = Document().Starts().size() != (own ? now.spawns.size() : 0);
    if (!areNew && now == Document().Map()) return;
    // Their ids are where they are in the file: each may be another's by now.
    if (areNew) std::erase_if(chosen_, [](const std::uint64_t id) { return Level::StartOf(id).has_value(); });
    session_.level.UseMap(std::move(now), own.has_value());
    view_.Spread(Document().Map());
    checked_ = false;
}

void LevelWindow::LookFrom(const LastView& last) {
    if (last.map == Document().Map().id) view_.LookFrom(Gui::ViewOf(last), Document().Walls());
}

bool LevelWindow::WriteView(LastView& last) const {
    if (!view_.HasLooked()) return false;
    const Gui::FlyView& eye = view_.Eye();
    last.map = Document().Map().id;
    last.eye = {eye.eye.x, eye.eye.y, eye.eye.z};
    last.yaw = eye.yaw;
    last.pitch = eye.pitch;
    return true;
}

void LevelWindow::Choose(std::vector<std::uint64_t> ids) {
    std::erase_if(ids, [&](const std::uint64_t id) { return !Document().Thing(id); });
    chosen_ = std::move(ids);
    reveal_ = !chosen_.empty();
    wires_.LetGoUnheld();
    wires_.Choose(Document(), std::nullopt);
    wires_.Follow(Document(), chosen_);
    route_.Stop();
    route_.Unchoose();
    FollowRoutes();
}

void LevelWindow::ChooseLink(const Link& link) {
    chosen_.clear();
    reveal_ = false;
    wires_.LetGoUnheld();
    wires_.Choose(Document(), link);
    wires_.Follow(Document(), chosen_);
    FollowRoutes();
}

void LevelWindow::ChooseMore(const std::uint64_t id) {
    Choose(Mouse::Toggled(chosen_, id));
}

bool LevelWindow::IsChosen(const std::uint64_t id) const {
    return std::ranges::find(chosen_, id) != chosen_.end();
}

std::optional<PlayRequest> LevelWindow::PlayFrom() const {
    const auto ahead = view_.InMiddle(Document().Walls());
    const auto foot = ahead ? Document().StandingBy(ahead->point) : std::nullopt;
    if (!foot) return std::nullopt;
    return PlayRequest{Document().Map().id, {foot->x, foot->y, foot->z}, ahead->yaw};
}

void LevelWindow::AimAtChosen() {
    if (const auto box = ChosenBox()) view_.Aim(*box);
}

bool LevelWindow::IsHere(const Problem& problem) const {
    return problem.object && (problem.path.empty() || problem.path == *Document().Map().scene);
}

std::optional<std::uint64_t> LevelWindow::StartOf(const Problem& problem) const {
    if (problem.path != Document().Map().file) return std::nullopt;
    for (std::size_t i = 0; i < Document().Starts().size(); ++i) {
        const std::string place = detail::JoinPlace(kSpawns, i);
        if (problem.member == place || problem.member.starts_with(place + ".")) return Level::IdOfStart(i);
    }
    return std::nullopt;
}

std::shared_ptr<const SceneObject> LevelWindow::ThingOf(const Problem& problem) const {
    const auto id = IsHere(problem) ? problem.object : StartOf(problem);
    return id ? Document().Thing(*id) : nullptr;
}

const Kind* LevelWindow::KindOf(const SceneObject& object) const { return Document().KindOf(object); }

std::string LevelWindow::NameOf(const Gui::Speech& speech, const SceneObject& object) const {
    if (const auto start = Level::StartOf(object.Id())) return speech(KindOf(object)->label) + " " + std::to_string(*start + 1);
    return gui::NameOf(speech, Document().Game().description, object);
}

const Link* LevelWindow::LinkOf(const Problem& problem) const {
    const auto link = std::ranges::find_if(wires_.All(), [&](const Link& one) { return one.from == problem.object && one.IsAt(problem.member); });
    return link != wires_.All().end() ? &*link : nullptr;
}

std::optional<ObjectBox> LevelWindow::ChosenBox() const {
    std::vector<ObjectBox> boxes;
    const auto& link = wires_.Chosen();
    for (const std::uint64_t id : link ? std::vector{link->from, link->to} : chosen_) {
        const auto object = Document().Thing(id);
        if (const auto box = object ? Document().BoxOf(*object) : std::nullopt) boxes.push_back(*box);
    }
    if (boxes.empty()) return std::nullopt;
    if (boxes.size() == 1) return boxes.front();
    std::optional<Math::Aabb> all;
    for (const ObjectBox& box : boxes) {
        const Math::Vec3 right = box.Right() * box.half.x;
        const Math::Vec3 forward = box.Forward() * box.half.z;
        const Math::Vec3 half{std::abs(right.x) + std::abs(forward.x), box.half.y, std::abs(right.z) + std::abs(forward.z)};
        const Math::Aabb one{box.center - half, box.center + half};
        all = all ? Math::Aabb{Math::Min(all->minimum, one.minimum), Math::Max(all->maximum, one.maximum)} : one;
    }
    return ObjectBox{(all->minimum + all->maximum) * 0.5F, (all->maximum - all->minimum) * 0.5F, 0};
}

const Hand::Thing* LevelWindow::HeldAs(const SceneObject& shown) const {
    if (!mouse_.Held()) return nullptr;
    const auto held = std::ranges::find(mouse_.Held()->Things(), &shown, [](const Hand::Thing& one) { return one.shown.get(); });
    return held != mouse_.Held()->Things().end() ? &*held : nullptr;
}

bool LevelWindow::IsFound(const Gui::Speech& speech, const SceneObject& object) const {
    return std::ranges::any_of(std::array{Language::Japanese, Language::English}, [&](const Language language) {
        return Gui::Contains(NameOf({speech.words, language}, object), filter_);
    });
}

// ---- what follows from a change

void LevelWindow::Update(const Session::Clock::time_point now) {
    LookOutside(now);
    // Said until one can be written, or is not needed.
    if (const auto kept = session_.level.BackUp(now); !kept) noBackup_ = Base::Describe(kept.error());
    else if (Document().IsBackedUp()) noBackup_.reset();
    still_ += ImGui::GetIO().DeltaTime;
    FollowFile();
    SeeSteps();
    Refresh();
}

void LevelWindow::LookOutside(const Session::Clock::time_point now) {
    lookOutside_ |= watch_.Look(now);
    if (lookOutside_ && !IsBusy()) LookOutside();
}

void LevelWindow::LookOutside() {
    lookOutside_ = false;
    outside_.reset();
    notReopened_.reset();
    auto theirs = session_.level.LookOutside();
    if (!theirs) {
        const auto there = VersionOfFile(Document().Game().PathOf(*Document().Map().scene));
        const bool isGone = there && !*there;
        outside_ = Notice{{isGone ? "save.gone" : "save.unread_outside", {}}, isGone ? std::string() : Base::Describe(theirs.error())};
        theirs_.reset();
    } else if (!*theirs) {
        twoVersions_.reset(); // it is as it was again
    } else if (Document().WhereKept() == KeptIn::File) {
        TakeOutside();
    } else {
        AskWhich(std::move(**theirs));
    }
}

void LevelWindow::TakeOutside() {
    auto now = session_.level.Reread();
    if (!now) {
        outside_ = Notice{{"save.unread_outside", {}}, Base::Describe(now.error())};
        return;
    }
    session_.level = std::move(*now);
    Another();
    twoVersions_.reset();
    notice_ = Notice{{"save.taken_outside", {}}, {}};
    Opened();
}

void LevelWindow::AskWhich(Level::Theirs theirs) {
    twoVersions_ = Phrase{theirs.isDraft ? "save.other_draft" : "save.changed_outside", {}};
    theirs_ = std::move(theirs.things);
}

void LevelWindow::Refresh() {
    const Scene& scene = Document().Objects();
    if (checked_ && followed_ == scene.objects) return;
    checked_ = true;
    if (followed_ != scene.objects) { // what is pulled was offered in the scene of before
        wires_.LetGo();
        route_.LetGoHeld();
    }
    followed_ = scene.objects;
    still_ = 0;
    own_ = Document().Check();
    thingsChanged_ = true;
    std::erase_if(chosen_, [&](const std::uint64_t id) { return !Document().Thing(id); });
    wires_.Follow(Document(), chosen_);
    Problems said = games_;
    const bool isAsAsked = warnedOf_ == followed_;
    std::ranges::copy_if(warnings_, std::back_inserter(said), [&](const Problem& one) { return isAsAsked || one.path != *Document().Map().scene; });
    problems_ = Together(own_, said);
    FollowRoutes();
}

void LevelWindow::FollowRoutes() {
    const bool isHeld = mouse_.Held() && mouse_.Held()->IsShown();
    RouteLines::Objects things;
    if (isHeld) {
        for (const Hand::Thing& one : mouse_.Held()->Things()) things.push_back(one.shown);
    } else {
        for (const std::uint64_t id : chosen_) {
            if (auto thing = Document().Objects().Find(id)) things.push_back(std::move(thing));
        }
    }
    // Where it is held nobody has looked at its ways yet.
    Problems ways;
    if (!isHeld && warnedOf_ == followed_) std::ranges::copy_if(warnings_, std::back_inserter(ways), [&](const Problem& one) { return IsHere(one); });
    route_.Follow(Document(), things, !mouse_.Held(), ways, isHeld ? Problems{} : own_);
}

// ---- the game's answers and the saves, which the window has for all workspaces

bool LevelWindow::WantsCheck() const {
    return still_ >= kStill && session_.checked != Document().StepNumber() && !editing_;
}

void LevelWindow::WarnsOfNow() {
    const auto& now = Document().Objects().objects;
    if (warnedOf_ == now) return; // until there is another answer it is still said
    warnedOf_ = now;
    std::erase_if(warnings_, [&](const Problem& one) { return one.path == *Document().Map().scene; });
}

std::optional<Candidate> LevelWindow::Asked() {
    session_.checked = Document().StepNumber();
    WarnsOfNow();
    auto written = Document().Written();
    hears_ = written.has_value();
    if (hears_) return std::move(*written);
    Refused(written.error());
    return std::nullopt;
}

void LevelWindow::Hear(const Result<CheckAnswer>& answer) {
    if (!std::exchange(hears_, false)) return;
    games_ = answer ? answer->problems : Problems{};
    warnings_ = answer ? answer->warnings : Problems{};
    checked_ = false;
    unheard_.reset();
    if (!answer) {
        unheard_ = Phrase{answer.error().code == ErrorCode::NotBuilt ? "check.not_built" : "check.no_answer", {}};
        return;
    }
    const std::string& here = *Document().Map().scene;
    const auto blocked = std::ranges::find(answer->unread, here, &CheckAnswer::Unread::path);
    if (blocked != answer->unread.end() && !blocked->because.empty() && !answer->Checked(here)) {
        unheard_ = Phrase{"check.not_reached_because", {{"path", blocked->because}}};
    } else if (!answer->Checked(here)) {
        unheard_ = Phrase{"check.not_reached", {}};
    }
}

Savable& LevelWindow::SaveBegins() {
    // Without what is being typed. A draft of another's is found again if it is still there.
    twoVersions_.reset();
    Unsay();
    others_.clear();
    session_.saving = Document().StepNumber();
    WarnsOfNow();
    return session_.level;
}

void LevelWindow::NotSaved(const Error& error) {
    if (error.code == ErrorCode::ChangedOutside) LookOutside();
    else notice_ = Notice{{"save.failed", {}}, Base::Describe(error)};
}

void LevelWindow::Saved(const PendingSave::Outcomes& outcomes) {
    const std::string& here = *Document().Map().scene;
    for (const auto& [path, outcome] : outcomes) {
        if (path != here && (!outcome || outcome->state != SaveState::Saved)) others_.emplace(path, outcome);
    }
    const auto saved = Document().OutcomeIn(outcomes);
    if (!saved) {
        wantsSave_ = false;
        notice_ = Notice{{"save.failed", {}}, Base::Describe(saved.error())};
        return;
    }
    if (saved->answer) {
        session_.checked = session_.saving;
        hears_ = true;
        Hear(*saved->answer); // and no more a check that was begun before it
    }
    if (saved->state == SaveState::ChangedOutside) {
        wantsSave_ = false;
        LookOutside();
        return;
    }
    if (saved->state == SaveState::Draft && Document().ChangedOutside()) LookOutside();
    // Changes made since are not saved, though those before are.
    if (saved->state == SaveState::Draft || Document().WhereKept() != KeptIn::Nowhere) notice_ = Notice{saved->why, {}, saved->state == SaveState::Saved};
}

std::optional<std::uint64_t> LevelWindow::Do(const std::string_view operation, const std::function<void(Json::Writer&)>& arguments) {
    const auto text = GYO::Engine::Shell::ObjectText([&](Json::Writer& writer) {
        if (arguments) arguments(writer);
    });
    GYO_ASSERT(text.has_value()); // numbers and names
    const auto called = Operations().CallText(session_, operation, *text);
    GYO_ASSERT(called.has_value()); // this program's own call
    if (!*called) {
        Refused(called->error());
        return std::nullopt;
    }
    Changed();
    const auto data = (*called)->data.empty() ? std::nullopt : std::optional(Json::Parse((*called)->data));
    const auto id = data && *data ? (*data)->Root().AsObject()->Find("id") : std::nullopt;
    return id && id->AsUint64() ? std::optional(*id->AsUint64()) : std::nullopt;
}

void LevelWindow::Refused(const Error& error) {
    notice_ = Notice{{"level.cannot", {}}, Base::Describe(error)};
}

std::optional<LinkNote> LevelWindow::Relinked(Result<LinkNote> done) {
    if (!done) {
        Refused(done.error());
        return std::nullopt;
    }
    Changed();
    return std::move(*done);
}

void LevelWindow::Fulfil(const LinkWish& wish) {
    if (const auto* show = std::get_if<Show>(&wish)) {
        Choose({show->id});
        AimAtChosen();
    } else if (const auto* link = std::get_if<Connect>(&wish)) {
        MakeOrAsk(*link, wires_.Offer());
    } else if (const Link& old = std::get<Disconnect>(wish).link; auto note = Relinked(session_.level.Disconnect(old.from, old.At()))) {
        linksSaid_ = {.note = std::move(*note)};
    }
}

void LevelWindow::Make(const Connect& link) {
    auto note = Relinked(session_.level.Connect(link.from, link.to, link.act, link.instead ? &*link.instead : nullptr));
    if (!note) return;
    if (link.instead) ChooseLink(*note->made); // to the author it is the same one
    linksSaid_ = {.note = std::move(*note)};
}

Result<Linked> LevelWindow::Tried(const Connect& link) const {
    return Connected(Document().Game().description, Document().Objects(), link.from, link.to, link.act, link.instead ? &*link.instead : nullptr);
}

void LevelWindow::MakeOrAsk(Connect link, LinkOffer offer) {
    if (link.instead && offer.Has(link.act)) {
        if (const auto made = Tried(link); made && !made->note.ChangesMore()) return Make(link);
    }
    asked_ = Question{std::move(link), std::move(offer), ImGui::GetIO().MousePos};
    if (!asked_->offer.Has(asked_->link.act)) asked_->link.act = asked_->offer.same ? std::nullopt : std::optional(asked_->offer.acts.front());
}

void LevelWindow::LetGoOfLink() {
    const Wires::Pull pull = *wires_.LetGo();
    Unsay();
    if (!pull.over) return;
    Connect link{pull.instead, pull.From(), pull.To(), pull.instead ? pull.instead->act : std::nullopt};
    if (pull.instead && pull.instead->from == link.from && pull.instead->to == link.to) return; // where it was
    const LinkOffer& offer = pull.offers.at(*pull.over);
    if (offer.Any()) MakeOrAsk(std::move(link), offer);
    else linksSaid_ = {.refused = LinksSaid::Refusal{*offer.why, link.from, link.to}};
}

void LevelWindow::ChangeRoute(const RouteEdit& edit) {
    EndEdit();
    if (const auto done = session_.level.ChangeRoute(chosen_.front(), edit); done) Changed();
    else Refused(done.error());
}

void LevelWindow::AddPoints() {
    EndEdit();
    Unsay();
    wires_.LetGoUnheld();
    if (const Route* const route = route_.Changed()) route_.Take({RouteLines::Part::Dot, route->points.size()}, false);
}

void LevelWindow::LetGoOfRoute() {
    if (const auto edit = route_.LetGo()) ChangeRoute(*edit);
}

void LevelWindow::Unsay() {
    notice_.reset();
    linksSaid_ = {};
}

void LevelWindow::Changed() {
    // An answer on its way is about what was; it is asked again also where one goes back to what was asked about.
    hears_ = false;
    session_.checked = 0;
    Unsay();
    others_.clear();
    aside_.reset();
    unread_.clear();
    lookOutside_ |= twoVersions_.has_value(); // there may be nothing of mine to choose any more
}

Steps LevelWindow::StepsOfThings() const {
    return {Document().CanUndo() ? Document().StepNumber() : 0, Document().NextStepNumber()};
}

bool LevelWindow::CanUndo() const {
    const auto back = order_.ToUndo(StepsOfThings(), StepsOfFile());
    return editing_ || (file_ && file_->IsEdited()) || back.scene || back.file;
}

bool LevelWindow::CanRedo() const {
    const auto again = order_.ToRedo(StepsOfThings(), StepsOfFile());
    return again.scene || again.file;
}

void LevelWindow::Went(const bool inScene, const bool inFile) {
    if (!inScene && !inFile) return;
    Changed();
    FollowFile();
}

void LevelWindow::Undo() {
    wires_.LetGoUnheld();
    if (HoldsSomething()) return;
    EndEdit();
    const auto back = order_.ToUndo(StepsOfThings(), StepsOfFile());
    const bool inScene = back.scene && session_.level.Undo();
    Went(inScene, back.file && file_->Undo());
}

void LevelWindow::Redo() {
    wires_.LetGoUnheld();
    if (HoldsSomething()) return;
    EndEdit();
    const auto again = order_.ToRedo(StepsOfThings(), StepsOfFile());
    const bool inScene = again.scene && session_.level.Redo();
    Went(inScene, again.file && file_->Redo());
}

void LevelWindow::Save() {
    EndEdit(); // what is typed so far is saved as well
    twoVersions_.reset();
    wantsSave_ = true; // while one goes on, for what was changed since
}

void LevelWindow::AsOne(const std::function<bool()>& changes) {
    EndEdit();
    session_.level.BeginDrag();
    if (changes()) session_.level.EndDrag();
    else session_.level.CancelDrag();
    SeeSteps();
}

bool LevelWindow::ChangeStarts(const std::vector<StartEdit>& edits) {
    if (edits.empty()) return true;
    if (const auto done = file_->Change(edits); !done) {
        Refused(done.error());
        return false;
    }
    Changed();
    FollowFile();
    return true;
}

void LevelWindow::Remove() {
    if (const auto link = wires_.Chosen()) return Fulfil(Disconnect{*link});
    if (const auto part = route_.Chosen()) {
        const RouteEdit edit = route_.IsPointChosen() ? RouteEdit(TakePoint{*part}) : RouteEdit(TakeRoute{});
        route_.Unchoose();
        return ChangeRoute(edit);
    }
    LinksSaid said;
    std::vector<StartEdit> starts;
    bool areGone = false;
    AsOne([&] {
        areGone = std::ranges::all_of(chosen_, [&](const std::uint64_t id) {
            if (const auto start = Level::StartOf(id)) {
                starts.push_back({StartEdit::Does::Remove, *start});
                return true;
            }
            auto thing = Document().Objects().Find(id);
            auto note = Relinked(session_.level.Remove(id));
            if (!note) return false;
            said.removed.push_back(std::move(thing));
            said.note.gone += note->gone;
            std::ranges::move(note->usualBack, std::back_inserter(said.note.usualBack));
            return true;
        }) && ChangeStarts(starts);
        return areGone;
    });
    if (!areGone) return;
    std::erase_if(said.note.usualBack, [&](const LinkNote::Usual& usual) { return !Document().Objects().Find(usual.of); });
    linksSaid_ = std::move(said);
}

void LevelWindow::EndEditOfThing() {
    if (std::exchange(editing_, false)) session_.level.EndDrag();
}

void LevelWindow::EndEdit() {
    EndEditOfThing();
    if (file_) file_->EndEdit();
    SeeSteps();
}

void LevelWindow::Another() {
    SeeSteps(); // the things have other ones now
    session_.checked = 0;
    hears_ = false;
    checked_ = false;
    games_.clear();
    warnings_.clear();
    unheard_.reset();
    Unsay();
    mouse_.GiveUpPress(); // on what may be there no more
}

void LevelWindow::ChooseVersion(const bool mine) {
    EndEdit();
    Result<void> chosen;
    if (mine) {
        chosen = session_.level.KeepMine();
    } else if (auto theirs = Document().TakeTheirs()) {
        session_.level = std::move(*theirs);
        Another();
    } else {
        chosen = Base::Err(std::move(theirs).error());
    }
    if (!chosen) {
        notice_ = Notice{{"save.failed", {}}, Base::Describe(chosen.error())};
        return;
    }
    Unsay();
    twoVersions_.reset();
    if (!Document().AsidePath().empty()) aside_ = Phrase{"save.aside", {{"file", Document().AsidePath()}}};
    if (mine) Save();
}

void LevelWindow::AnswerLeft(const bool takes) {
    EndEdit();
    const std::string before = Document().AsidePath();
    if (const auto done = takes ? session_.level.TakeUpLeft() : session_.level.SetLeftAside(); !done) {
        Refused(done.error());
        return;
    }
    Unsay();
    if (Document().AsidePath() != before) aside_ = Phrase{"save.aside", {{"file", Document().AsidePath()}}};
    if (takes) Another();
}

// ---- the picture

std::vector<std::shared_ptr<const SceneObject>> LevelWindow::InView() const {
    auto things = Document().Things();
    if (!mouse_.Held() || !mouse_.Held()->IsShown()) return things;
    for (const Hand::Thing& held : mouse_.Held()->Things()) {
        const auto own = std::ranges::find(things, held.from, [](const auto& one) { return one->Id(); });
        if (mouse_.Held()->What() == Hand::Does::Move && own != things.end()) *own = held.shown;
        else things.push_back(held.shown);
    }
    return things;
}

void LevelWindow::ShowThings(Picture& picture) {
    if (std::exchange(shownCut_, view_.Cut()) != view_.Cut()) thingsChanged_ = true;
    if (!std::exchange(thingsChanged_, false)) return;
    FollowRoutes();
    picture.HideAll(PieceKind::Thing);
    picture.HideAll(PieceKind::Arrow);
    for (const auto& object : InView()) {
        const auto box = Document().BoxOf(*object);
        if (!box || !Shown(*box, view_.Cut())) continue;
        const Hand::Thing* held = HeldAs(*object);
        const bool isRefused = held != nullptr && !held->fits;
        const Piece block = Block(box->center, box->yaw, box->half * 2.0F, isRefused ? kRefusedColor : ColorOf(*KindOf(*object), object->Data()));
        picture.Show({PieceKind::Thing, object->Id()}, block);
        // From the foot of its front.
        Piece arrow{ArrowModel(), Shades(), block.at, kArrowColor};
        arrow.at.translation = box->center + Math::Rotate(block.at.rotation, {0, kOverGround - box->half.y, box->half.z});
        arrow.at.scale = {1, 1, 1};
        picture.Show({PieceKind::Arrow, object->Id()}, arrow);
    }
}

// ---- the mouse and the keys

void LevelWindow::UseKeys() {
    const ImGuiIO& io = ImGui::GetIO();
    // A key typed into a text, or while a menu is open, is not the view's.
    if (io.WantTextInput || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup)) return;
    const auto pressed = [](const ImGuiKey key) { return ImGui::IsKeyPressed(key, false); };
    if (pressed(ImGuiKey_Escape)) {
        if (file_ && file_->IsEdited()) {
            // Its workspace gives it up.
        } else if (std::exchange(editing_, false)) { // a value that is dragged
            ImGui::ClearActiveID(); // the button still is down: it would go on from there
            session_.level.CancelDrag();
        } else if (mouse_.GiveUpHeld()) {
            thingsChanged_ = true;
        } else if (wires_.Pulled()) {
            wires_.LetGo();
        } else if (route_.Pulled()) {
            route_.Stop();
        } else if (!mouse_.IsDown() && route_.Chosen()) {
            route_.Unchoose(); // what it is of stays chosen
        } else if (!mouse_.IsDown()) {
            Choose({});
        }
        mouse_.GiveUpPress();
    }
    // What the mouse has hold of stays until it is let go.
    if (ImGui::IsMouseDown(ImGuiMouseButton_Left) || view_.Held() != MapView::Hold::None || io.KeyCtrl || io.KeySuper) return;
    if (pressed(ImGuiKey_F)) AimAtChosen();
    if (pressed(ImGuiKey_0) || pressed(ImGuiKey_Keypad0)) view_.LookAtAll();
    if (pressed(ImGuiKey_Delete) || pressed(ImGuiKey_Backspace)) Remove();
}

Mouse::Pressed LevelWindow::PressedOn(const MapView::Seen& seen, const Math::Ray& ray, std::vector<std::uint64_t> things) const {
    const ImGuiIO& io = ImGui::GetIO();
    const auto handles = HandlesIn(seen);
    Mouse::Pressed on{io.MousePos, ray, std::move(things), handles ? handles->Under(io.MousePos) : std::nullopt, {}, {}, io.KeyShift};
    if (io.KeyShift) return on;
    const auto wire = wires_.Under(io.MousePos);
    const auto route = route_.Under(io.MousePos);
    // The arrows before all; the dots and the points, which are small, before the ring; of two lines the nearer one.
    if (!on.handle || *on.handle == Gui::Handle::Turn) {
        if (wire && wire->part == Wires::Part::Dot) on.wire = wire;
        else if (route && route->part != RouteLines::Part::Line) on.route = route;
    }
    if (!on.handle && !on.wire && !on.route) {
        if (route && (!wire || (wire->part == Wires::Part::Line && route->apart < wire->apart))) on.route = route;
        else on.wire = wire;
    }
    if (on.wire || on.route) on.handle.reset();
    return on;
}

void LevelWindow::UseMouse(const MapView::Seen& seen) {
    const ImGuiIO& io = ImGui::GetIO();
    const double step = io.KeyCtrl || io.KeySuper ? 0 : view_.Step();
    const auto ray = seen.RayAt(io.MousePos);
    const bool isClicked = ray && ImGui::IsItemClicked(ImGuiMouseButton_Left) && !io.KeyAlt;
    const auto among = [&](const auto& things) {
        const auto boxOf = [&](const SceneObject& thing) { return Document().BoxOf(thing); };
        return ray ? ThingsAt(things, boxOf, Document().Walls(), *ray, view_.Cut()) : std::vector<std::uint64_t>();
    };
    const auto under = [&] { return among(Document().Objects().objects); }; // for a link or a route
    if (wires_.Pulled() && !wires_.Pulled()->isHeld) {
        wires_.Over(under());
        if (isClicked) LetGoOfLink();
        return;
    }
    const auto overRoute = [&] {
        const auto ground = ray ? Document().Walls().GroundAt(*ray, view_.Cut()) : std::nullopt;
        route_.Over(Document(), under(), ground ? std::optional(Three{OnGrid(ground->x, step), ground->y, OnGrid(ground->z, step)}) : std::nullopt);
    };
    if (route_.Pulled() && !route_.Pulled()->isHeld) {
        overRoute();
        if (isClicked) LetGoOfRoute();
        return;
    }
    if (isClicked) mouse_.Press(PressedOn(seen, *ray, among(Document().Things())));
    if (mouse_.IsDown() && !mouse_.Held() && !wires_.Pulled() && !route_.Pulled() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) TakeHold();
    if (wires_.Pulled()) wires_.Over(under());
    if (route_.Pulled()) overRoute();
    if (mouse_.Follow(Document(), ray, view_.Cut(), step)) thingsChanged_ = true;
    if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) return;
    if (!mouse_.Held() && (wires_.Pulled() || route_.Pulled())) {
        mouse_.GiveUpPress();
        return wires_.Pulled() ? LetGoOfLink() : LetGoOfRoute();
    }
    Mouse::Let let = mouse_.LetGo(Document(), seen, view_.Cut(), chosen_, io.MousePos);
    if (const auto* const hand = std::get_if<Hand>(&let)) PutDown(*hand);
    else if (const auto* const wire = std::get_if<Wires::Grip>(&let); wire != nullptr && wire->part != Wires::Part::Dot) ChooseLink(wire->link);
    else if (const auto* const route = std::get_if<RouteLines::Grip>(&let)) route_.Choose(*route);
    else if (auto* const ids = std::get_if<Mouse::Ids>(&let)) Choose(std::move(*ids));
}

void LevelWindow::TakeHold() {
    auto taken = mouse_.Take(Document(), chosen_, HandlesAt());
    if (taken.chosen) Choose(std::move(*taken.chosen));
    if (taken.refused) Refused(*taken.refused);
    if (taken.route) {
        EndEdit();
        if (!route_.Take(*taken.route)) mouse_.GiveUpPress();
    }
    if (!taken.wire) return;
    EndEdit();
    wires_.Take(Document(), *taken.wire, chosen_.empty() ? 0 : chosen_.front());
}

void LevelWindow::PutDown(const Hand& hand) {
    thingsChanged_ = true;
    if (!hand.IsShown()) return;
    if (!hand.Fits()) {
        notice_ = Notice{{"level.not_there", {}}, {}};
        return;
    }
    const auto what = hand.What();
    // A copy that was not moved would be hidden in its original.
    if (what == Hand::Does::Copy && std::ranges::all_of(hand.Things(), [](const Hand::Thing& one) { return one.shown->Text() == one.thing->Text(); })) return;
    std::vector<std::uint64_t> ids;
    std::vector<StartEdit> starts;
    AsOne([&] {
        const auto put = [&](const Hand::Thing& one) -> Result<std::uint64_t> {
            if (const auto start = Level::StartOf(one.from)) {
                starts.push_back({what == Hand::Does::Copy ? StartEdit::Does::Copy : StartEdit::Does::Put, *start, *PlaceOf(*KindOf(*one.shown), one.shown->Data())});
                return one.shown->Id();
            }
            if (what == Hand::Does::Add) return session_.level.Add(one.thing->Kind(), one.place);
            if (what == Hand::Does::Copy) return session_.level.Copy(one.from, one.place, hand.Turned());
            if (auto moved = session_.level.Move(one.from, one.place, hand.Turned()); !moved) return Base::Err(std::move(moved).error());
            return one.from;
        };
        bool areAll = std::ranges::all_of(hand.Things(), [&](const Hand::Thing& one) {
            const auto id = put(one);
            if (id) ids.push_back(*id);
            else Refused(id.error());
            return id.has_value();
        });
        if (areAll) Changed();
        if (areAll && what == Hand::Does::Copy) {
            std::vector<std::pair<std::uint64_t, std::uint64_t>> copies;
            for (std::size_t i = 0; i < ids.size(); ++i) {
                if (!Level::StartOf(ids[i])) copies.emplace_back(hand.Things()[i].from, ids[i]);
            }
            session_.level.LinkCopies(copies);
        }
        areAll = areAll && ChangeStarts(starts);
        if (!areAll) ids.clear();
        return areAll;
    });
    if (!ids.empty()) Choose(std::move(ids));
}

std::optional<Three> LevelWindow::HandlesAt() const {
    const auto things = mouse_.Held() ? mouse_.Held()->Things() : ThingsOf(Document(), chosen_);
    if (things.empty()) return std::nullopt;
    Three at{};
    for (const Hand::Thing& one : things) {
        for (std::size_t axis = 0; axis < at.size(); ++axis) at[axis] += (mouse_.Held() ? one.place : one.was).at[axis] / static_cast<double>(things.size());
    }
    return at;
}

std::optional<Gui::Handles> LevelWindow::HandlesIn(const MapView::Seen& seen) const {
    // Not over what is not shown; a new thing is held by itself.
    if (mouse_.Held() && (!mouse_.Held()->IsShown() || mouse_.Held()->What() == Hand::Does::Add)) return std::nullopt;
    // What is pulled or taken out then is a part of its route.
    if (route_.Pulled() || route_.Chosen()) return std::nullopt;
    const auto box = ChosenBox();
    const auto at = HandlesAt();
    if (!at || !box || !Shown(*box, view_.Cut())) return std::nullopt;
    const Math::Vec3 point = ToVec3(*at);
    const bool turns = std::ranges::any_of(ThingsOf(Document(), chosen_), [](const Hand::Thing& one) { return one.was.yaw.has_value(); });
    return Gui::Handles(point, Math::Length(point - view_.Eye().eye) * kHandleSize, turns, [&](const Math::Vec3 one) { return seen.OnScreen(one); });
}

// ---- the view

void LevelWindow::DrawView(const Gui::Speech& speech, Picture& picture) {
    const MapView::Seen seen = view_.Draw(Document().Walls(), ChosenBox(), picture);
    UseMouse(seen);
    UseKeys();
    Refresh();
    ShowThings(picture);
    DrawThings(speech, seen);
    DrawHandles(seen);
    DrawHeld(speech, seen);
    DrawAsked(speech);
    const float under = view_.DrawTools(speech, Document().Walls());
    DrawNotice(speech, seen, under);
}

void LevelWindow::DrawThings(const Gui::Speech& speech, const MapView::Seen& seen) {
    struct Label final {
        float distance;
        Math::Vec3 top;
        std::string text;
    };
    std::vector<Label> labels;
    const auto label = [&](const Math::Vec3 top, std::string text, const bool isChosen) {
        const Math::Vec3 way = top - view_.Eye().eye;
        const float distance = isChosen ? 0 : Math::Length(way);
        if (distance > kLabelReach) return;
        if (!isChosen) {
            const auto wall = Document().Walls().SolidAt({view_.Eye().eye, way}, view_.Cut());
            if (wall && *wall < 1) return;
        }
        labels.push_back({distance, top, std::move(text)});
    };
    const auto top = [](const ObjectBox& box) { return box.center + Math::Vec3{0, box.half.y + kOverGround, 0}; };
    const auto things = InView();
    ImGui::PushClipRect(seen.corner, {seen.corner.x + seen.size.x, seen.corner.y + seen.size.y}, true);
    for (const auto& object : things) {
        const auto box = Document().BoxOf(*object);
        if (!box || !Shown(*box, view_.Cut())) continue;
        const Hand::Thing* held = HeldAs(*object);
        const bool isChosen = mouse_.Held() && mouse_.Held()->IsShown() ? held != nullptr : IsChosen(object->Id());
        const bool isOver = wires_.Fits(object->Id()) && wires_.Pulled()->over == object->Id();
        if (isChosen) DrawFrame(seen, *box, held != nullptr && !held->fits ? color::kError : route_.Chosen() ? kChosenBehind : color::kChosen);
        else if (wires_.Fits(object->Id())) DrawFrame(seen, *box, color::kBlue);
        label(top(*box), isOver ? speech(wires_.Pulled()->isHeld ? "link.let_go" : "link.click", {{"name", NameOf(speech, *object)}}) : NameOf(speech, *object), isChosen || isOver);
    }
    if (const auto person = view_.PersonShown()) {
        label(person->foot + Math::Vec3{0, static_cast<float>(person->height) + kOverGround, 0},
              speech("level.person", {{"height", Gui::Metres(person->height)}}), false);
    }
    // The nearer one where two would cover each other, the chosen one before all.
    std::ranges::stable_sort(labels, {}, &Label::distance);
    std::vector<Gui::Plate> plates;
    for (Label& one : labels) {
        const auto at = seen.OnScreen(one.top);
        if (!at) continue;
        Gui::Plate plate({at->x, at->y - kLabelRise}, std::move(one.text));
        if (std::ranges::any_of(plates, [&](const Gui::Plate& other) { return other.Covers(plate); })) continue;
        plates.push_back(std::move(plate));
    }
    // The links are under the names, and end over them.
    const float high = ImGui::GetTextLineHeight() + 2 * kLabelRise;
    const auto end = [&](const std::uint64_t id) {
        const auto thing = std::ranges::find(things, id, [](const auto& one) { return one->Id(); });
        const auto box = thing != things.end() ? Document().BoxOf(**thing) : std::nullopt;
        auto at = box ? seen.OnScreen(top(*box)) : std::nullopt;
        if (at) at->y -= high + kLabelRise;
        return at;
    };
    // Beside the name of the one that is chosen, where something can happen to it.
    std::optional<ImVec2> dot;
    std::optional<ImVec2> routeDot;
    if (const auto one = chosen_.size() == 1 && !mouse_.Held() ? Document().Objects().Find(chosen_.front()) : nullptr) {
        const Kind* kind = KindOf(*one);
        const auto box = Document().BoxOf(*one);
        const auto at = box && Shown(*box, view_.Cut()) ? seen.OnScreen(top(*box)) : std::nullopt;
        if (at) {
            const Gui::Plate name({at->x, at->y - kLabelRise}, NameOf(speech, *one));
            const ImVec2 first{name.high.x + kDotApart, (name.low.y + name.high.y) / 2};
            if (kind != nullptr && CanBegin(*kind)) dot = first;
            routeDot = dot ? ImVec2{first.x + kDotsApart, first.y} : first;
        }
    }
    route_.Draw(speech, seen, routeDot, seen.Within(ImGui::GetIO().MousePos));
    wires_.Draw(speech, Document(), end, dot, seen.Within(ImGui::GetIO().MousePos));
    for (const Gui::Plate& plate : plates) plate.Draw();
    ImGui::PopClipRect();
}

void LevelWindow::DrawFrame(const MapView::Seen& seen, const ObjectBox& box, const ImU32 rgba) const {
    const Math::Quaternion turn = Math::MakeQuaternionFromAxisAngle({0, 1, 0}, box.yaw);
    std::array<std::optional<ImVec2>, 8> corners;
    for (std::size_t i = 0; i < corners.size(); ++i) {
        const auto side = [&](const std::size_t bit, const float half) { return (i & bit) != 0 ? half : -half; };
        corners[i] = seen.OnScreen(box.center + Math::Rotate(turn, {side(1, box.half.x), side(2, box.half.y), side(4, box.half.z)}));
    }
    for (std::size_t from = 0; from < corners.size(); ++from) {
        for (const std::size_t bit : {1U, 2U, 4U}) {
            const std::size_t to = from | bit;
            if (to != from && corners[from] && corners[to]) ImGui::GetWindowDrawList()->AddLine(*corners[from], *corners[to], rgba, 3);
        }
    }
}

void LevelWindow::DrawHandles(const MapView::Seen& seen) const {
    if (const auto from = mouse_.Frame()) {
        ImDrawList& list = *ImGui::GetWindowDrawList();
        const ImVec2 to = seen.Within(ImGui::GetIO().MousePos);
        const ImVec2 low{std::min(from->x, to.x), std::min(from->y, to.y)};
        const ImVec2 high{std::max(from->x, to.x), std::max(from->y, to.y)};
        list.AddRectFilled(low, high, (kFrameColor & ~IM_COL32_A_MASK) | IM_COL32(0, 0, 0, 40));
        list.AddRect(low, high, kFrameColor, 0, 0, 2);
        return;
    }
    const auto handles = HandlesIn(seen);
    if (!handles) return;
    const bool canTake = !mouse_.IsDown() && ImGui::IsItemHovered();
    handles->Draw(mouse_.Held() ? mouse_.Held()->By() : canTake ? handles->Under(ImGui::GetIO().MousePos) : std::nullopt);
}

void LevelWindow::DrawHeld(const Gui::Speech& speech, const MapView::Seen& seen) const {
    if (!mouse_.Held() || !mouse_.Held()->IsShown()) return;
    const auto wrong = std::ranges::find(mouse_.Held()->Things(), false, &Hand::Thing::fits);
    const bool fits = wrong == mouse_.Held()->Things().end();
    const auto box = Document().BoxOf(*(fits ? mouse_.Held()->Things().front() : *wrong).shown);
    const auto foot = box ? seen.OnScreen(box->center - Math::Vec3{0, box->half.y, 0}) : std::nullopt;
    if (!foot) return;
    std::string says = speech("level.in_wall");
    if (fits) {
        const auto corner = mouse_.Held()->IsAtWall() ? Document().Walls().ToCorner(*box) : std::nullopt;
        if (!corner) return;
        says = speech("level.to_corner", {{"length", Gui::Metres(*corner)}});
    }
    Gui::Plate({foot->x, foot->y + kUnderFoot}, std::move(says)).Draw(fits ? color::kLabel : color::kError);
}

void LevelWindow::DrawAsked(const Gui::Speech& speech) {
    if (!asked_) return;
    const auto look = [&] {
        const auto made = Tried(asked_->link);
        asked_->note = made ? made->note : LinkNote{};
    };
    if (std::exchange(asked_->isNew, false)) {
        ImGui::OpenPopup("link");
        look();
    }
    // To the side where there is more room.
    const ImVec2 all = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(asked_->at, ImGuiCond_Appearing, {asked_->at.x > all.x / 2 ? 1.0F : 0.0F, asked_->at.y > all.y / 2 ? 1.0F : 0.0F});
    ImGui::SetNextWindowSizeConstraints({kAskedWidth, 0}, {kAskedWidth, FLT_MAX});
    if (!ImGui::BeginPopup("link")) {
        asked_.reset();
        return;
    }
    ImGui::TextUnformatted(speech("link.two", {{"from", gui::NameOf(speech, Document(), asked_->link.from)}, {"to", gui::NameOf(speech, Document(), asked_->link.to)}}).c_str());
    if (DrawLinkChoice(speech, Document(), asked_->offer, asked_->link, true)) look();
    DrawLinkNote(speech, Document(), asked_->note);
    const bool isGivenUp = ImGui::Button((speech("link.cancel") + "###cancel").c_str()) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
    Gui::BesideIfRoom(speech("link.connect"));
    ImGui::PushStyleColor(ImGuiCol_Button, color::kGreen);
    ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32_WHITE);
    const bool isMade = ImGui::Button((speech("link.connect") + "###connect").c_str());
    ImGui::PopStyleColor(2);
    if (isGivenUp || isMade) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
    if (!isGivenUp && !isMade) return;
    const Connect link = std::move(asked_->link);
    asked_.reset();
    if (isMade) Make(link);
}

void LevelWindow::DrawNotice(const Gui::Speech& speech, const MapView::Seen& seen, const float under) {
    if (!notice_ && !linksSaid_.Any() && !twoVersions_ && !outside_ && !mapChanged_ && !aside_ && !noBackup_ && unread_.empty() && others_.empty() && !Document().HasLeft()) return;
    constexpr float kApart = 14;
    constexpr float kWidest = 560;
    float least = 0; // each of its buttons is whole
    for (const char* const word : {"save.keep_mine", "save.take_theirs", "save.take_up", "save.leave_left"}) {
        least = std::max(least, Gui::ButtonWidth(speech(word)) + 2 * (ImGui::GetStyle().WindowPadding.x + 1));
    }
    const float width = std::max(std::min(kWidest, seen.size.x / 2), least);
    ImGui::SetCursorScreenPos({seen.corner.x + (seen.size.x - width) / 2, seen.corner.y + under + kApart});
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 8);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1);
    if (ImGui::BeginChild("notice", {width, 0}, ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY)) {
        if (notice_) {
            Gui::ColoredWrapped(notice_->isGood ? color::kGreen : color::kWarning, speech(notice_->words.word, notice_->words.values));
            if (!notice_->detail.empty()) Gui::ColoredWrapped(color::kMuted, notice_->detail);
        }
        if (linksSaid_.Any()) DrawLinksSaid(speech, Document(), linksSaid_);
        Gui::DrawLeftOut(speech, others_);
        if (outside_) {
            Gui::ColoredWrapped(color::kWarning, speech(outside_->words.word));
            if (!outside_->detail.empty()) Gui::ColoredWrapped(color::kMuted, outside_->detail);
        }
        if (mapChanged_) Gui::ColoredWrapped(color::kWarning, notReopened_ ? speech("save.unread_outside") + "\n" + *notReopened_ : speech("level.map_changed"));
        if (noBackup_) Gui::ColoredWrapped(color::kWarning, speech("save.no_backup") + "\n" + *noBackup_);
        if (aside_) Gui::ColoredWrapped(color::kMuted, speech(aside_->word, aside_->values));
        if (!unread_.empty()) Gui::ColoredWrapped(color::kMuted, speech("save.unread_backup", {{"file", unread_}}));
        // One of two, or neither yet.
        const auto ask = [&](const Phrase& what, const char* yes, const char* no) {
            Gui::ColoredWrapped(color::kWarning, speech(what.word, what.values));
            if (twoVersions_ && theirs_) DrawDifferences(speech);
            std::optional<bool> answer;
            if (ImGui::Button((speech(yes) + "###" + yes).c_str())) answer = true;
            Gui::BesideIfRoom(speech(no));
            if (ImGui::Button((speech(no) + "###" + no).c_str())) answer = false;
            return answer;
        };
        if (twoVersions_) {
            if (const auto mine = ask(*twoVersions_, "save.keep_mine", "save.take_theirs")) ChooseVersion(*mine);
        } else if (Document().HasLeft()) {
            if (const auto takes = ask({"save.left", {}}, "save.take_up", "save.leave_left")) AnswerLeft(*takes);
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
}

void LevelWindow::DrawDifferences(const Gui::Speech& speech) const {
    constexpr std::size_t kMost = 8;
    const auto all = DifferencesOf(Document().Objects(), *theirs_);
    if (all.empty()) {
        Gui::ColoredWrapped(color::kMuted, speech("save.differ_nothing"));
        return;
    }
    Gui::Colored(color::kMuted, speech("save.differ"));
    for (const Difference& one : all | std::views::take(kMost)) {
        const char* const how = one.is == Difference::Is::OnlyMine ? "save.only_mine" : one.is == Difference::Is::OnlyTheirs ? "save.only_theirs" : "save.differ_other";
        Gui::ColoredWrapped(color::kInk, speech(how, {{"thing", NameOf(speech, *one.thing)}}));
    }
    if (all.size() > kMost) Gui::Colored(color::kMuted, speech("save.differ_more", {{"count", std::to_string(all.size() - kMost)}}));
}

// ---- beside it

void LevelWindow::DrawTray(const Gui::Speech& speech) {
    Gui::ColoredWrapped(color::kMuted, speech("level.tray"));
    const std::vector<Kind>& kinds = Document().Game().description.kinds;
    std::vector<std::string> names;
    for (const Kind& kind : kinds) names.push_back(speech(kind.label));
    Gui::Tiles tiles(names);
    for (std::size_t i = 0; i < kinds.size(); ++i) {
        const Kind& kind = kinds[i];
        const auto& why = whyNoNew_[i];
        ImGui::BeginDisabled(why.has_value());
        tiles.Draw(kind.icon, "###new " + kind.kind);
        // Once a press: one that was stopped is not taken again while the button is still down.
        trayPressed_ |= ImGui::IsItemActivated();
        const bool isTaken = trayPressed_ && ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left);
        ImGui::EndDisabled();
        if (why && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("%s", why->Message(speech.words, speech.language).c_str());
        if (!isTaken) continue;
        trayPressed_ = false;
        wires_.LetGoUnheld();
        route_.Stop();
        auto made = Document().NewOne(kind.kind, {});
        if (made) mouse_.Hold(Hand(Hand::Does::Add, std::vector{Hand::Thing{std::move(*made)}}, Math::Vec3{}));
        else Refused(made.error());
    }
}

void LevelWindow::DrawList(const Gui::Speech& speech) {
    DrawTray(speech);
    Gui::Colored(color::kMuted, speech("level.things"));
    Gui::Icon("search", ImGui::GetFrameHeight());
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##filter", speech("level.filter").c_str(), &filter_);
    const Description& description = Document().Game().description;
    // The game's kinds in its order, then those only the scene has.
    const auto things = Document().Things();
    std::vector<std::string> kinds;
    if (!Document().Starts().empty()) kinds.push_back(Document().KindOfStarts().kind);
    for (const Kind& kind : description.kinds) kinds.push_back(kind.kind);
    for (const auto& object : followed_) {
        if (std::ranges::find(kinds, object->Kind()) == kinds.end()) kinds.push_back(object->Kind());
    }
    const auto last = chosen_.empty() ? nullptr : Document().Thing(chosen_.back());
    const bool reveals = reveal_;
    for (const std::string& name : kinds) {
        std::vector<const SceneObject*> listed;
        for (const auto& object : things) {
            if (object->Kind() == name && IsFound(speech, *object)) listed.push_back(object.get());
        }
        if (!filter_.empty() && listed.empty()) continue;
        if (!filter_.empty() || (reveals && std::ranges::any_of(listed, [&](const SceneObject* one) { return IsChosen(one->Id()); }))) ImGui::SetNextItemOpen(true);
        const Kind* kind = name == Document().KindOfStarts().kind ? &Document().KindOfStarts() : description.FindKind(name);
        const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
        const bool open = ImGui::TreeNodeEx(("###" + name).c_str(), ImGuiTreeNodeFlags_SpanAvailWidth);
        ImGui::SameLine(0, 0);
        Gui::Icon(kind != nullptr ? kind->icon : "", ImGui::GetTextLineHeight());
        ImGui::SameLine();
        ImGui::TextUnformatted((kind != nullptr ? speech(kind->label) : name).c_str());
        const std::string count = std::to_string(listed.size());
        ImGui::SameLine(right - ImGui::CalcTextSize(count.c_str()).x);
        Gui::Colored(color::kMuted, count);
        if (!open) continue;
        for (const SceneObject* object : listed) {
            const std::string label = NameOf(speech, *object) + "###" + std::to_string(object->Id());
            if (ImGui::Selectable(label.c_str(), IsChosen(object->Id()), ImGuiSelectableFlags_AllowDoubleClick)) {
                const ImGuiIO& io = ImGui::GetIO();
                if (io.KeyShift || io.KeyCtrl || io.KeySuper) ChooseMore(object->Id());
                else Choose({object->Id()});
                reveal_ = false; // it is under the mouse
                if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) AimAtChosen();
            }
            if (reveal_ && object == last.get()) {
                ImGui::SetScrollHereY();
                reveal_ = false;
            }
        }
        ImGui::TreePop();
    }
}

void LevelWindow::DrawChosenLink(const Gui::Speech& speech) {
    EndEdit();
    const Link link = *wires_.Chosen();
    Gui::Title(speech("link.links"));
    const auto name = [&](const std::uint64_t id) { return gui::NameOf(speech, Document(), id); };
    const bool isOneWay = link.act || IsBroken(Document().Game().description, Document().Objects(), link);
    Gui::ColoredWrapped(color::kMuted, isOneWay ? name(link.from) + " → " + name(link.to) : speech("link.two", {{"from", name(link.from)}, {"to", name(link.to)}}));
    ImGui::Separator();
    for (const Problem& problem : problems_) {
        const Link* about = IsHere(problem) ? LinkOf(problem) : nullptr;
        if (about != nullptr && *about == link) Gui::ColoredWrapped(Gui::ColorOf(problem.severity), problem.Message(speech.words, speech.language));
    }
    if (const auto wish = DrawLink(speech, Document(), link, wires_.Offer())) Fulfil(*wish);
}

void LevelWindow::DrawLinks(const Gui::Speech& speech, const SceneObject& object, const Problems& problems) {
    const Kind* kind = KindOf(object);
    const bool isAny = std::ranges::any_of(wires_.All(), [&](const Link& link) { return link.from == object.Id() || link.to == object.Id(); });
    if (!isAny && problems.empty() && CanRead(object) && (kind == nullptr || (kind->events.empty() && kind->actions.empty() && !kind->onOff))) return;
    ImGui::Separator();
    if (std::exchange(revealLinks_, false)) ImGui::SetScrollHereY(0);
    // At the end of the line, where there is a dot in the view as well.
    const bool isBegun = kind != nullptr && CanBegin(*kind);
    const std::string add = speech("link.add");
    if (isBegun) ImGui::AlignTextToFramePadding();
    const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
    ImGui::TextUnformatted(speech("link.links").c_str());
    if (isBegun) {
        ImGui::SameLine(right - Gui::ButtonWidth(add));
        if (ImGui::Button((add + "###add").c_str())) {
            EndEdit();
            Unsay();
            route_.Stop();
            wires_.Take(Document(), {Wires::Part::Dot}, object.Id(), false);
        }
    }
    for (const Problem& problem : problems) Gui::ColoredWrapped(Gui::ColorOf(problem.severity), problem.Message(speech.words, speech.language));
    if (const auto wish = DrawLinksOf(speech, Document(), object)) Fulfil(*wish);
}

// How a thing that is on or off starts. The game has it start as the one it is connected to where nothing is written: that is
// said in place of "none", and is not to be given there, where it could only be the same or wrong.
void LevelWindow::DrawStart(const Gui::Speech& speech, const SceneObject& object, const Problems& problems, const std::string& reveal, const Gui::Referred& referred) {
    const Kind& kind = *KindOf(object);
    Gui::FieldsShown::Apart apart{.field = kind.starts};
    if (const auto start = SharedStartOf(Document().Game().description, Document().Objects(), object.Id())) {
        apart.canBeGiven = start->leader == object.Id();
        apart.unset = speech(apart.canBeGiven ? "link.others_start_so" : "link.starts_as",
                             {{"value", speech(start->isOn ? "field.yes" : "field.no")}, {"name", gui::NameOf(speech, Document(), start->leader)}});
    }
    ImGui::Separator();
    ImGui::TextUnformatted(speech("link.starts").c_str());
    const auto saved = Document().AsSaved().Find(object.Id());
    ImGui::PushID(std::to_string(object.Id()).c_str());
    const Gui::FieldEdits edits = Gui::DrawFields(speech, {.fields = kind.fields, .things = {{DataOf(object), saved ? std::optional(DataOf(*saved)) : std::nullopt}},
                                                           .problems = problems, .lists = Document().Game().lists, .reveal = reveal, .referred = referred, .apart = std::move(apart)});
    ImGui::PopID();
    if (edits.made.empty()) return;
    AsOne([&] {
        return std::ranges::all_of(edits.made, [&](const Gui::FieldEdits::Edit& edit) { return SetField(object.Id(), edit.member, *edit.values.front()); });
    });
}

bool LevelWindow::SetField(const std::uint64_t id, const std::string& member, const std::string& value) {
    return Do(op::kSet, [&](Json::Writer& writer) {
        writer.Key(arg::kId);
        writer.Uint(id);
        writer.Key(arg::kField);
        writer.String(member);
        writer.Key(arg::kValue);
        writer.String(value);
    }).has_value();
}

void LevelWindow::DrawProperties(const Gui::Speech& speech, const Gui::Referred& referred) {
    if (wires_.Chosen()) return DrawChosenLink(speech);
    std::vector<std::shared_ptr<const SceneObject>> objects;
    for (const std::uint64_t id : chosen_) {
        if (auto object = Document().Thing(id)) objects.push_back(std::move(object));
    }
    const auto count = [&](const char* word, const std::size_t number) { return speech(word, {{"count", std::to_string(number)}}); };
    const SceneObject* one = objects.size() == 1 ? objects.front().get() : nullptr;
    Gui::Title(one != nullptr ? NameOf(speech, *one) : objects.empty() ? Document().Map().id : count("level.chosen", objects.size()));
    Gui::ColoredWrapped(color::kMuted, objects.empty() ? count("level.count", followed_.size()) : Document().Map().id);
    ImGui::Separator();
    const bool isOneKind = std::ranges::all_of(objects, [&](const auto& object) { return object->Kind() == objects.front()->Kind(); });
    if (objects.empty() || !isOneKind) {
        EndEditOfThing();
        if (!isOneKind) Gui::ColoredWrapped(color::kMuted, speech("level.kinds"));
        return;
    }
    Problems own;
    for (const Problem& problem : problems_) {
        const auto about = ThingOf(problem);
        if (!about || !IsChosen(about->Id())) continue;
        // Several may have the same one.
        const auto isSaid = [&](const Problem& other) {
            return other.member == problem.member && other.Message(speech.words, speech.language) == problem.Message(speech.words, speech.language);
        };
        if (std::ranges::none_of(own, isSaid)) own.push_back(problem);
    }
    Problems ofLinks; // said there, where there are links to see
    if (one != nullptr) {
        const auto links = std::ranges::stable_partition(own, [](const Problem& problem) { return !IsOfLinks(problem.member); });
        ofLinks.assign(links.begin(), links.end());
        own.erase(links.begin(), links.end());
    }
    if (Level::StartOf(objects.front()->Id())) {
        EndEditOfThing();
        for (const Problem& problem : own) Gui::ColoredWrapped(Gui::ColorOf(problem.severity), problem.Message(speech.words, speech.language));
        return; // what it says is its file's
    }
    // What is wrong with all of it; with a field, it is at the field.
    for (const Problem& problem : own) {
        if (problem.member.empty()) Gui::ColoredWrapped(Gui::ColorOf(problem.severity), problem.Message(speech.words, speech.language));
    }
    const Kind* kind = KindOf(*objects.front());
    if (kind == nullptr) Gui::ColoredWrapped(color::kWarning, speech("level.unknown_kind"));
    // Said under how it is turned: what a turn brings and takes away does not move the buttons that turn it.
    if (kind != nullptr && !kind->yaw.empty()) {
        for (Problem& problem : own) {
            if (problem.severity == Severity::Warning && problem.member == kind->at) problem.member = kind->yaw;
        }
    }
    // Under the links, which say how it starts too.
    const bool hasStart = one != nullptr && kind != nullptr && !kind->starts.empty();
    std::vector<std::string> elsewhere;
    const auto apart = [&](const std::string& field) {
        elsewhere.push_back(field);
        const auto its = std::ranges::stable_partition(own, [&](const Problem& problem) { return !IsOfField(problem.member, field); });
        Problems taken(its.begin(), its.end());
        own.erase(its.begin(), its.end());
        return taken;
    };
    const Problems ofStart = hasStart ? apart(kind->starts) : Problems{};
    // Of several it is only seen on the map.
    const auto route = RouteOf(Document().Game(), *objects.front());
    const Problems ofRoute = route ? apart(FieldOfRoute(*kind).name) : Problems{};
    const std::string reveal = std::exchange(revealField_, {});
    // What the file has must live as long as its values are looked at.
    std::vector<std::shared_ptr<const SceneObject>> saved;
    std::vector<Gui::FieldsShown::Thing> things;
    for (const auto& object : objects) {
        saved.push_back(Document().AsSaved().Find(object->Id()));
        things.push_back({DataOf(*object), saved.back() ? std::optional(DataOf(*saved.back())) : std::nullopt});
    }
    static const std::vector<Field> kNoFields;
    ImGui::PushID(std::to_string(objects.front()->Id()).c_str());
    Gui::FieldEdits edits = Gui::DrawFields(speech, {.fields = kind != nullptr ? kind->fields : kNoFields, .things = things, .problems = own,
                                                     .lists = Document().Game().lists, .reveal = reveal, .referred = referred, .elsewhere = std::move(elsewhere)});
    std::optional<RouteWish> wish;
    if (one != nullptr && route) wish = DrawRoute(speech, Document(), *kind, things.front(), *route, ofRoute, reveal, referred, edits);
    ImGui::PopID();
    if (one != nullptr) {
        // Around the data. Links that cannot be read are shown as they are.
        for (const Json::Member& member : *one->Root().AsObject()) {
            const bool isShown = member.key == "id" || member.key == "set" || member.key == "data" || (CanRead(*one) && IsOfLinks(member.key));
            if (!isShown) Gui::DrawUnknown(speech, member.key, detail::TextOf(member.value));
        }
    }
    if (edits.isGivenUp) {
        if (std::exchange(editing_, false)) session_.level.CancelDrag();
        return;
    }
    // Every thing's change is part of one step.
    if ((edits.goesOn || !edits.made.empty()) && !std::exchange(editing_, true)) session_.level.BeginDrag();
    for (const auto& [member, values, act, payer] : edits.made) {
        for (std::size_t i = 0; i < objects.size(); ++i) {
            if (values[i]) SetField(objects[i]->Id(), member, *values[i]);
        }
    }
    if (!edits.goesOn || edits.hasEnded) EndEdit();
    if (wish && wish->edit) ChangeRoute(*wish->edit);
    else if (wish) AddPoints();
    // Of what is there now, and the last: what is asked for here changes it.
    const auto now = [&] { return objects.size() == 1 ? Document().Objects().Find(objects.front()->Id()) : nullptr; };
    if (const auto it = now()) DrawLinks(speech, *it, ofLinks);
    if (const auto it = hasStart ? now() : nullptr) DrawStart(speech, *it, ofStart, reveal, referred);
}

bool LevelWindow::GoTo(const Problem& problem) {
    const auto thing = ThingOf(problem);
    if (!thing) return false;
    if (const Link* link = LinkOf(problem)) {
        ChooseLink(Link(*link)); // what it is in is made anew
    } else {
        Choose({thing->Id()});
        revealLinks_ = IsOfLinks(problem.member);
        if (!revealLinks_ && !Level::StartOf(thing->Id())) revealField_ = problem.member;
    }
    AimAtChosen();
    return true;
}

const Problem* LevelWindow::DrawProblems(const Gui::Speech& speech) {
    const Problem* clicked = nullptr;
    if (unheard_) Gui::ColoredWrapped(color::kWarning, speech(unheard_->word, unheard_->values));
    for (std::size_t i = 0; i < problems_.size(); ++i) {
        const Problem& problem = problems_[i];
        const auto object = IsHere(problem) ? Document().Objects().Find(*problem.object) : nullptr;
        std::string line = object ? NameOf(speech, *object) : problem.path + (problem.object ? " " + std::to_string(*problem.object) : "");
        const Kind* kind = object ? KindOf(*object) : nullptr;
        const Link* link = object ? LinkOf(problem) : nullptr;
        if (link != nullptr) line += "  " + speech("link.problem", {{"way", WayOf(speech, Document(), *link)}});
        else if (!problem.member.empty()) line += "  " + (kind != nullptr ? Gui::NameOfPlace(speech, kind->fields, DataOf(*object), problem.member) : problem.member);
        line += "  " + problem.Message(speech.words, speech.language);
        ImGui::PushStyleColor(ImGuiCol_Text, Gui::ColorOf(problem.severity));
        if (ImGui::Selectable((line + "###" + std::to_string(i)).c_str())) clicked = &problem;
        ImGui::PopStyleColor();
        if (!problem.detail.empty()) ImGui::SetItemTooltip("%s", problem.detail.c_str());
    }
    return clicked;
}

namespace {

// When nothing is held. isOne: what is chosen has one place.
std::vector<Gui::Hint> HintsAtRest(const Gui::Speech& speech, const bool isAny, const bool isOne) {
    std::vector<Gui::Hint> hints;
    if (isAny) {
        hints.push_back({speech("hint.shift_click"), speech("hint.choose_more")});
    } else {
        hints.push_back({speech("hint.left"), speech("hint.choose")});
        hints.push_back({speech("hint.box"), speech("hint.choose_box")});
    }
    if (isOne) {
        hints.push_back({speech("hint.drag"), speech("hint.move")});
        hints.push_back({speech("hint.shift_drag"), speech("hint.copy")});
    }
    if (isAny) hints.push_back({"Delete", speech("hint.remove")});
    hints.push_back({speech("hint.right"), speech("hint.look")});
    hints.push_back({speech("hint.wheel"), speech("hint.nearer")});
    hints.push_back({speech("hint.middle"), speech("hint.around")});
    if (isOne) hints.push_back({"F", speech("hint.aim")});
    hints.push_back({"0", speech("hint.whole")});
    return hints;
}

} // namespace

std::vector<Gui::Hint> LevelWindow::Hints(const Gui::Speech& speech) const {
    if (mouse_.Held()) {
        const std::string step = mouse_.Held()->By() == Gui::Handle::Turn ? std::to_string(Hand::kTurnDegrees) + "°" : Gui::Metres(view_.Step());
        return {{speech("hint.release"), speech(!mouse_.Held()->IsShown() || !mouse_.Held()->Fits() ? "hint.stop" : "hint.put")},
                {Gui::kCommandKey, speech("hint.freely", {{"length", step}})},
                {"Esc", speech("hint.stop")}};
    }
    if (const auto& pull = route_.Pulled()) {
        return {{speech(pull->isHeld ? "hint.release" : "hint.left"), speech("hint.put_point")},
                {Gui::kCommandKey, speech("hint.freely", {{"length", Gui::Metres(view_.Step())}})},
                {"Esc", speech(pull->isHeld ? "hint.stop" : "hint.done")}};
    }
    if (wires_.Pulled()) return {{speech(wires_.Pulled()->isHeld ? "hint.release" : "hint.left"), speech("hint.connect")}, {"Esc", speech("hint.stop")}};
    if (view_.Held() == MapView::Hold::Look) {
        return {{"W A S D", speech("hint.fly")}, {"Q E", speech("hint.up_down")}, {"Shift", speech("hint.faster")}};
    }
    if (wires_.Chosen()) return {{speech("hint.ends"), speech("hint.reconnect")}, {"Delete", speech("hint.remove")}, {"F", speech("hint.aim")}, {"Esc", speech("hint.unchoose")}};
    if (route_.IsPointChosen()) return {{speech("hint.drag"), speech("hint.move")}, {"Delete", speech("hint.remove_point")}, {"Esc", speech("hint.back_to_thing")}};
    if (route_.Chosen()) return {{speech("hint.drag"), speech("hint.new_point")}, {"Delete", speech("hint.remove_route")}, {"Esc", speech("hint.back_to_thing")}};
    return HintsAtRest(speech, !chosen_.empty(), ChosenBox().has_value());
}

std::size_t LevelWindow::HintLines(const Gui::Speech& speech, const float width) {
    return std::max(Gui::HintLines(HintsAtRest(speech, true, true), width), Gui::HintLines(HintsAtRest(speech, false, false), width));
}

} // namespace editor::level::gui
