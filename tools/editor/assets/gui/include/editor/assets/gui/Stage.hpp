#pragma once

#include "editor/assets/Motion.hpp"
#include "editor/foundation/gui/CameraPicture.hpp"
#include "editor/foundation/gui/Shapes.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Setup.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/transform/Transform.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

// Where a model is looked at: what stands there and two eyes, which the window's code changes, and the Systems that bring
// the World up to them. The other 3D views of the editor do not see it, nor it theirs.
namespace editor::assets::gui {

// A mesh of a model.
struct Standing final {
    editor::gui::ModelRef model;
    std::uint32_t mesh = 0;
    editor::gui::ImageRef image{};
    GYO::Engine::Render::Color8 color{255, 255, 255, 255};
    GYO::Engine::Transform::Transform at{};
    bool isLit = false;       // as the game's own light would; or in its colours as they are
    bool isBefore = true;     // seen by the eye on what there is
    bool isAfter = true;      // seen by the eye on what there would be
    std::optional<std::size_t> pose{}; // one of the poses; none: as it is at rest
};

// The World's Resource.
class Stage final {
public:
    static constexpr bool kInSummary = false;

    editor::gui::CameraPicture before;
    editor::gui::CameraPicture after;

    // In place of all that stood there.
    void Show(std::vector<Standing> standing) {
        standing_ = std::move(standing);
        isNew_ = true;
    }

    // Those of what stands there, each frame.
    void Move(std::vector<Pose> poses) { poses_ = std::move(poses); }

private:
    friend struct StageSystems;

    std::vector<Standing> standing_;
    std::vector<Pose> poses_;
    bool isNew_ = false;
    std::vector<GYO::Kernel::EntityId> entities_;
    std::optional<GYO::Kernel::EntityId> light_;
};

// The Resource and its Systems, which run after the window's.
void AddStage(GYO::Engine::Orchestration::WorldSetup& setup, const GYO::Kernel::OrderTarget& window);

} // namespace editor::assets::gui
