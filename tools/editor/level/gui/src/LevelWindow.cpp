#include "editor/level/gui/LevelWindow.hpp"

#include "Models.hpp"

#include "editor/foundation/JsonRead.hpp"
#include "editor/foundation/gui/Fields.hpp"
#include "editor/level/Picking.hpp"

#include "engine/base/Assert.hpp"
#include "engine/shell/ObjectText.hpp"

#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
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
// How far from the last click one is at the same point, in pixels.
constexpr float kSamePoint = 4.0F;
constexpr float kOverGround = 0.02F;
constexpr float kUnderFoot = 34.0F; // the plate of the held one, in pixels
constexpr R::Color8 kArrowColor{250, 250, 250, 255};
constexpr R::Color8 kNoColor{160, 160, 160, 255};
constexpr R::Color8 kRefusedColor{225, 60, 50, 255};
// How long nothing changes before the game is asked, in seconds.
constexpr float kStill = 1.0F;

R::Color8 ColorOf(const Kind& kind, const Json::ObjectView& data) {
    std::optional<Three> rgb;
    if (const auto* fixed = std::get_if<Three>(&kind.box.color)) rgb = *fixed;
    else if (const auto value = data.Find(std::get<std::string>(kind.box.color))) rgb = detail::ThreeNumbers(*value);
    if (!rgb) return kNoColor;
    const auto part = [&](const std::size_t i) { return static_cast<std::uint8_t>(std::lround(std::clamp((*rgb)[i], 0.0, 1.0) * 255)); };
    return {part(0), part(1), part(2), 255};
}

bool Contains(const std::string& text, const std::string& part) {
    const auto lower = [](const char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
    return !std::ranges::search(text, part, {}, lower, lower).empty() || part.empty();
}

} // namespace

Result<LevelWindow> LevelWindow::Open(std::shared_ptr<const Project> project, Workspace workspace, const std::string& map) {
    const auto entry = std::ranges::find(project->maps, map, &MapEntry::id);
    if (entry == project->maps.end()) return Base::Err(Error::Make(ErrorCode::Unknown, "the game has no such map", map));
    auto shape = ReadShape(*project, *entry);
    if (!shape) return Base::Err(std::move(shape).error());
    auto ask = level::AskGame(project, workspace);
    const auto player = project->player;
    auto level = Level::Open(std::move(project), std::move(workspace), map, SolidOf(*shape));
    if (!level) return Base::Err(std::move(level).error());
    MapView view(std::move(*shape), level->Map(), player, level->Walls());
    return LevelWindow(Session{std::move(*level), std::move(ask)}, std::move(view));
}

LevelWindow::LevelWindow(Session session, MapView view) : session_(std::move(session)), view_(std::move(view)) {
    for (const Kind& kind : Document().Game().description.kinds) {
        const auto sample = Document().NewOne(kind.kind, {});
        tray_.push_back({WhyNoNew(kind, Document().Game().lists), sample ? ColorOf(kind, (*sample)->Data()) : kNoColor});
    }
    if (Document().WhereKept() == KeptIn::Draft) {
        if (Document().ChangedOutside()) twoVersions_ = Phrase{"save.changed_outside", {}};
        else notice_ = Notice{{"level.draft_open", {}}, {}};
    }
    Refresh();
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

void LevelWindow::Choose(const std::optional<std::uint64_t> id) {
    chosen_ = id && Document().Objects().Find(*id) ? id : std::nullopt;
    reveal_ = chosen_.has_value();
}

void LevelWindow::AimAtChosen() {
    if (const auto box = ChosenBox()) view_.Aim(*box);
}

bool LevelWindow::IsHere(const Problem& problem) const {
    return problem.object && (problem.path.empty() || problem.path == *Document().Map().scene);
}

const Kind* LevelWindow::KindOf(const SceneObject& object) const {
    return Document().Game().description.FindKind(object.Kind());
}

std::string LevelWindow::NameOf(const Gui::Speech& speech, const SceneObject& object) const {
    const Kind* kind = KindOf(object);
    return (kind != nullptr ? speech(kind->label) : object.Kind()) + " " + std::to_string(object.Id());
}

std::optional<ObjectBox> LevelWindow::BoxOf(const SceneObject& object) const {
    const Kind* kind = KindOf(object);
    return kind != nullptr ? level::BoxOf(*kind, object.Data()) : std::nullopt;
}

std::optional<ObjectBox> LevelWindow::ChosenBox() const {
    const auto object = chosen_ ? Document().Objects().Find(*chosen_) : nullptr;
    return object ? BoxOf(*object) : std::nullopt;
}

bool LevelWindow::IsFound(const Gui::Speech& speech, const SceneObject& object) const {
    return std::ranges::any_of(std::array{Language::Japanese, Language::English}, [&](const Language language) {
        return Contains(NameOf({speech.words, language}, object), filter_);
    });
}

// ---- what follows from a change

void LevelWindow::Update() {
    session_.Poll(Session::Clock::now());
    Heard();
    still_ += ImGui::GetIO().DeltaTime;
    Refresh();
    AskGame();
}

void LevelWindow::Refresh() {
    const Scene& scene = Document().Objects();
    if (checked_ && followed_ == scene.objects) return;
    checked_ = true;
    followed_ = scene.objects;
    still_ = 0;
    own_ = Document().Check();
    thingsChanged_ = true;
    if (chosen_ && !scene.Find(*chosen_)) chosen_.reset();
    problems_ = own_;
    // What the editor says itself is not said again.
    std::ranges::copy_if(games_, std::back_inserter(problems_), [&](const Problem& game) {
        return std::ranges::none_of(own_, [&](const Problem& one) {
            return one.severity == Severity::Error && one.object == game.object && one.member == game.member && one.path == game.path;
        });
    });
}

void LevelWindow::AskGame() {
    if (still_ < kStill || session_.checked == Document().StepNumber() || editing_ || session_.Waiting()) return;
    // One that hangs is not begun again and again.
    if (session_.late && session_.late->Running()) return;
    Do(op::kCheck);
}

void LevelWindow::Heard() {
    const auto heard = [&](const Result<CheckAnswer>& answer) {
        games_ = answer ? answer->problems : Problems{};
        unheard_.reset();
        if (!answer) unheard_ = Phrase{answer.error().code == ErrorCode::NotBuilt ? "check.not_built" : "check.no_answer", {}};
        else if (!answer->Checked(*Document().Map().scene)) unheard_ = Phrase{"check.not_reached", {}};
        checked_ = false;
    };
    if (const auto answer = std::exchange(session_.answer, std::nullopt)) heard(*answer);
    const auto saved = std::exchange(session_.saved, std::nullopt);
    if (!saved) return;
    const bool again = std::exchange(saveAgain_, false);
    if (!*saved) {
        notice_ = Notice{{"save.failed", {}}, Base::Describe(saved->error())};
        return;
    }
    const SaveOutcome& outcome = **saved;
    if (outcome.answer) heard(*outcome.answer);
    if (outcome.state == SaveState::ChangedOutside) {
        twoVersions_ = outcome.why;
        return;
    }
    if (outcome.state == SaveState::Draft && Document().ChangedOutside()) twoVersions_ = Phrase{"save.changed_outside", {}};
    // Changes made since are not saved, though those before are.
    if (outcome.state == SaveState::Draft || Document().WhereKept() != KeptIn::Nowhere) notice_ = Notice{outcome.why, {}, outcome.state == SaveState::Saved};
    if (!again) return;
    twoVersions_.reset(); // this one finds out for itself
    Do(op::kSave); // without what is being typed
}

std::optional<std::uint64_t> LevelWindow::Do(const std::string_view operation, const std::function<void(Json::Writer&)>& arguments) {
    const auto text = GYO::Engine::Shell::ObjectText([&](Json::Writer& writer) {
        if (arguments) arguments(writer);
    });
    GYO_ASSERT(text.has_value()); // numbers and names
    const auto called = Operations().CallText(session_, operation, *text);
    GYO_ASSERT(called.has_value()); // this program's own call
    if (!*called) {
        if (called->error().code == ErrorCode::ChangedOutside) twoVersions_ = Phrase{"save.other_draft", {}};
        else Refused(called->error());
        return std::nullopt;
    }
    if (operation != op::kCheck) notice_.reset();
    if (operation != op::kCheck && operation != op::kSave) aside_.reset();
    const auto data = (*called)->data.empty() ? std::nullopt : std::optional(Json::Parse((*called)->data));
    const auto id = data && *data ? (*data)->Root().AsObject()->Find("id") : std::nullopt;
    return id && id->AsUint64() ? std::optional(*id->AsUint64()) : std::nullopt;
}

void LevelWindow::Refused(const Error& error) {
    notice_ = Notice{{"level.cannot", {}}, Base::Describe(error)};
}

void LevelWindow::Undo() {
    if (hand_) return;
    EndEdit();
    if (session_.level.Undo()) notice_.reset();
}

void LevelWindow::Redo() {
    if (hand_) return;
    EndEdit();
    if (session_.level.Redo()) notice_.reset();
}

void LevelWindow::Save() {
    EndEdit(); // what is typed so far is saved as well
    twoVersions_.reset();
    saveAgain_ = Saving(); // what was changed since is in none that goes on
    if (!saveAgain_) Do(op::kSave);
}

void LevelWindow::Remove() {
    if (chosen_) Do(op::kRemove, [&](Json::Writer& writer) { writer.Key(arg::kId); writer.Uint(*chosen_); });
}

void LevelWindow::EndEdit() {
    if (std::exchange(editing_, false)) session_.level.EndDrag();
}

void LevelWindow::ChooseVersion(const bool mine) {
    EndEdit();
    Result<void> chosen;
    if (mine) {
        chosen = session_.level.KeepMine();
    } else if (auto theirs = Document().TakeTheirs()) {
        session_.level = std::move(*theirs);
        session_.checked = 0;
        checked_ = false;
    } else {
        chosen = Base::Err(std::move(theirs).error());
    }
    if (!chosen) {
        notice_ = Notice{{"save.failed", {}}, Base::Describe(chosen.error())};
        return;
    }
    notice_.reset();
    twoVersions_.reset();
    if (!Document().AsidePath().empty()) aside_ = Phrase{"save.aside", {{"file", Document().AsidePath()}}};
    if (mine) Save();
}

// ---- the picture

std::vector<std::shared_ptr<const SceneObject>> LevelWindow::InView() const {
    auto things = followed_;
    if (!hand_ || !hand_->Shown()) return things;
    const auto own = std::ranges::find(things, hand_->From(), [](const auto& one) { return one->Id(); });
    if (hand_->What() == Hand::Does::Move && own != things.end()) *own = hand_->Shown();
    else things.push_back(hand_->Shown());
    return things;
}

void LevelWindow::ShowThings(Picture& picture) {
    if (std::exchange(shownCut_, view_.Cut()) != view_.Cut()) thingsChanged_ = true;
    if (!std::exchange(thingsChanged_, false)) return;
    picture.HideAll(PieceKind::Thing);
    picture.HideAll(PieceKind::Arrow);
    for (const auto& object : InView()) {
        const auto box = BoxOf(*object);
        if (!box || !Shown(*box, view_.Cut())) continue;
        const bool isRefused = hand_ && hand_->Shown() == object && !hand_->Fits();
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
        if (hand_) {
            hand_.reset();
            thingsChanged_ = true;
        } else {
            Choose(std::nullopt);
        }
        pressed_.reset();
    }
    // What the mouse has hold of stays until it is let go.
    if (ImGui::IsMouseDown(ImGuiMouseButton_Left) || view_.Held() != MapView::Hold::None || io.KeyCtrl || io.KeySuper) return;
    if (pressed(ImGuiKey_F)) AimAtChosen();
    if (pressed(ImGuiKey_Delete) || pressed(ImGuiKey_Backspace)) Remove();
}

void LevelWindow::UseMouse(const MapView::Seen& seen) {
    const ImGuiIO& io = ImGui::GetIO();
    const auto ray = seen.RayAt(io.MousePos);
    if (ray && ImGui::IsItemClicked(ImGuiMouseButton_Left) && !io.KeyAlt) {
        pressed_ = Pressed{io.MousePos, *ray, ThingsAt(Document().Objects(), Document().Game().description, Document().Walls(), *ray, view_.Cut()), io.KeyShift};
    }
    if (pressed_ && !hand_ && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) TakeHold();
    if (hand_) {
        const auto before = hand_->Shown();
        if (ray) hand_->Follow(Document(), *ray, view_.Cut(), io.KeyCtrl || io.KeySuper ? 0 : view_.Step());
        else hand_->Leave();
        thingsChanged_ |= hand_->Shown() != before;
    }
    if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) return;
    if (hand_) LetGo();
    else if (pressed_) PickAt(*pressed_);
    pressed_.reset();
}

void LevelWindow::TakeHold() {
    if (pressed_->things.empty()) return;
    // The chosen one, also when it is behind another there.
    const bool isChosen = chosen_ && std::ranges::find(pressed_->things, *chosen_) != pressed_->things.end();
    const std::uint64_t id = isChosen ? *chosen_ : pressed_->things.front();
    Choose(id);
    const auto box = ChosenBox();
    if (!box) return;
    const auto object = Document().Objects().Find(id);
    const auto place = PlaceOf(*KindOf(*object), object->Data());
    const auto t = DistanceTo(*box, pressed_->ray);
    if (!place || !t) return;
    const Math::Vec3 at{static_cast<float>(place->at[0]), static_cast<float>(place->at[1]), static_cast<float>(place->at[2])};
    auto thing = pressed_->copies ? Document().CopyOf(id) : Result<std::shared_ptr<const SceneObject>>(object);
    if (!thing) {
        Refused(thing.error());
        pressed_.reset();
        return;
    }
    hand_.emplace(pressed_->copies ? Hand::Does::Copy : Hand::Does::Move, std::move(*thing), id, Math::PointAt(pressed_->ray, *t) - at);
}

void LevelWindow::LetGo() {
    const Hand hand = *std::exchange(hand_, std::nullopt);
    thingsChanged_ = true;
    if (!hand.Shown()) return;
    if (!hand.Fits()) {
        notice_ = Notice{{"level.not_there", {}}, {}};
        return;
    }
    const auto id = Do(hand.What() == Hand::Does::Add ? op::kAdd : hand.What() == Hand::Does::Copy ? op::kCopy : op::kMove, [&](Json::Writer& writer) {
        writer.Key(hand.What() == Hand::Does::Add ? arg::kKind : arg::kId);
        if (hand.What() == Hand::Does::Add) writer.String(hand.Kind());
        else writer.Uint(hand.From());
        for (std::size_t axis = 0; axis < arg::kAt.size(); ++axis) {
            writer.Key(arg::kAt[axis]);
            writer.Double(hand.Place().at[axis]);
        }
        if (hand.Place().yaw) {
            writer.Key(arg::kYaw);
            writer.Double(*hand.Place().yaw);
        }
    });
    if (id) Choose(id);
}

void LevelWindow::PickAt(const Pressed& pressed) {
    const auto& [at, ray, things, copies] = pressed;
    std::size_t next = 0;
    // At the same point again: the one behind it.
    if (picked_ && std::hypot(at.x - picked_->at.x, at.y - picked_->at.y) < kSamePoint && picked_->things == things && chosen_) {
        const auto now = std::ranges::find(things, *chosen_);
        if (now != things.end()) next = static_cast<std::size_t>(now - things.begin() + 1) % things.size();
    }
    Choose(things.empty() ? std::nullopt : std::optional(things[next]));
    picked_ = Picked{at, things};
}

// ---- the view

void LevelWindow::DrawView(const Gui::Speech& speech, Picture& picture) {
    const MapView::Seen seen = view_.Draw(Document().Walls(), ChosenBox(), picture);
    UseMouse(seen);
    UseKeys();
    Refresh();
    ShowThings(picture);
    DrawThings(speech, seen);
    DrawHeld(speech, seen);
    view_.DrawTools(speech, Document().Walls());
    DrawNotice(speech, seen);
}

void LevelWindow::DrawThings(const Gui::Speech& speech, const MapView::Seen& seen) const {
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
    ImGui::PushClipRect(seen.corner, {seen.corner.x + seen.size.x, seen.corner.y + seen.size.y}, true);
    for (const auto& object : InView()) {
        const auto box = BoxOf(*object);
        if (!box || !Shown(*box, view_.Cut())) continue;
        const bool isHeld = hand_ && hand_->Shown() == object;
        const bool isChosen = hand_ && hand_->Shown() ? isHeld : chosen_ == object->Id();
        if (isChosen) DrawFrame(seen, *box, isHeld && !hand_->Fits() ? color::kError : color::kChosen);
        label(box->center + Math::Vec3{0, box->half.y + kOverGround, 0}, NameOf(speech, *object), isChosen);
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
        plate.Draw();
        plates.push_back(std::move(plate));
    }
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

void LevelWindow::DrawHeld(const Gui::Speech& speech, const MapView::Seen& seen) const {
    if (!hand_ || !hand_->Shown()) return;
    const auto box = BoxOf(*hand_->Shown());
    const auto foot = box ? seen.OnScreen(box->center - Math::Vec3{0, box->half.y, 0}) : std::nullopt;
    if (!foot) return;
    std::string says = speech("level.in_wall");
    if (hand_->Fits()) {
        const auto corner = hand_->Place().yaw ? Document().Walls().ToCorner(*box) : std::nullopt;
        if (!corner) return;
        says = speech("level.to_corner", {{"length", Gui::Metres(*corner)}});
    }
    Gui::Plate({foot->x, foot->y + kUnderFoot}, std::move(says)).Draw(hand_->Fits() ? color::kLabel : color::kError);
}

void LevelWindow::DrawNotice(const Gui::Speech& speech, const MapView::Seen& seen) {
    if (!notice_ && !twoVersions_ && !aside_) return;
    constexpr float kFromTop = 58; // under the button that puts the person
    constexpr float kWidest = 560;
    const float width = std::min(kWidest, seen.size.x / 2);
    ImGui::SetCursorScreenPos({seen.corner.x + (seen.size.x - width) / 2, seen.corner.y + kFromTop});
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 8);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1);
    if (ImGui::BeginChild("notice", {width, 0}, ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY)) {
        if (notice_) {
            Gui::ColoredWrapped(notice_->isGood ? color::kGreen : color::kWarning, speech(notice_->words.word, notice_->words.values));
            if (!notice_->detail.empty()) Gui::ColoredWrapped(color::kMuted, notice_->detail);
        }
        if (aside_) Gui::ColoredWrapped(color::kMuted, speech(aside_->word, aside_->values));
        if (twoVersions_) {
            Gui::ColoredWrapped(color::kWarning, speech(twoVersions_->word, twoVersions_->values));
            std::optional<bool> mine;
            if (ImGui::Button((speech("save.keep_mine") + "###mine").c_str())) mine = true;
            ImGui::SameLine();
            if (ImGui::Button((speech("save.take_theirs") + "###theirs").c_str())) mine = false;
            if (mine) ChooseVersion(*mine);
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
}

// ---- beside it

void LevelWindow::DrawTray(const Gui::Speech& speech) {
    Gui::ColoredWrapped(color::kMuted, speech("level.tray"));
    constexpr float kSwatch = 12;
    constexpr float kNameAt = 28;
    // Two beside each other when every name fits, in the language of the moment.
    const float room = ImGui::GetContentRegionAvail().x;
    const float half = (room - ImGui::GetStyle().ItemSpacing.x) / 2;
    const bool isPaired = std::ranges::all_of(Document().Game().description.kinds, [&](const Kind& kind) {
        return kNameAt + ImGui::CalcTextSize(speech(kind.label).c_str()).x <= half;
    });
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {kNameAt, ImGui::GetStyle().FramePadding.y});
    ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, {0, 0.5F});
    for (std::size_t i = 0; i < tray_.size(); ++i) {
        const Kind& kind = Document().Game().description.kinds[i];
        const auto& [why, rgba] = tray_[i];
        if (isPaired && i % 2 != 0) ImGui::SameLine();
        ImGui::BeginDisabled(why.has_value());
        ImGui::Button((speech(kind.label) + "###new " + kind.kind).c_str(), {isPaired ? half : room, 0});
        // Once a press: one that was stopped is not taken again while the button is still down.
        trayPressed_ |= ImGui::IsItemActivated();
        const bool isTaken = trayPressed_ && ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left);
        ImGui::EndDisabled();
        const ImVec2 low = ImGui::GetItemRectMin();
        const float top = (low.y + ImGui::GetItemRectMax().y - kSwatch) / 2;
        ImGui::GetWindowDrawList()->AddRectFilled({low.x + 8, top}, {low.x + 8 + kSwatch, top + kSwatch}, IM_COL32(rgba.r, rgba.g, rgba.b, 255), 3);
        if (why && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("%s", why->Message(speech.words, speech.language).c_str());
        if (!isTaken) continue;
        trayPressed_ = false;
        auto made = Document().NewOne(kind.kind, {});
        if (made) hand_.emplace(Hand::Does::Add, std::move(*made), 0, Math::Vec3{});
        else Refused(made.error());
    }
    ImGui::PopStyleVar(2);
}

void LevelWindow::DrawList(const Gui::Speech& speech) {
    DrawTray(speech);
    Gui::Colored(color::kMuted, speech("level.things"));
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##filter", speech("level.filter").c_str(), &filter_);
    const Description& description = Document().Game().description;
    // The game's kinds in its order, then those only the scene has.
    std::vector<std::string> kinds;
    for (const Kind& kind : description.kinds) kinds.push_back(kind.kind);
    for (const auto& object : followed_) {
        if (std::ranges::find(kinds, object->Kind()) == kinds.end()) kinds.push_back(object->Kind());
    }
    const auto chosen = chosen_ ? Document().Objects().Find(*chosen_) : nullptr;
    for (const std::string& name : kinds) {
        std::vector<const SceneObject*> listed;
        for (const auto& object : followed_) {
            if (object->Kind() == name && IsFound(speech, *object)) listed.push_back(object.get());
        }
        if (!filter_.empty() && listed.empty()) continue;
        if (!filter_.empty() || (reveal_ && chosen && chosen->Kind() == name)) ImGui::SetNextItemOpen(true);
        const Kind* kind = description.FindKind(name);
        const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
        const bool open = ImGui::TreeNodeEx((((kind != nullptr) ? speech(kind->label) : name) + "###" + name).c_str(), ImGuiTreeNodeFlags_SpanAvailWidth);
        const std::string count = std::to_string(listed.size());
        ImGui::SameLine(right - ImGui::CalcTextSize(count.c_str()).x);
        Gui::Colored(color::kMuted, count);
        if (!open) continue;
        for (const SceneObject* object : listed) {
            const bool isChosen = chosen_ == object->Id();
            const std::string label = NameOf(speech, *object) + "###" + std::to_string(object->Id());
            if (ImGui::Selectable(label.c_str(), isChosen, ImGuiSelectableFlags_AllowDoubleClick)) {
                chosen_ = object->Id();
                reveal_ = false; // it is under the mouse
                if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) AimAtChosen();
            }
            if (isChosen && std::exchange(reveal_, false)) ImGui::SetScrollHereY();
        }
        ImGui::TreePop();
    }
}

void LevelWindow::DrawProperties(const Gui::Speech& speech) {
    const auto object = chosen_ ? Document().Objects().Find(*chosen_) : nullptr;
    Gui::Title(object ? NameOf(speech, *object) : Document().Map().id);
    Gui::ColoredWrapped(color::kMuted, object ? Document().Map().id : speech("level.count", {{"count", std::to_string(followed_.size())}}));
    ImGui::Separator();
    if (!object) {
        EndEdit();
        return;
    }
    Problems own;
    std::ranges::copy_if(problems_, std::back_inserter(own), [&](const Problem& problem) { return IsHere(problem) && problem.object == chosen_; });
    // What is wrong with all of it; with a field, it is at the field.
    for (const Problem& problem : own) {
        if (problem.member.empty()) Gui::ColoredWrapped(Gui::ColorOf(problem.severity), problem.Message(speech.words, speech.language));
    }
    const Kind* kind = KindOf(*object);
    if (kind == nullptr) Gui::ColoredWrapped(color::kWarning, speech("level.unknown_kind"));
    const auto saved = Document().AsSaved().Find(object->Id());
    static const std::vector<Field> kNoFields;
    ImGui::PushID(std::to_string(object->Id()).c_str());
    const Gui::FieldEdits edits = Gui::DrawFields(speech, {kind != nullptr ? kind->fields : kNoFields, object->Data(),
                                                           saved ? std::optional(saved->Data()) : std::nullopt, own, Document().Game().lists,
                                                           std::exchange(revealField_, {})});
    ImGui::PopID();
    if (edits.goesOn && !editing_) session_.level.BeginDrag();
    editing_ |= edits.goesOn;
    for (const auto& [member, value] : edits.made) {
        Do(op::kSet, [&](Json::Writer& writer) {
            writer.Key(arg::kId);
            writer.Uint(object->Id());
            writer.Key(arg::kField);
            writer.String(member);
            writer.Key(arg::kValue);
            writer.String(value);
        });
    }
    if (!edits.goesOn) EndEdit();
}

void LevelWindow::DrawProblems(const Gui::Speech& speech) {
    if (unheard_) Gui::ColoredWrapped(color::kWarning, speech(unheard_->word));
    if (problems_.empty()) Gui::Colored(color::kMuted, speech("window.no_problems"));
    for (std::size_t i = 0; i < problems_.size(); ++i) {
        const Problem& problem = problems_[i];
        const auto object = IsHere(problem) ? Document().Objects().Find(*problem.object) : nullptr;
        std::string line = object ? NameOf(speech, *object) : problem.path + (problem.object ? " " + std::to_string(*problem.object) : "");
        const Kind* kind = object ? KindOf(*object) : nullptr;
        const Field* field = kind != nullptr ? kind->FindField(problem.member) : nullptr;
        if (!problem.member.empty()) line += "  " + (field != nullptr ? speech(field->label) : problem.member);
        line += "  " + problem.Message(speech.words, speech.language);
        ImGui::PushStyleColor(ImGuiCol_Text, Gui::ColorOf(problem.severity));
        const bool goes = ImGui::Selectable((line + "###" + std::to_string(i)).c_str());
        ImGui::PopStyleColor();
        if (!problem.detail.empty()) ImGui::SetItemTooltip("%s", problem.detail.c_str());
        if (!goes || !object) continue;
        Choose(object->Id());
        AimAtChosen();
        revealField_ = problem.member;
    }
}

void LevelWindow::DrawHints(const Gui::Speech& speech) const {
    if (hand_) {
        Gui::KeyHint(speech("hint.release"), speech(!hand_->Shown() || !hand_->Fits() ? "hint.stop" : "hint.put"));
        Gui::KeyHint(Gui::kCommandKey, speech("hint.freely", {{"length", Gui::Metres(view_.Step())}}));
        Gui::KeyHint("Esc", speech("hint.stop"));
        return;
    }
    if (view_.Held() == MapView::Hold::Look) {
        Gui::KeyHint("W A S D", speech("hint.fly"));
        Gui::KeyHint("Q E", speech("hint.up_down"));
        Gui::KeyHint("Shift", speech("hint.faster"));
        return;
    }
    if (!chosen_) Gui::KeyHint(speech("hint.left"), speech("hint.choose"));
    if (ChosenBox()) {
        Gui::KeyHint(speech("hint.drag"), speech("hint.move"));
        Gui::KeyHint(speech("hint.shift_drag"), speech("hint.copy"));
    }
    if (chosen_) Gui::KeyHint("Delete", speech("hint.remove"));
    Gui::KeyHint(speech("hint.right"), speech("hint.look"));
    Gui::KeyHint(speech("hint.wheel"), speech("hint.nearer"));
    Gui::KeyHint(speech("hint.middle"), speech(ChosenBox() ? "hint.around_chosen" : "hint.around"));
    if (ChosenBox()) Gui::KeyHint("F", speech("hint.aim"));
}

} // namespace editor::level::gui
