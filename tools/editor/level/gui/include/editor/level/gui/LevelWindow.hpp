#pragma once

#include "editor/foundation/Settings.hpp"
#include "editor/foundation/gui/FlyView.hpp"
#include "editor/foundation/gui/Look.hpp"
#include "editor/level/Level.hpp"
#include "editor/level/MapShape.hpp"
#include "editor/level/gui/Picture.hpp"

#include "engine/camera/Camera.hpp"
#include "engine/math/geometry/Ray.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The maps' workspace: one map, the things in it, and the one that is chosen. The editor's window gives each part its
// place.
namespace editor::level::gui {

class LevelWindow final {
public:
    [[nodiscard]] static Result<LevelWindow> Open(std::shared_ptr<const Project> project, Workspace workspace, const std::string& map);

    // From where it was looked at last; one of another map is not used.
    void LookFrom(const LastView& last);
    // Fills in where it is looked at from; false, and nothing is, before it was.
    [[nodiscard]] bool WriteView(LastView& last) const;

    void DrawList(const editor::gui::Speech& speech);
    void DrawView(const editor::gui::Speech& speech, Picture& picture);
    void DrawProperties(const editor::gui::Speech& speech);
    // What the mouse and the keys do now, on the line that has begun.
    void DrawHints(const editor::gui::Speech& speech) const;

    [[nodiscard]] const Level& Document() const noexcept { return level_; }
    [[nodiscard]] const Problems& Wrong() const noexcept { return problems_; }

    [[nodiscard]] std::optional<std::uint64_t> Chosen() const noexcept { return chosen_; }
    void Choose(std::optional<std::uint64_t> id);
    // Brings the chosen thing to the middle of the view.
    void AimAtChosen();
    // What is from this height up is not shown; kNoCut: all of it is.
    void CutAt(float height);
    // Where the view is on the screen, once it was drawn.
    [[nodiscard]] ImVec2 MiddleOfView() const noexcept;
    [[nodiscard]] const editor::gui::FlyView& View() const noexcept { return view_; }

private:
    // The view as it is drawn this frame.
    struct Seen final {
        GYO::Engine::Camera::ComputedCamera camera;
        GYO::Engine::Transform::GlobalTransform eye;
        ImVec2 corner;
        ImVec2 scale; // pixels of the picture in one of the window

        [[nodiscard]] std::optional<ImVec2> OnScreen(GYO::Engine::Math::Vec3 point) const;
        [[nodiscard]] std::optional<GYO::Engine::Math::Ray> RayAt(ImVec2 mouse) const;
    };
    enum class Hold : std::uint8_t { None, Look, Orbit, Pan };
    struct Picked final {
        ImVec2 at;
        std::vector<std::uint64_t> things;
    };

    LevelWindow(Level level, MapShape shape);

    // Follows the document and the cut.
    void Refresh();
    void ShowPieces(Picture& picture);
    void ShowThings(Picture& picture);
    void ShowPerson(Picture& picture);

    void Navigate(bool hovered);
    void PickAt(ImVec2 mouse, const Seen& seen);
    void DrawThings(const editor::gui::Speech& speech, const Seen& seen) const;
    void DrawFrame(const Seen& seen, const ObjectBox& box, ImU32 color) const;
    void DrawTools(const editor::gui::Speech& speech);

    [[nodiscard]] std::string NameOf(const editor::gui::Speech& speech, const SceneObject& object) const;
    // In either language, or by its number.
    [[nodiscard]] bool IsFound(const editor::gui::Speech& speech, const SceneObject& object) const;
    [[nodiscard]] std::optional<ObjectBox> BoxOf(const SceneObject& object) const;
    [[nodiscard]] std::optional<ObjectBox> ChosenBox() const;
    [[nodiscard]] GYO::Engine::Math::Ray Ahead() const;
    // How far what is in the middle of the view is.
    [[nodiscard]] float Distance() const;
    // On the ground in the middle of the view; none where it has none.
    void StandPerson();
    [[nodiscard]] bool PersonShown() const;

    Level level_;
    MapShape shape_;
    std::shared_ptr<const GYO::Engine::Image::ImageData> palette_;
    // The lowest and the highest the map has.
    float low_ = 0;
    float high_ = 0;

    // The things as they were last looked at.
    bool checked_ = false;
    std::vector<std::shared_ptr<const SceneObject>> followed_;
    Problems problems_;
    float cut_ = kNoCut;
    // What the picture has: where each chunk is cut, and at which cut the rest is.
    std::vector<std::optional<std::int32_t>> chunkCuts_;
    std::optional<float> shownCut_;
    bool thingsChanged_ = true;
    bool personChanged_ = true;

    std::optional<std::uint64_t> chosen_;
    bool reveal_ = false; // in the list
    std::string filter_;
    std::optional<Picked> picked_;

    editor::gui::FlyView view_;
    ImVec2 viewCorner_{};
    ImVec2 viewSize_{1, 1};
    bool lookAtAll_ = true;
    Hold hold_ = Hold::None;
    GYO::Engine::Math::Vec3 around_{};
    std::optional<GYO::Engine::Math::Vec3> person_;
};

} // namespace editor::level::gui
