#include "editor/level/gui/MapView.hpp"

#include "Models.hpp"

#include "editor/level/Picking.hpp"

#include "plugins/imgui/ImguiFrame.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace editor::level::gui {
namespace {

namespace C = GYO::Engine::Camera;
namespace Gui = editor::gui;
namespace Math = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;
namespace color = editor::gui::color;

constexpr float kTurnPerPixel = 0.005F;
constexpr float kFlySpeed = 12.0F; // metres a second
constexpr float kFlyFaster = 4.0F; // times, with Shift
// The wheel, as in the voxel map editor: what is left of the way to the point after a notch nearer, and from two cells to
// all of the map. A notch back is the inverse, so that as many of them end where they began.
constexpr float kZoomPerNotch = 0.9F;
constexpr float kNearestCells = 2.0F;
constexpr float kAroundThing = 1.5F; // metres that are seen beside a thing gone to
constexpr float kAheadOfNothing = 10.0F; // how far what is ahead is taken to be when there is nothing
// The floor a map without a ground of its own stands on.
constexpr float kFloorThick = 0.05F;
constexpr R::Color8 kFloorColor{150, 156, 150, 255};
constexpr R::Color8 kPersonColor{70, 105, 165, 255};
constexpr R::Color8 kHeadColor{225, 185, 155, 255};

// The way an eye looks.
Math::Ray RayOf(const Gui::FlyView& eye) {
    return {eye.eye, Math::Rotate(Gui::TransformOf(eye).rotation, {0, 0, 1})};
}

} // namespace

Piece Block(const Math::Vec3 center, const float yaw, const Math::Vec3 size, const R::Color8 rgba) {
    T::Transform at;
    at.translation = center;
    at.rotation = Math::MakeQuaternionFromAxisAngle({0, 1, 0}, yaw);
    at.scale = size;
    return {CubeModel(), Shades(), at, rgba};
}

std::optional<ImVec2> MapView::Seen::OnScreen(const Math::Vec3 point) const {
    const auto pixel = C::WorldToViewport(camera, eye, point);
    if (!pixel) return std::nullopt;
    return ImVec2(corner.x + pixel->x / scale.x, corner.y + pixel->y / scale.y);
}

ImVec2 MapView::Seen::Within(const ImVec2 mouse) const {
    return {std::clamp(mouse.x, corner.x, corner.x + size.x), std::clamp(mouse.y, corner.y, corner.y + size.y)};
}

std::optional<Math::Ray> MapView::Seen::RayAt(const ImVec2 mouse) const {
    if (mouse.x < corner.x || mouse.y < corner.y || mouse.x > corner.x + size.x || mouse.y > corner.y + size.y) return std::nullopt;
    const auto ray = C::ViewportToWorld(camera, eye, {(mouse.x - corner.x) * scale.x, (mouse.y - corner.y) * scale.y});
    return ray ? std::optional(*ray) : std::nullopt;
}

MapView::MapView(MapShape shape, const MapEntry& map, std::optional<PlayerSize> player, const Solid& walls)
    : shape_(std::move(shape)), palette_(PaletteOf(shape_.index)), player_(player), low_(shape_.floor.value_or(0)), high_(low_),
      chunkCuts_(shape_.chunks.size()) {
    if (map.width && map.depth) extent_ = {static_cast<float>(*map.width), static_cast<float>(*map.depth)};
    for (const Math::Aabb& box : walls.Boxes()) {
        low_ = std::min(low_, box.minimum.y);
        high_ = std::max(high_, box.maximum.y);
    }
}

void MapView::LookFrom(const Gui::FlyView& from, const Solid& walls) {
    eye_ = from;
    lookAtAll_ = false;
    away_.reset();
    zooming_.reset();
    StandPerson(walls);
}

void MapView::Aim(const ObjectBox& box) {
    Gui::Aim(eye_, box.center, Math::Length(box.half) + kAroundThing, Aspect());
    away_ = Math::Length(box.center - eye_.eye);
    zooming_.reset();
}

void MapView::CutAt(const float height) {
    // On the map's cells, so that a floor is cut or whole; the picture, the mouse and the walls all use this one.
    const float cell = shape_.index.cellSize;
    const float cut = height >= high_ ? kNoCut : std::round(height / cell) * cell;
    if (std::exchange(cut_, cut) != cut) away_.reset(); // what was looked at may be hidden now
}

ImVec2 MapView::Middle() const noexcept {
    return {corner_.x + size_.x / 2, corner_.y + size_.y / 2};
}

Gui::FlyView MapView::OverAll() const {
    const auto [center, radius] = Whole();
    Gui::FlyView eye;
    Gui::Turn(eye, 0, 0.8F);
    Gui::Aim(eye, center, radius, Aspect());
    return eye;
}

std::optional<MapView::Ahead> MapView::InMiddle(const Solid& walls) const {
    const Gui::FlyView eye = lookAtAll_ ? OverAll() : eye_;
    const Math::Ray ahead = RayOf(eye);
    const auto t = walls.SolidAt(ahead, cut_);
    return t ? std::optional(Ahead{Math::PointAt(ahead, *t), eye.yaw}) : std::nullopt;
}

Math::Vec3 MapView::LookedAt(const Solid& walls) {
    const Math::Ray ahead = RayOf(eye_);
    if (!away_) away_ = std::max(walls.SolidAt(ahead, cut_).value_or(kAheadOfNothing), Nearest());
    return ahead.origin + ahead.direction * *away_;
}

float MapView::Nearest() const noexcept { return kNearestCells * shape_.index.cellSize; }

std::pair<Math::Vec3, float> MapView::Whole() const {
    const Math::Vec2 extent = extent_.value_or(Math::Vec2{50, 50});
    return {{extent.x / 2, low_, extent.y / 2}, std::hypot(extent.x, extent.y) / 2};
}

void MapView::StandPerson(const Solid& walls) {
    person_ = walls.GroundAt(RayOf(eye_), cut_);
    personChanged_ = true;
}

std::optional<MapView::Person> MapView::PersonShown() const {
    if (!player_ || !person_ || !Shown(ObjectBox{*person_, {}, 0}, cut_)) return std::nullopt;
    return Person{*person_, player_->height};
}

// ---- the picture

void MapView::Show(Picture& picture) {
    if (shownCut_ != cut_) {
        for (std::size_t i = 0; i < shape_.chunks.size(); ++i) {
            const std::int32_t cut = CutIn(shape_.chunks[i], shape_.index, cut_);
            if (chunkCuts_[i] == cut) continue;
            chunkCuts_[i] = cut;
            const PieceKey key{PieceKind::Chunk, i};
            if (auto model = ModelOf(CutChunk(shape_.chunks[i], cut), shape_.index)) picture.Show(key, {std::move(model), palette_});
            else picture.Hide(key);
        }
        // The floor the mouse and the walls have.
        if (shape_.floor && extent_ && *shape_.floor <= cut_) {
            const Math::Vec3 size{extent_->x, kFloorThick, extent_->y};
            picture.Show({PieceKind::Floor}, Block({size.x / 2, *shape_.floor - kFloorThick / 2, size.z / 2}, 0, size, kFloorColor));
        } else {
            picture.Hide({PieceKind::Floor});
        }
        shownCut_ = cut_;
        personChanged_ = true;
    }
    if (std::exchange(personChanged_, false)) ShowPerson(picture);
}

void MapView::ShowPerson(Picture& picture) const {
    picture.HideAll(PieceKind::Person);
    const auto person = PersonShown();
    if (!person) return;
    const auto height = static_cast<float>(person->height);
    const auto wide = static_cast<float>(player_->radius) * 2;
    const float head = height / 7;
    const Math::Vec3 foot = person->foot;
    picture.Show({PieceKind::Person, 0}, Block(foot + Math::Vec3{0, (height - head) / 2, 0}, 0, {wide, height - head, wide / 2}, kPersonColor));
    picture.Show({PieceKind::Person, 1}, Block(foot + Math::Vec3{0, height - head / 2, 0}, 0, {head, head, head}, kHeadColor));
}

// ---- the view

void MapView::Navigate(const Solid& walls, const std::optional<ObjectBox>& around) {
    const ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsItemActivated()) {
        const bool middle = ImGui::IsMouseDown(ImGuiMouseButton_Middle);
        const bool left = ImGui::IsMouseDown(ImGuiMouseButton_Left);
        hold_ = ImGui::IsMouseDown(ImGuiMouseButton_Right) ? Hold::Look
                : middle && io.KeyShift                    ? Hold::Pan
                : middle || (left && io.KeyAlt)            ? Hold::Orbit
                                                           : Hold::None;
        around_ = around ? around->center : LookedAt(walls);
    }
    if (!ImGui::IsItemActive()) hold_ = Hold::None;
    if (hold_ != Hold::None) zooming_.reset();
    const ImVec2 moved = io.MouseDelta;
    switch (hold_) {
    case Hold::None: break;
    case Hold::Look: {
        Gui::Turn(eye_, moved.x * kTurnPerPixel, moved.y * kTurnPerPixel);
        const auto held = [](const ImGuiKey key) { return ImGui::IsKeyDown(key) ? 1.0F : 0.0F; };
        const Math::Vec3 way{held(ImGuiKey_D) - held(ImGuiKey_A), held(ImGuiKey_E) - held(ImGuiKey_Q), held(ImGuiKey_W) - held(ImGuiKey_S)};
        Gui::Fly(eye_, way * (kFlySpeed * (io.KeyShift ? kFlyFaster : 1.0F) * io.DeltaTime));
        away_.reset(); // something else is in the middle now
        break;
    }
    case Hold::Orbit: Gui::Orbit(eye_, around_, moved.x * kTurnPerPixel, moved.y * kTurnPerPixel); break;
    case Hold::Pan: {
        // What was under the mouse stays under it.
        const float metres = 2 * std::tan(Gui::Projection().verticalFov / 2) * Math::Length(around_ - eye_.eye) / size_.y;
        Gui::Fly(eye_, {-moved.x * metres, moved.y * metres, 0});
        break;
    }
    }
    if (ImGui::IsItemHovered() && io.MouseWheel != 0) Zoom(walls, around, io.MouseWheel);
}

void MapView::Zoom(const Solid& walls, const std::optional<ObjectBox>& around, const float notches) {
    const Math::Vec3 middle = LookedAt(walls);
    // About the chosen thing, unless it is not in the view: the eye would go aside.
    const auto chosen = around ? std::optional(std::array{around->center.x, around->center.y, around->center.z}) : std::nullopt;
    if (!zooming_ || zooming_->chosen != chosen) zooming_ = Zooming{chosen, around && Gui::Sees(eye_, around->center, Aspect())};
    const bool isAboutIt = zooming_->isAboutIt;
    const Math::Vec3 about = isAboutIt ? around->center : middle;
    const float away = Math::Length(eye_.eye - about);
    const float nearest = Nearest() + (isAboutIt ? Math::Length(around->half) : 0);
    // An eye that flew past an end is not thrown back to it.
    const float next = std::clamp(away * std::pow(kZoomPerNotch, notches), std::min(away, nearest), std::max(away, Gui::AwayToSee(Whole().second, Aspect())));
    Gui::Zoom(eye_, about, next / away);
    away_ = std::max(*away_ * next / away, Nearest());
}

MapView::Seen MapView::Draw(const Solid& walls, const std::optional<ObjectBox>& around, Picture& picture) {
    const ImVec2 space = ImGui::GetContentRegionAvail();
    corner_ = ImGui::GetCursorScreenPos();
    size_ = {std::max(space.x, 16.0F), std::max(space.y, 16.0F)};
    if (std::exchange(lookAtAll_, false)) {
        zooming_.reset();
        eye_ = OverAll();
        // To the ground there, which may be over the lowest of the map.
        away_ = walls.SolidAt(RayOf(eye_), cut_).value_or(Math::Length(Whole().first - eye_.eye));
        if (!person_) StandPerson(walls);
    }
    ImGui::SetNextItemAllowOverlap();
    ImGui::InvisibleButton("view", size_, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    Navigate(walls, around);

    const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
    Seen seen;
    seen.corner = corner_;
    seen.size = size_;
    seen.scale = {std::max(scale.x, 1e-3F), std::max(scale.y, 1e-3F)};
    const C::TargetSize pixels{{static_cast<std::int32_t>(size_.x * seen.scale.x), static_cast<std::int32_t>(size_.y * seen.scale.y)}, 1.0F};
    const T::Transform eye = Gui::TransformOf(eye_);
    seen.camera = C::Compute(C::Camera{}, C::Projection{Gui::Projection()}, &pixels);
    seen.eye = T::GlobalTransform{T::ToMatrix(eye)};

    picture.eye = Picture::Eye{pixels, eye};
    Show(picture);
    if (picture.Target()) {
        ImGui::GetWindowDrawList()->AddImage(ImTextureRef(static_cast<ImTextureID>(GYO::Plugins::Imgui::ImguiTargetTexture(*picture.Target()))),
                                             corner_, {corner_.x + size_.x, corner_.y + size_.y});
    }
    return seen;
}

float MapView::DrawTools(const Gui::Speech& speech, const Solid& walls) {
    constexpr float kMargin = 14;
    constexpr float kLeastPane = 124;
    const std::string title = speech("level.roof");
    const std::string value = cut_ == kNoCut ? speech("level.roof_whole") : Gui::Metres(cut_);
    ImGui::PushFont(nullptr, Gui::kSmallSize);
    const float titleWidth = ImGui::CalcTextSize(title.c_str()).x;
    ImGui::PopFont();
    const float words = std::max({titleWidth, ImGui::CalcTextSize(speech("level.roof_whole").c_str()).x, ImGui::CalcTextSize(value.c_str()).x});
    const ImVec2 pane{std::max(std::ceil(words) + 2 * (ImGui::GetStyle().WindowPadding.x + 1), kLeastPane), 300};
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 8);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1);
    ImGui::SetCursorScreenPos({corner_.x + size_.x - pane.x - kMargin, corner_.y + kMargin});
    if (ImGui::BeginChild("roof", pane, ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar)) {
        ImGui::PushFont(nullptr, Gui::kSmallSize);
        Gui::Colored(color::kMuted, title);
        ImGui::PopFont();
        constexpr float kSlider = 28;
        ImGui::SetCursorPosX((pane.x - kSlider) / 2);
        float height = std::min(cut_, high_);
        const float left = ImGui::GetContentRegionAvail().y - ImGui::GetTextLineHeightWithSpacing();
        if (ImGui::VSliderFloat("##roof", {kSlider, std::max(left, 40.0F)}, &height, low_, high_, "")) CutAt(height);
        ImGui::SetCursorPosX((pane.x - ImGui::CalcTextSize(value.c_str()).x) / 2);
        ImGui::TextUnformatted(value.c_str());
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::SetCursorScreenPos({corner_.x + kMargin, corner_.y + kMargin});
    const auto name = [&](const double step) { return speech("level.snap", {{"length", Gui::Metres(step)}}); };
    ImGui::SetNextItemWidth(ImGui::CalcTextSize(name(0.25).c_str()).x + 2 * ImGui::GetStyle().FramePadding.x + ImGui::GetFrameHeight());
    if (ImGui::BeginCombo("##snap", name(step_).c_str())) {
        for (const double step : {0.1, 0.25, 0.5, 1.0}) {
            if (ImGui::Selectable(name(step).c_str(), step == step_)) step_ = step;
        }
        ImGui::EndCombo();
    }
    if (player_) {
        const std::string person = speech("level.person_here", {{"height", Gui::Metres(player_->height)}});
        // Whole: under the other where the roof's slider leaves no room beside it.
        const float right = ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + ImGui::CalcTextSize(person.c_str()).x + 2 * ImGui::GetStyle().FramePadding.x;
        if (right <= corner_.x + size_.x - pane.x - 2 * kMargin) ImGui::SameLine();
        else ImGui::SetCursorScreenPos({corner_.x + kMargin, ImGui::GetCursorScreenPos().y});
        if (ImGui::Button((person + "###person").c_str())) StandPerson(walls);
    }
    return ImGui::GetItemRectMax().y - corner_.y;
}

} // namespace editor::level::gui
