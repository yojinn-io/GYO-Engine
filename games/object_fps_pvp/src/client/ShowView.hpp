#pragma once

// The show of the arena's sky (present::Sky::timeUpShow; show-mechanism declaration): a timeline played around the moment
// the time limit is reached. Its marker time_up says which of its moments that is (none: its start), so it may begin before.
// It is seen and heard and no more: the Match knows nothing of it, and no rule reads it.
//
//   Main/Update      FollowShow   begins it once no more is left of the limit than comes before its marker, where it is by
//                                 then; keeps it with the limit until the limit is reached, and sets it right once then;
//                                 holds it with a single player's game; puts it away once the player sets off
//   Main/PostUpdate  WriteShow    each of its tracks into ShowValues, on kShow (after the timelines advance)
//                    SoundShow    its sounds (TimelineSounds)
//
// The sky, its fog, its light and the cameras work out their own first, and mix what ShowValues has over it: in Main/Update,
// so what is drawn is the show of the frame before (and the cameras, placed before FollowShow, put away a frame later).
//
// A track counts from its first key on. Its kinds, what each is bound to, and what it is a number of:
//   light.scale    "sky"             of the sky's light, how much of it there is (1: whole)
//   fog.color      "sky"             linear light
//   fog.density    "sky"             per metre
//   camera.shake   "eye"             degrees; the cameras only, never where the player aims
//   sky.number     a number's name   of the sky's material (present::SkyLook::numbers)
//   sky.color      a colour's name   ... of three values
//   show.weight    "show"            how much of all the above is the show's: 0 the sky's own, 1 (no such track) the show's
//   sound          any               TimelineSounds.hpp

#include "client/TimelineSounds.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/present/SkyCourse.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::client {

// The marker of a show that is the moment of the time limit.
inline constexpr std::string_view kTimeUpMarker = "time_up";

// The product's: a show's sounds outlive the World they began in, so that the next one can still end them.
struct ShowSounds final {
    explicit ShowSounds(GYO::Engine::Audio::Submitter* out) noexcept : sounds(out) {}
    TimelineSounds sounds;
};

// What the show gives this frame, on kShow (none of a thing: it stays the sky's own).
struct ShowValues final {
    static constexpr bool kInSummary = false;
    struct Number final {
        std::string name;
        std::size_t count = 0;  // its values in the sky's material
        std::vector<double> values;
        friend bool operator==(const Number&, const Number&) = default;
    };
    struct Fog final {
        std::optional<std::array<float, 3>> color;
        std::optional<float> density;
        friend bool operator==(const Fog&, const Fog&) = default;
    };
    std::optional<float> weight;
    std::optional<float> light;
    Fog fog;
    std::vector<Number> numbers;  // every number of the sky's; empty values: none given
    present::CameraTilt shake;

    // The sky's own with the show's over it.
    [[nodiscard]] float LightOver(float own) const noexcept;
    [[nodiscard]] std::optional<present::SkyFog> FogOver(const std::optional<present::SkyFog>& own) const noexcept;
    void NumbersOver(std::vector<present::SkyNumbers>& own) const;
    // What it adds to the cameras'.
    [[nodiscard]] present::CameraTilt Shake() const noexcept;

private:
    [[nodiscard]] float Weight() const noexcept { return weight.value_or(1.0F); }
};

// For what mixes ShowValues in to come after.
struct FollowShowSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.FollowShow";
};

void RegisterShowTypes(GYO::Engine::Orchestration::WorldSetup& setup);
void BuildShowView(GYO::Engine::Orchestration::WorldSetup& setup);
// After PrepareSky: kShow, with the names of the sky's numbers. sounds: nullptr, none are heard; holds: a single player's
// game, which its pause holds.
void PrepareShow(GYO::Kernel::World& world, std::shared_ptr<const PresentationContent> presentation, TimelineSounds* sounds, bool holds);
// Every Frame World: a show of the World before is gone, and its sounds with it.
void LetGoOfShow(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace object_fps_pvp::client
