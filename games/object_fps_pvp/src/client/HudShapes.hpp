#pragma once

// The HUD's blocks its document cannot draw, as shapes: what stands around the crosshair, the red of a hit at the picture's
// edge, the plates and bars of the labels over the heads. How each looks is its settings file's. In the HUD camera's units
// (kHudCanvas), y up, the crosshair (or the label's place) at the origin.
//
// The HUD camera draws without antialiasing, so every shape fades out over one unit across its edge; one with a dark edge
// is drawn first wider in that colour.

#include "object_fps_pvp/present/FocusCard.hpp"
#include "object_fps_pvp/present/HitFeedback.hpp"
#include "object_fps_pvp/present/Overhead.hpp"

#include "engine/math/geometry/Rect.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/render/Drawables.hpp"

#include <array>
#include <optional>
#include <vector>

namespace object_fps_pvp::client {

// A settings' colour at an alpha.
[[nodiscard]] GYO::Engine::Render::Color8 Ink(const std::array<float, 3>& rgb, float alpha) noexcept;

// The red at the edge of a picture of this size: clear within the sample's share of the way from the middle to a corner.
[[nodiscard]] GYO::Engine::Render::Shape2d RedEdge(const present::HitFeedbackSample::Edge& edge, GYO::Engine::Math::Vec2 size);
// An arc toward each attacker (0 straight up, positive to the right).
[[nodiscard]] GYO::Engine::Render::Shape2d HitArcs(const present::HitFeedbackSettings::Direction& look,
                                                   const std::vector<present::HitFeedbackSample::Direction>& shown);
// Four strokes along the diagonals.
[[nodiscard]] GYO::Engine::Render::Shape2d HitMarkerShape(const present::HitFeedbackSettings::HitMarker& look, const present::HitMarkerSample& sample);
// A ring filled clockwise from the top as far as done, in [0, 1].
[[nodiscard]] GYO::Engine::Render::Shape2d ProgressRing(const present::FocusCardSettings::Ring& look, const std::array<float, 3>& color, float done);

// Where a label's parts are around its place: the bar's middle, which stays there with a name over it or none; a name
// alone has its plate's bottom there. name: the name's size as it is drawn (none: it does not show).
struct LabelPlaces final {
    GYO::Engine::Math::Rect plate;    // its lower left corner and its size
    float radius = 0.0F;
    GYO::Engine::Math::Vec2 name{};   // the middle of the name
};
[[nodiscard]] LabelPlaces PlaceLabel(const present::OverheadSettings::Label& look, std::optional<GYO::Engine::Math::Vec2> name, bool bar);
[[nodiscard]] GYO::Engine::Render::Shape2d LabelPlate(const present::OverheadSettings::Plate& look, const LabelPlaces& places, float alpha);
// low: the bar's colour for little health.
[[nodiscard]] GYO::Engine::Render::Shape2d LabelBar(const present::OverheadSettings::Bar& look, bool low, float fraction, float alpha);

} // namespace object_fps_pvp::client
