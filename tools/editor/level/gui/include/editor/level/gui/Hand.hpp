#pragma once

#include "editor/level/Level.hpp"

#include "engine/math/geometry/Ray.hpp"

#include <cstdint>
#include <memory>
#include <optional>

// A thing held by the mouse: a new one, one that is moved, or a copy. It goes along the ground, and where it is let go
// it is put by one operation, so nothing in the document changes before.
namespace editor::level::gui {

class Hand final {
public:
    enum class Does : std::uint8_t { Add = 1, Move, Copy };

    // thing: as it was, or as a new one is. grip: where the mouse has it, from its place.
    Hand(const Does does, std::shared_ptr<const SceneObject> thing, const std::uint64_t from, const GYO::Engine::Math::Vec3 grip)
        : does_(does), thing_(std::move(thing)), from_(from), grip_(grip) {}

    // Under the ray, on the step's grid; what it is held over then is no ground, a moved one stays where it was last.
    void Follow(const Level& level, const GYO::Engine::Math::Ray& ray, float cut, double step);
    // Out of the view there is nowhere to put a new one.
    void Leave();

    [[nodiscard]] Does What() const noexcept { return does_; }
    // The kind of it, and the one in the document it is or is a copy of.
    [[nodiscard]] const std::string& Kind() const noexcept { return thing_->Kind(); }
    [[nodiscard]] std::uint64_t From() const noexcept { return from_; }
    // As it would be; none while it is nowhere.
    [[nodiscard]] const std::shared_ptr<const SceneObject>& Shown() const noexcept { return shown_; }
    [[nodiscard]] const Placement& Place() const noexcept { return place_; }
    [[nodiscard]] bool Fits() const noexcept { return fits_; }

private:
    Does does_;
    std::shared_ptr<const SceneObject> thing_;
    std::uint64_t from_;
    GYO::Engine::Math::Vec3 grip_;
    Placement place_;
    std::shared_ptr<const SceneObject> shown_;
    bool fits_ = false;
};

} // namespace editor::level::gui
