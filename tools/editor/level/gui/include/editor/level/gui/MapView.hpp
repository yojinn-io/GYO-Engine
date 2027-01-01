#pragma once

#include "editor/foundation/gui/EyeHand.hpp"
#include "editor/foundation/gui/Look.hpp"
#include "editor/level/MapShape.hpp"
#include "editor/level/gui/Picture.hpp"

#include "engine/camera/Camera.hpp"
#include "engine/math/geometry/Ray.hpp"

#include <imgui.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

// How a map is looked at: the eye and what moves it, the height the map is cut at, a person to compare with, and the
// pieces of the picture that are the map's own. What stands in the map is not here.
namespace editor::level::gui {

// A box as a piece of the picture.
[[nodiscard]] Piece Block(GYO::Engine::Math::Vec3 center, float yaw, GYO::Engine::Math::Vec3 size, GYO::Engine::Render::Color8 color);

class MapView final {
public:
    // The view as it is drawn this frame.
    struct Seen final {
        GYO::Engine::Camera::ComputedCamera camera;
        GYO::Engine::Transform::GlobalTransform eye;
        ImVec2 corner;
        ImVec2 size;
        ImVec2 scale; // pixels of the picture in one of the window

        [[nodiscard]] std::optional<ImVec2> OnScreen(GYO::Engine::Math::Vec3 point) const;
        // The nearest point of the view.
        [[nodiscard]] ImVec2 Within(ImVec2 mouse) const;
        // None outside the view.
        [[nodiscard]] std::optional<GYO::Engine::Math::Ray> RayAt(ImVec2 mouse) const;
    };
    using Hold = editor::gui::EyeHand::Hold;

    // walls: SolidOf the shape, here and below; the document has them.
    MapView(MapShape shape, const MapEntry& map, std::optional<PlayerSize> player, const Solid& walls);

    void LookFrom(const editor::gui::FlyView& from, const Solid& walls);
    [[nodiscard]] const editor::gui::FlyView& Eye() const noexcept { return eye_; }
    // Before it was drawn once it has looked at nothing.
    // What things are put to, in metres.
    [[nodiscard]] double Step() const noexcept { return step_; }
    [[nodiscard]] bool HasLooked() const noexcept { return !lookAtAll_; }
    void Aim(const ObjectBox& box);
    // All of the map, from where a map that is opened first is seen.
    void LookAtAll() noexcept { lookAtAll_ = true; }
    // What is from this height up is not shown; kNoCut: all of it is.
    void CutAt(float height);
    [[nodiscard]] float Cut() const noexcept { return cut_; }
    [[nodiscard]] ImVec2 Middle() const noexcept;
    // What the middle of the view shows, and the way one looks at it; none where it shows nothing. Before the view was drawn,
    // that of the whole map.
    struct Ahead final {
        GYO::Engine::Math::Vec3 point;
        float yaw;
    };
    [[nodiscard]] std::optional<Ahead> InMiddle(const Solid& walls) const;
    // How far it goes, by now.
    void Spread(const MapEntry& map);
    [[nodiscard]] Hold Held() const noexcept { return hand_.Held(); }

    // The view takes the space there is, and the mouse there moves the eye: about the box when there is one.
    [[nodiscard]] Seen Draw(const Solid& walls, const std::optional<ObjectBox>& around, Picture& picture);
    // The slider of the cut and the button of the person, over the view. Returns how far down the buttons at the left go.
    [[nodiscard]] float DrawTools(const editor::gui::Speech& speech, const Solid& walls);

    struct Person final {
        GYO::Engine::Math::Vec3 foot;
        double height;
    };
    [[nodiscard]] std::optional<Person> PersonShown() const;

private:
    void Navigate(const Solid& walls, const std::optional<ObjectBox>& around);
    void Zoom(const Solid& walls, const std::optional<ObjectBox>& around, float notches);
    void Show(Picture& picture);
    void ShowPerson(Picture& picture) const;

    // From the south, over the map.
    [[nodiscard]] editor::gui::FlyView OverAll() const;
    // The point in the middle of the view that the eye goes about: what is there when it is first asked for, then as far
    // ahead as the eye was brought to it, so that going nearer and back ends where it began.
    [[nodiscard]] GYO::Engine::Math::Vec3 LookedAt(const Solid& walls);
    [[nodiscard]] float Nearest() const noexcept;
    // A ball with all of the map's ground in it.
    [[nodiscard]] std::pair<GYO::Engine::Math::Vec3, float> Whole() const;
    [[nodiscard]] float Aspect() const noexcept { return size_.x / size_.y; }
    // On the ground in the middle of the view; nowhere where it has none.
    void StandPerson(const Solid& walls);

    MapShape shape_;
    std::shared_ptr<const GYO::Engine::Image::ImageData> palette_;
    std::optional<GYO::Engine::Math::Vec2> extent_;
    std::optional<PlayerSize> player_;
    // The lowest and the highest the map has.
    float low_ = 0;
    float high_ = 0;

    float cut_ = kNoCut;
    // What the picture has: where each chunk is cut, and at which cut the rest is.
    std::vector<std::optional<std::int32_t>> chunkCuts_;
    std::optional<float> shownCut_;
    std::optional<GYO::Engine::Math::Vec3> person_;
    bool personChanged_ = true;

    editor::gui::FlyView eye_;
    std::optional<float> away_; // from the eye to LookedAt
    // What the wheel goes about stays the same until something else moves the eye or is chosen: as many notches back
    // are the way back, also when the chosen thing comes into the view on the way.
    struct Zooming final {
        std::optional<std::array<float, 3>> chosen;
        bool isAboutIt = false;
    };
    std::optional<Zooming> zooming_;
    ImVec2 corner_{};
    ImVec2 size_{1, 1};
    bool lookAtAll_ = true;
    double step_ = 0.5;
    editor::gui::EyeHand hand_;
};

} // namespace editor::level::gui
