#pragma once

#include "engine/camera/Camera.hpp"
#include "engine/image/ImageData.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/orchestration/Setup.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/transform/Transform.hpp"

#include <compare>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string_view>

// What the 3D view shows: pieces and an eye, which the window's code changes, and the Systems that bring the World up to
// them. The picture is drawn into a render target of the view's size.
namespace editor::level::gui {

enum class PieceKind : std::uint8_t { Chunk = 1, Floor, Thing, Arrow, Person };

struct PieceKey final {
    PieceKind kind;
    std::uint64_t id = 0;
    friend auto operator<=>(const PieceKey&, const PieceKey&) = default;
};

struct Piece final {
    std::shared_ptr<const GYO::Engine::Model::ModelData> model;
    std::shared_ptr<const GYO::Engine::Image::ImageData> image;
    GYO::Engine::Transform::Transform at{};
    GYO::Engine::Render::Color8 color{255, 255, 255, 255};
};

// The World's Resource.
class Picture final {
public:
    static constexpr bool kInSummary = false;

    struct Eye final {
        GYO::Engine::Camera::TargetSize size;
        GYO::Engine::Transform::Transform at;
    };

    // In the place of the piece with that key.
    void Show(PieceKey key, Piece piece);
    void Hide(PieceKey key);
    void HideAll(PieceKind kind);
    void Clear();
    [[nodiscard]] std::size_t Count() const noexcept { return pieces_.size(); }

    // None: nothing is drawn this frame.
    std::optional<Eye> eye;
    // What was drawn into, from the second frame with an eye on.
    [[nodiscard]] const std::optional<GYO::Engine::Camera::CameraTarget>& Target() const noexcept { return target_; }

private:
    friend struct PictureSystems;

    std::map<PieceKey, Piece> pieces_;
    std::set<PieceKey> changed_;
    std::map<PieceKey, GYO::Kernel::EntityId> entities_;
    std::optional<GYO::Kernel::EntityId> camera_;
    std::optional<GYO::Engine::Camera::CameraTarget> target_;
    // The one before, which the window of the frame that changed it still shows.
    std::optional<GYO::Engine::Camera::CameraTarget> oldTarget_;
    GYO::Engine::Math::Vec2i targetSize_{};
};

// The System the picture's own run after, by its name: the window's, which changes the picture.
struct WindowSystem final {
    static constexpr std::string_view kName = "editor.Window";
};

// The Resource and its Systems.
void AddPicture(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace editor::level::gui
