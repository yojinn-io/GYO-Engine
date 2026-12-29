#pragma once

// When a monster sounds (pvp-boss declaration 6.1): as an attack begins, as it strikes, as the part it exposes is covered
// again, and as the monster is dead. Told by the own player's step, as its marks on the ground are (MomentNow), so it is
// heard as it is seen. What sounds then is audio/sfx.json's monsters, by the character's and the attack's names.

#include "object_fps_pvp/character/CharacterDefinition.hpp"
#include "object_fps_pvp/present/SoundCues.hpp"
#include "object_fps_pvp/world/MonsterParts.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::client {

namespace O = GYO::Engine::Orchestration;
namespace PW = object_fps_pvp::world;

enum class MonsterMoment : std::uint8_t { Begins, Strikes, Covers, Falls };

// Tells each moment of one monster once. The first look at it is only where it stands: what was before is not told. An
// attack that comes to be known after it began is told whole, its begin then.
class MonsterSoundWatch final {
public:
    [[nodiscard]] std::vector<MonsterMoment> Observe(const character::CharacterDefinition& kind, const PW::ActMoment& moment);

private:
    // The step up to which all is told (none: not looked at yet).
    std::optional<std::uint64_t> told_;
    std::uint64_t since_ = 0;
    bool fallen_ = false;
};

// Those of this frame, for PlaySounds (a Resource).
struct PlacedSound final {
    present::SoundSettings::Cue cue;
    GYO::Engine::Math::Vec3 at{};
};
struct MonsterSounds final {
    static constexpr bool kInSummary = false;
    std::vector<PlacedSound> now;
};

// The clips the settings' monsters name.
[[nodiscard]] std::vector<std::string> MonsterClips(const present::SoundSettings& settings);
struct HearMonstersSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.HearMonsters";
};
void RegisterMonsterSoundTypes(O::WorldSetup& setup);
//   Main/Update     HearMonsters          MonsterSounds, this frame's
void BuildMonsterSounds(O::WorldSetup& setup);

} // namespace object_fps_pvp::client
