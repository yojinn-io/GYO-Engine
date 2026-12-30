// When a monster's attack is marked on the ground and when it sounds, step by step, without a World (client/MonsterMarks.hpp,
// client/MonsterSounds.hpp; pvp-boss declaration 10.2: A1, A6); and what the Client's files leave out of it. That it is
// drawn and heard is ClientTests.cpp's.
#include <doctest/doctest.h>

#include "client/MonsterMarks.hpp"
#include "client/MonsterSounds.hpp"
#include "object_fps_pvp/client/MonsterContent.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {
namespace C = object_fps_pvp::character;
namespace Math = GYO::Engine::Math;
namespace PC = object_fps_pvp::client;
namespace PW = object_fps_pvp::world;
namespace present = object_fps_pvp::present;
namespace sim = object_fps_pvp::sim;

constexpr std::uint64_t kStep = 10'000'000;  // 10 ms
constexpr std::uint64_t kSince = 500, kStrike = kSince + 100, kCovers = kStrike + 40;
constexpr Math::Vec3 kLanding{3.0F, 0.0F, 4.0F};

// A circle that opens a part, and an arc.
C::CharacterDefinition Kind() {
    C::CharacterDefinition kind;
    kind.name = "stone";
    sim::MeleeAttack drop;
    drop.name = "drop";
    drop.shape = sim::AttackShape::Circle;
    drop.radiusMetres = 2.0F;
    drop.heightMetres = 1.0F;
    drop.landings = 2;
    drop.windupSeconds = 1.0;
    drop.recoverySeconds = 1.0;
    drop.cooldownSeconds = 3.0;
    drop.exposes = sim::Exposure{sim::HitPart{1}, 0.4};
    sim::MeleeAttack swing = drop;
    swing.name = "swing";
    swing.shape = sim::AttackShape::Arc;
    swing.landings = 0;
    swing.exposes.reset();
    kind.attacks = {drop, swing};
    return kind;
}
PW::ActMoment At(const std::uint64_t tick, const std::uint8_t attack = 0, const std::optional<std::uint64_t> stopped = std::nullopt) {
    PW::MonsterAct act{attack, kSince, 2, {kLanding, kLanding * 2.0F}};
    if (attack == 1) act = PW::MonsterAct{attack, kSince};
    return {act, tick, kStep, stopped};
}
} // namespace

TEST_CASE("client: marks: one a landing from the attack's begin to its strike, filled evenly; none of an arc, nor of a dead one") {
    const C::CharacterDefinition kind = Kind();
    const PW::MonsterBody body{{0.0F, 0.0F, 0.0F}, 0.0F};
    const auto marks = [&](const PW::ActMoment& moment) { return PC::GroundMarksOf(kind, body, moment); };
    for (const auto& [tick, share] : {std::pair{kSince, 0.0F}, std::pair{kSince + 25, 0.25F}, std::pair{kStrike - 1, 0.99F}, std::pair{kStrike, 1.0F}}) {
        CAPTURE(tick);
        const auto now = marks(At(tick));
        REQUIRE_MESSAGE(now.size() == 2U, "[boss-marks]");
        for (const PC::GroundMark& mark : now) CHECK_MESSAGE(mark.share == doctest::Approx(share), "[boss-marks]");
        CHECK_MESSAGE(Math::Distance(now[1].ground.from, kLanding * 2.0F) == 0.0F, "[boss-marks] each at its own");
    }
    CHECK_MESSAGE(marks(At(kSince - 1)).empty(), "[boss-marks]");
    CHECK_MESSAGE(marks(At(kStrike + 1)).empty(), "[boss-marks]");
    CHECK_MESSAGE(marks(At(kSince + 25, 1)).empty(), "[boss-marks-arc]");
    CHECK_MESSAGE(marks(At(kSince + 25, 0, kSince + 25)).empty(), "[boss-marks-dead]");
    CHECK_MESSAGE(marks(At(kSince + 24, 0, kSince + 25)).size() == 2U, "[boss-marks-dead] not before");
}

TEST_CASE("client: monster sounds: each moment is told once, however the steps come; what was before it is first seen is not") {
    using PC::MonsterMoment;
    using Moments = std::vector<MonsterMoment>;
    const C::CharacterDefinition kind = Kind();
    const auto watch = [&](const std::vector<PW::ActMoment>& looks) {
        PC::MonsterSoundWatch watched;
        Moments told;
        for (const PW::ActMoment& look : looks) {
            for (const MonsterMoment one : watched.Observe(kind, look)) told.push_back(one);
        }
        return told;
    };
    const PW::ActMoment idle{PW::MonsterAct{}, kSince - 5, kStep, std::nullopt};
    const Moments whole{MonsterMoment::Begins, MonsterMoment::Strikes, MonsterMoment::Covers};
    std::vector<PW::ActMoment> every{idle};
    for (std::uint64_t tick = kSince; tick <= kCovers + 30; ++tick) every.push_back(At(tick));
    CHECK_MESSAGE(watch(every) == whole, "[boss-sound-once]");
    // The same step again and again, and steps left out.
    CHECK_MESSAGE(watch({idle, At(kSince), At(kSince), At(kStrike + 3), At(kStrike + 2), At(kStrike + 3), At(kCovers)}) == whole, "[boss-sound-once]");
    CHECK_MESSAGE(watch({idle, At(kStrike - 1)}) == Moments{MonsterMoment::Begins}, "[boss-sound-step]");
    CHECK_MESSAGE(watch({idle, At(kStrike)}) == (Moments{MonsterMoment::Begins, MonsterMoment::Strikes}), "[boss-sound-step]");
    // Known only a while after it began, by when the watch had gone on: told all the same.
    CHECK_MESSAGE(watch({{PW::MonsterAct{}, kSince + 7, kStep, std::nullopt}, At(kSince + 8)}) == Moments{MonsterMoment::Begins}, "[boss-sound-late]");
    CHECK_MESSAGE(watch({At(kSince + 8), At(kSince + 9)}).empty(), "[boss-sound-first] come in the middle: not from before");
    CHECK_MESSAGE(watch({At(kSince + 8), At(kStrike)}) == Moments{MonsterMoment::Strikes}, "[boss-sound-first] what comes after is");
    CHECK_MESSAGE(watch({idle, At(kSince, 1), At(kCovers + 5, 1)}) == (Moments{MonsterMoment::Begins, MonsterMoment::Strikes}), "[boss-sound-arc] it opens nothing");
    // Dead: no strike from that step on, and the fall once; not of one first seen dead.
    CHECK_MESSAGE(watch({idle, At(kSince), At(kStrike + 1, 0, kStrike), At(kStrike + 9, 0, kStrike)}) == (Moments{MonsterMoment::Begins, MonsterMoment::Falls}), "[boss-sound-dead]");
    CHECK_MESSAGE(watch({At(kStrike + 1, 0, kStrike), At(kStrike + 9, 0, kStrike)}).empty(), "[boss-sound-dead] first seen dead");
}

TEST_CASE("client: monster content: sounds of an attack or a mood its character has not, and a bar without a name, are told") {
    C::CharacterTable characters;
    characters.kinds = {C::CharacterDefinition{}, Kind()};
    characters.kinds[0].name = "player";
    PC::PresentationContent presentation;
    CHECK_MESSAGE(PC::MonsterSoundProblems(characters, presentation).empty(), "[boss-sound-names] none read");
    presentation.monsterCues["stone"].attacks["drop"];
    CHECK_MESSAGE(PC::MonsterSoundProblems(characters, presentation).empty(), "[boss-sound-names]");
    presentation.monsterCues["stone"].attacks["dorp"];
    const std::vector<std::string> problems = PC::MonsterSoundProblems(characters, presentation);
    REQUIRE_MESSAGE(problems.size() == 1U, "[boss-sound-names]");
    CHECK_MESSAGE(problems[0].find("characters/stone/character.json has the sounds of the attack dorp") == 0U, "[boss-sound-names] " << problems[0]);
    // And of its moods.
    presentation.monsterCues["stone"].attacks.clear();
    characters.kinds[1].moods = {"calm"};
    presentation.monsterCues["stone"].moods["calm"];
    CHECK_MESSAGE(PC::MonsterSoundProblems(characters, presentation).empty(), "[mv-sound-names]");
    presentation.monsterCues["stone"].moods["clam"];
    const std::vector<std::string> unknown = PC::MonsterSoundProblems(characters, presentation);
    REQUIRE_MESSAGE(unknown.size() == 1U, "[mv-sound-names]");
    CHECK_MESSAGE(unknown[0].find("characters/stone/character.json has the sounds of the mood clam") == 0U, "[mv-sound-names] " << unknown[0]);
    present::UiLines lines;
    CHECK_MESSAGE(PC::LeftOutMonsterLines(characters, lines).empty(), "[boss-bar-name] over its head it has none");
    characters.kinds[1].healthBar = C::HealthBar::Screen;
    const std::vector<std::string> left = PC::LeftOutMonsterLines(characters, lines);
    REQUIRE_MESSAGE(left.size() == 1U, "[boss-bar-name]");
    CHECK_MESSAGE(left[0].find("stone") != std::string::npos, "[boss-bar-name] " << left[0]);
    lines.monsters["stone"] = "Stone";
    CHECK_MESSAGE(PC::LeftOutMonsterLines(characters, lines).empty(), "[boss-bar-name] written");
}
