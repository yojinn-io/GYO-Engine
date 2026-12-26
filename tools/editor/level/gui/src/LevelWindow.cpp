#include "editor/level/gui/LevelWindow.hpp"

#include "Models.hpp"

#include "editor/foundation/JsonRead.hpp"
#include "editor/foundation/gui/Fields.hpp"
#include "editor/level/Picking.hpp"

#include "plugins/imgui/ImguiFrame.hpp"

#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <utility>

namespace editor::level::gui {
namespace {

namespace Base = GYO::Engine::Base;
namespace C = GYO::Engine::Camera;
namespace Gui = editor::gui;
namespace Math = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;
namespace color = editor::gui::color;

constexpr float kTurnPerPixel = 0.005F;
constexpr float kFlySpeed = 12.0F; // metres a second
constexpr float kFlyFaster = 4.0F; // times, with Shift
constexpr float kZoomPerNotch = 0.15F; // of the way to what is ahead
constexpr float kAroundThing = 1.5F; // metres that are seen beside a thing gone to
constexpr float kNearest = 2.0F;
constexpr float kFarthest = 200.0F;
constexpr float kAheadOfNothing = 10.0F; // how far what is ahead is taken to be when there is nothing
constexpr float kLabelReach = 60.0F;
constexpr float kLabelRise = 6.0F; // over the thing, in pixels
// How far from the last click one is at the same point, in pixels.
constexpr float kSamePoint = 4.0F;
constexpr float kOverGround = 0.02F;
// The floor a map without a ground of its own stands on.
constexpr float kFloorThick = 0.05F;
constexpr R::Color8 kFloorColor{150, 156, 150, 255};
constexpr R::Color8 kArrowColor{250, 250, 250, 255};
constexpr R::Color8 kPersonColor{70, 105, 165, 255};
constexpr R::Color8 kHeadColor{225, 185, 155, 255};
constexpr R::Color8 kNoColor{160, 160, 160, 255};

R::Color8 ColorOf(const Kind& kind, const GYO::Engine::Json::ObjectView& data) {
    std::optional<Three> rgb;
    if (const auto* fixed = std::get_if<Three>(&kind.box.color)) rgb = *fixed;
    else if (const auto value = data.Find(std::get<std::string>(kind.box.color))) rgb = detail::ThreeNumbers(*value);
    if (!rgb) return kNoColor;
    const auto part = [&](const std::size_t i) { return static_cast<std::uint8_t>(std::lround(std::clamp((*rgb)[i], 0.0, 1.0) * 255)); };
    return {part(0), part(1), part(2), 255};
}

Piece Block(const Math::Vec3 center, const float yaw, const Math::Vec3 size, const R::Color8 rgba) {
    T::Transform at;
    at.translation = center;
    at.rotation = Math::MakeQuaternionFromAxisAngle({0, 1, 0}, yaw);
    at.scale = size;
    return {CubeModel(), Shades(), at, rgba};
}

bool Contains(const std::string& text, const std::string& part) {
    const auto lower = [](const char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
    return !std::ranges::search(text, part, {}, lower, lower).empty() || part.empty();
}

std::string Metres(const double number) {
    std::array<char, 32> text{};
    static_cast<void>(std::snprintf(text.data(), text.size(), "%.4g m", number));
    return text.data();
}

} // namespace

std::optional<ImVec2> LevelWindow::Seen::OnScreen(const Math::Vec3 point) const {
    const auto pixel = C::WorldToViewport(camera, eye, point);
    if (!pixel) return std::nullopt;
    return ImVec2(corner.x + pixel->x / scale.x, corner.y + pixel->y / scale.y);
}

std::optional<Math::Ray> LevelWindow::Seen::RayAt(const ImVec2 mouse) const {
    const auto ray = C::ViewportToWorld(camera, eye, {(mouse.x - corner.x) * scale.x, (mouse.y - corner.y) * scale.y});
    return ray ? std::optional(*ray) : std::nullopt;
}

Result<LevelWindow> LevelWindow::Open(std::shared_ptr<const Project> project, Workspace workspace, const std::string& map) {
    const auto entry = std::ranges::find(project->maps, map, &MapEntry::id);
    if (entry == project->maps.end()) return Base::Err(Error::Make(ErrorCode::Unknown, "the game has no such map", map));
    auto shape = ReadShape(*project, *entry);
    if (!shape) return Base::Err(std::move(shape).error());
    auto level = Level::Open(std::move(project), std::move(workspace), map, SolidOf(*shape));
    if (!level) return Base::Err(std::move(level).error());
    return LevelWindow(std::move(*level), std::move(*shape));
}

LevelWindow::LevelWindow(Level level, MapShape shape)
    : level_(std::move(level)), shape_(std::move(shape)), palette_(PaletteOf(shape_.index)), low_(shape_.floor.value_or(0)), high_(low_),
      chunkCuts_(shape_.chunks.size()) {
    for (const Math::Aabb& box : level_.Walls().Boxes()) {
        low_ = std::min(low_, box.minimum.y);
        high_ = std::max(high_, box.maximum.y);
    }
    Refresh();
}

void LevelWindow::LookFrom(const LastView& last) {
    if (last.map != level_.Map().id) return;
    view_ = Gui::ViewOf(last);
    lookAtAll_ = false;
    StandPerson();
}

bool LevelWindow::WriteView(LastView& last) const {
    if (lookAtAll_) return false;
    last.map = level_.Map().id;
    last.eye = {view_.eye.x, view_.eye.y, view_.eye.z};
    last.yaw = view_.yaw;
    last.pitch = view_.pitch;
    return true;
}

void LevelWindow::Choose(const std::optional<std::uint64_t> id) {
    chosen_ = id && level_.Objects().Find(*id) ? id : std::nullopt;
    reveal_ = chosen_.has_value();
}

void LevelWindow::AimAtChosen() {
    if (const auto box = ChosenBox()) Gui::Aim(view_, box->center, Math::Length(box->half) + kAroundThing, viewSize_.x / viewSize_.y);
}

void LevelWindow::CutAt(const float height) {
    // On the map's cells, so that a floor is cut or whole; the picture, the mouse and the walls all use this one.
    const float cell = shape_.index.cellSize;
    cut_ = height >= high_ ? kNoCut : std::round(height / cell) * cell;
}

ImVec2 LevelWindow::MiddleOfView() const noexcept {
    return {viewCorner_.x + viewSize_.x / 2, viewCorner_.y + viewSize_.y / 2};
}

std::string LevelWindow::NameOf(const Gui::Speech& speech, const SceneObject& object) const {
    const Kind* kind = level_.Game().description.FindKind(object.Kind());
    return (kind != nullptr ? speech(kind->label) : object.Kind()) + " " + std::to_string(object.Id());
}

std::optional<ObjectBox> LevelWindow::BoxOf(const SceneObject& object) const {
    const Kind* kind = level_.Game().description.FindKind(object.Kind());
    return kind != nullptr ? level::BoxOf(*kind, object.Data()) : std::nullopt;
}

std::optional<ObjectBox> LevelWindow::ChosenBox() const {
    const auto object = chosen_ ? level_.Objects().Find(*chosen_) : nullptr;
    return object ? BoxOf(*object) : std::nullopt;
}

bool LevelWindow::IsFound(const Gui::Speech& speech, const SceneObject& object) const {
    return std::ranges::any_of(std::array{Language::Japanese, Language::English}, [&](const Language language) {
        return Contains(NameOf({speech.words, language}, object), filter_);
    });
}

Math::Ray LevelWindow::Ahead() const {
    return {view_.eye, Math::Rotate(Gui::TransformOf(view_).rotation, {0, 0, 1})};
}

float LevelWindow::Distance() const {
    return std::clamp(level_.Walls().SolidAt(Ahead(), cut_).value_or(kAheadOfNothing), kNearest, kFarthest);
}

void LevelWindow::StandPerson() {
    person_ = level_.Walls().GroundAt(Ahead(), cut_);
    personChanged_ = true;
}

bool LevelWindow::PersonShown() const {
    return person_ && Shown(ObjectBox{*person_, {}, 0}, cut_);
}

void LevelWindow::Refresh() {
    const Scene& scene = level_.Objects();
    if (checked_ && followed_ == scene.objects) return;
    checked_ = true;
    followed_ = scene.objects;
    problems_ = level_.Check();
    thingsChanged_ = true;
    if (chosen_ && !scene.Find(*chosen_)) chosen_.reset();
}

// ---- the picture

void LevelWindow::ShowPieces(Picture& picture) {
    if (shownCut_ != cut_) {
        for (std::size_t i = 0; i < shape_.chunks.size(); ++i) {
            const std::int32_t cut = CutIn(shape_.chunks[i], shape_.index, cut_);
            if (chunkCuts_[i] == cut) continue;
            chunkCuts_[i] = cut;
            const PieceKey key{PieceKind::Chunk, i};
            if (auto model = ModelOf(CutChunk(shape_.chunks[i], cut), shape_.index)) picture.Show(key, {std::move(model), palette_});
            else picture.Hide(key);
        }
        const MapEntry& map = level_.Map();
        // The floor the mouse and the walls have.
        if (shape_.floor && map.width && map.depth && *shape_.floor <= cut_) {
            const Math::Vec3 size{static_cast<float>(*map.width), kFloorThick, static_cast<float>(*map.depth)};
            picture.Show({PieceKind::Floor}, Block({size.x / 2, *shape_.floor - kFloorThick / 2, size.z / 2}, 0, size, kFloorColor));
        } else {
            picture.Hide({PieceKind::Floor});
        }
        shownCut_ = cut_;
        thingsChanged_ = true;
        personChanged_ = true;
    }
    if (std::exchange(thingsChanged_, false)) ShowThings(picture);
    if (std::exchange(personChanged_, false)) ShowPerson(picture);
}

void LevelWindow::ShowThings(Picture& picture) {
    picture.HideAll(PieceKind::Thing);
    picture.HideAll(PieceKind::Arrow);
    for (const auto& object : followed_) {
        const auto box = BoxOf(*object);
        if (!box || !Shown(*box, cut_)) continue;
        const Kind& kind = *level_.Game().description.FindKind(object->Kind());
        const Piece block = Block(box->center, box->yaw, box->half * 2.0F, ColorOf(kind, object->Data()));
        picture.Show({PieceKind::Thing, object->Id()}, block);
        // From the foot of its front.
        Piece arrow{ArrowModel(), Shades(), block.at, kArrowColor};
        arrow.at.translation = box->center + Math::Rotate(block.at.rotation, {0, kOverGround - box->half.y, box->half.z});
        arrow.at.scale = {1, 1, 1};
        picture.Show({PieceKind::Arrow, object->Id()}, arrow);
    }
}

void LevelWindow::ShowPerson(Picture& picture) {
    picture.HideAll(PieceKind::Person);
    const auto& size = level_.Game().player;
    if (!size || !PersonShown()) return;
    const auto height = static_cast<float>(size->height);
    const auto wide = static_cast<float>(size->radius) * 2;
    const float head = height / 7;
    const Math::Vec3 foot = *person_;
    picture.Show({PieceKind::Person, 0}, Block(foot + Math::Vec3{0, (height - head) / 2, 0}, 0, {wide, height - head, wide / 2}, kPersonColor));
    picture.Show({PieceKind::Person, 1}, Block(foot + Math::Vec3{0, height - head / 2, 0}, 0, {head, head, head}, kHeadColor));
}

// ---- the view

void LevelWindow::Navigate(const bool hovered) {
    const ImGuiIO& io = ImGui::GetIO();
    const bool active = ImGui::IsItemActive();
    if (ImGui::IsItemActivated()) {
        const bool middle = ImGui::IsMouseDown(ImGuiMouseButton_Middle);
        const bool left = ImGui::IsMouseDown(ImGuiMouseButton_Left);
        hold_ = ImGui::IsMouseDown(ImGuiMouseButton_Right) ? Hold::Look
                : middle && io.KeyShift                    ? Hold::Pan
                : middle || (left && io.KeyAlt)            ? Hold::Orbit
                                                           : Hold::None;
        const auto box = ChosenBox();
        const Math::Ray ahead = Ahead();
        around_ = box ? box->center : ahead.origin + ahead.direction * Distance();
    }
    if (!active) hold_ = Hold::None;
    const ImVec2 moved = io.MouseDelta;
    switch (hold_) {
    case Hold::None: break;
    case Hold::Look: {
        Gui::Turn(view_, moved.x * kTurnPerPixel, moved.y * kTurnPerPixel);
        const auto held = [](const ImGuiKey key) { return ImGui::IsKeyDown(key) ? 1.0F : 0.0F; };
        const Math::Vec3 way{held(ImGuiKey_D) - held(ImGuiKey_A), held(ImGuiKey_E) - held(ImGuiKey_Q), held(ImGuiKey_W) - held(ImGuiKey_S)};
        Gui::Fly(view_, way * (kFlySpeed * (io.KeyShift ? kFlyFaster : 1.0F) * io.DeltaTime));
        break;
    }
    case Hold::Orbit: Gui::Orbit(view_, around_, moved.x * kTurnPerPixel, moved.y * kTurnPerPixel); break;
    case Hold::Pan: {
        // What was under the mouse stays under it.
        const float metres = 2 * std::tan(Gui::Projection().verticalFov / 2) * Math::Length(around_ - view_.eye) / viewSize_.y;
        Gui::Fly(view_, {-moved.x * metres, moved.y * metres, 0});
        break;
    }
    }
    if (hovered && io.MouseWheel != 0) Gui::Fly(view_, {0, 0, io.MouseWheel * kZoomPerNotch * Distance()});
    // A key typed into a text, or while a menu is open, is not the view's.
    if (io.WantTextInput || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup)) return;
    if (hold_ == Hold::None && ImGui::IsKeyPressed(ImGuiKey_F, false)) AimAtChosen();
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) Choose(std::nullopt);
}

void LevelWindow::PickAt(const ImVec2 mouse, const Seen& seen) {
    const auto ray = seen.RayAt(mouse);
    if (!ray) return;
    auto things = ThingsAt(level_.Objects(), level_.Game().description, level_.Walls(), *ray, cut_);
    std::size_t next = 0;
    // At the same point again: the one behind it.
    if (picked_ && std::hypot(mouse.x - picked_->at.x, mouse.y - picked_->at.y) < kSamePoint && picked_->things == things && chosen_) {
        const auto now = std::ranges::find(things, *chosen_);
        if (now != things.end()) next = static_cast<std::size_t>(now - things.begin() + 1) % things.size();
    }
    Choose(things.empty() ? std::nullopt : std::optional(things[next]));
    picked_ = Picked{mouse, std::move(things)};
}

void LevelWindow::DrawView(const Gui::Speech& speech, Picture& picture) {
    Refresh();
    const ImVec2 space = ImGui::GetContentRegionAvail();
    const ImVec2 size{std::max(space.x, 16.0F), std::max(space.y, 16.0F)};
    viewCorner_ = ImGui::GetCursorScreenPos();
    viewSize_ = size;
    if (std::exchange(lookAtAll_, false)) {
        // From the south, over the map.
        const float width = static_cast<float>(level_.Map().width.value_or(50));
        const float depth = static_cast<float>(level_.Map().depth.value_or(50));
        Gui::Turn(view_, 0, 0.8F);
        Gui::Aim(view_, {width / 2, low_, depth / 2}, std::max(width, depth) / 2, size.x / size.y);
        StandPerson();
    }
    ImGui::SetNextItemAllowOverlap();
    ImGui::InvisibleButton("view", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    const bool hovered = ImGui::IsItemHovered();
    Navigate(hovered);

    const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
    Seen seen;
    seen.corner = viewCorner_;
    seen.scale = {std::max(scale.x, 1e-3F), std::max(scale.y, 1e-3F)};
    const C::TargetSize pixels{{static_cast<std::int32_t>(size.x * seen.scale.x), static_cast<std::int32_t>(size.y * seen.scale.y)}, 1.0F};
    const T::Transform eye = Gui::TransformOf(view_);
    seen.camera = C::Compute(C::Camera{}, C::Projection{Gui::Projection()}, &pixels);
    seen.eye = T::GlobalTransform{T::ToMatrix(eye)};
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::GetIO().KeyAlt) PickAt(ImGui::GetIO().MousePos, seen);

    picture.eye = Picture::Eye{pixels, eye};
    ShowPieces(picture);
    if (picture.Target()) {
        ImGui::GetWindowDrawList()->AddImage(ImTextureRef(static_cast<ImTextureID>(GYO::Plugins::Imgui::ImguiTargetTexture(*picture.Target()))),
                                             viewCorner_, {viewCorner_.x + size.x, viewCorner_.y + size.y});
    }
    DrawThings(speech, seen);
    DrawTools(speech);
}

void LevelWindow::DrawThings(const Gui::Speech& speech, const Seen& seen) const {
    struct Label final {
        float distance;
        Math::Vec3 top;
        std::string text;
    };
    std::vector<Label> labels;
    const auto label = [&](const Math::Vec3 top, std::string text, const bool isChosen) {
        const Math::Vec3 way = top - view_.eye;
        const float distance = isChosen ? 0 : Math::Length(way);
        if (distance > kLabelReach) return;
        if (!isChosen) {
            const auto wall = level_.Walls().SolidAt({view_.eye, way}, cut_);
            if (wall && *wall < 1) return;
        }
        labels.push_back({distance, top, std::move(text)});
    };
    ImGui::PushClipRect(viewCorner_, {viewCorner_.x + viewSize_.x, viewCorner_.y + viewSize_.y}, true);
    for (const auto& object : followed_) {
        const auto box = BoxOf(*object);
        if (!box || !Shown(*box, cut_)) continue;
        const bool isChosen = chosen_ == object->Id();
        if (isChosen) DrawFrame(seen, *box, color::kChosen);
        label(box->center + Math::Vec3{0, box->half.y + kOverGround, 0}, NameOf(speech, *object), isChosen);
    }
    const auto& player = level_.Game().player;
    if (player && PersonShown()) {
        label(*person_ + Math::Vec3{0, static_cast<float>(player->height) + kOverGround, 0},
              speech("level.person", {{"height", Metres(player->height)}}), false);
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

void LevelWindow::DrawFrame(const Seen& seen, const ObjectBox& box, const ImU32 rgba) const {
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

void LevelWindow::DrawTools(const Gui::Speech& speech) {
    constexpr float kMargin = 14;
    constexpr ImVec2 kPane{124, 300};
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 8);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1);
    ImGui::SetCursorScreenPos({viewCorner_.x + viewSize_.x - kPane.x - kMargin, viewCorner_.y + kMargin});
    if (ImGui::BeginChild("roof", kPane, ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar)) {
        ImGui::PushFont(nullptr, Gui::kSmallSize);
        Gui::ColoredWrapped(color::kMuted, speech("level.roof"));
        ImGui::PopFont();
        constexpr float kSlider = 28;
        ImGui::SetCursorPosX((kPane.x - kSlider) / 2);
        float height = std::min(cut_, high_);
        const float left = ImGui::GetContentRegionAvail().y - ImGui::GetTextLineHeightWithSpacing();
        if (ImGui::VSliderFloat("##roof", {kSlider, std::max(left, 40.0F)}, &height, low_, high_, "")) CutAt(height);
        const std::string value = cut_ == kNoCut ? speech("level.roof_whole") : Metres(cut_);
        ImGui::SetCursorPosX((kPane.x - ImGui::CalcTextSize(value.c_str()).x) / 2);
        ImGui::TextUnformatted(value.c_str());
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    if (const auto& player = level_.Game().player) {
        ImGui::SetCursorScreenPos({viewCorner_.x + kMargin, viewCorner_.y + kMargin});
        if (ImGui::Button((speech("level.person_here", {{"height", Metres(player->height)}}) + "###person").c_str())) StandPerson();
    }
}

// ---- beside it

void LevelWindow::DrawList(const Gui::Speech& speech) {
    Refresh();
    Gui::Colored(color::kMuted, speech("level.things"));
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##filter", speech("level.filter").c_str(), &filter_);
    const Description& description = level_.Game().description;
    // The game's kinds in its order, then those only the scene has.
    std::vector<std::string> kinds;
    for (const Kind& kind : description.kinds) kinds.push_back(kind.kind);
    for (const auto& object : followed_) {
        if (std::ranges::find(kinds, object->Kind()) == kinds.end()) kinds.push_back(object->Kind());
    }
    const auto chosen = chosen_ ? level_.Objects().Find(*chosen_) : nullptr;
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
    const auto object = chosen_ ? level_.Objects().Find(*chosen_) : nullptr;
    Gui::Title(object ? NameOf(speech, *object) : level_.Map().id);
    Gui::ColoredWrapped(color::kMuted, object ? level_.Map().id : speech("level.count", {{"count", std::to_string(followed_.size())}}));
    ImGui::Separator();
    Problems own;
    std::ranges::copy_if(problems_, std::back_inserter(own), [&](const Problem& problem) { return problem.object == chosen_; });
    // What is wrong with all of it; with a field, it is at the field.
    for (const Problem& problem : own) {
        if (problem.member.empty()) Gui::ColoredWrapped(Gui::ColorOf(problem.severity), problem.Message(speech.words, speech.language));
    }
    if (!object) return;
    const Kind* kind = level_.Game().description.FindKind(object->Kind());
    if (kind == nullptr) Gui::ColoredWrapped(color::kWarning, speech("level.unknown_kind"));
    Gui::DrawFields(speech, kind != nullptr ? kind->fields : std::vector<Field>{}, object->Data(), own);
}

void LevelWindow::DrawHints(const Gui::Speech& speech) const {
    if (hold_ == Hold::Look) {
        Gui::KeyHint("W A S D", speech("hint.fly"));
        Gui::KeyHint("Q E", speech("hint.up_down"));
        Gui::KeyHint("Shift", speech("hint.faster"));
        return;
    }
    Gui::KeyHint(speech("hint.left"), speech("hint.choose"));
    Gui::KeyHint(speech("hint.right"), speech("hint.look"));
    Gui::KeyHint(speech("hint.wheel"), speech("hint.nearer"));
    Gui::KeyHint(speech("hint.middle"), speech(ChosenBox() ? "hint.around_chosen" : "hint.around"));
    if (ChosenBox()) Gui::KeyHint("F", speech("hint.aim"));
    if (chosen_) Gui::KeyHint("Esc", speech("hint.let_go"));
}

} // namespace editor::level::gui
