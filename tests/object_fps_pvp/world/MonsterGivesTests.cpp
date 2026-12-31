// The effects a monster's blow gives (pvp-effects-monster declaration 2, 4, 7: E3 to E6), from outside: who has which from
// which step on, and who has none. The kinds and the effects are the tests' own.
#include <doctest/doctest.h>

#include "MonsterTestSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/ContentRead.hpp"
#include "object_fps_pvp/world/MonsterStrike.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

constexpr double kWindup = 0.5, kLameSeconds = 1.5;
constexpr std::uint32_t kDamage = 10'000;

const std::string kTimes = R"("windup_seconds": 0.5, "recovery_seconds": 0.5, "cooldown_seconds": 30)";
// All round it.
std::string Arc(const std::string& name, const std::string& damage, const std::string& more = "") {
    return R"({"name": ")" + name + R"(", "damage": )" + damage + R"(, "reach_metres": 1, "arc_degrees": 360, )" + kTimes + more + "}";
}
const std::string kBites = R"(, "gives": [{"effect": "bleeding"}, {"effect": "lame", "seconds": 1.5}])";
const std::string kPound = R"({"name": "pound", "damage": 10, "shape": "circle", "radius_metres": 1, "height_metres": 2, "reach_metres": 6, )" + kTimes +
                           R"(, "gives": [{"effect": "lame"}]})";
// more: other members of its file.
std::string KindText(const std::string& attacks, const std::string& more = "") {
    return CharacterHead() + R"("body": {"height": 1.5, "radius": 0.5, "eye_height": 1.1}, "attacks": [)" + attacks +
           R"(], "health": {"maximum_hp": 100, "parts": [{"name": "body", "permille": 1000}]}, "remains_seconds": 0.5, "blocks": {"body": [1, 1, 1]})" + more + "}";
}
const std::string kHits = R"({"version": 2, "shapes": [{"part": "body", "kind": "box", "offset": [0, 0.75, 0], "half": [0.4, 0.75, 0.4]}]})";

// The effects by their place in the list; no attack gives the first.
enum : std::uint16_t { kSwift, kBleeding, kLame };
std::string EffectText(const std::string& id, const std::string& does) {
    return R"({"version": 1, "id": ")" + id + R"(", "name": {"line": "effect.)" + id + R"(.name", "text": ")" + id + R"("}, "good": false, )" + does + "}";
}
void WriteEffects(const ContentFolder& folder) {
    folder.Write("effects/effects.json", R"({"version": 1, "effects": ["swift.json", "bleeding.json", "lame.json"]})");
    folder.Write("effects/swift.json", EffectText("swift", R"("changes": {"movement_speed": 400})"));
    folder.Write("effects/bleeding.json", EffectText("bleeding", R"("every": {"seconds": 2, "hp": -1, "stops_at": 1})"));
    folder.Write("effects/lame.json", EffectText("lame", R"("changes": {"movement_speed": -300})"));
}
// The kinds' files: the biter has two attacks, and the second alone gives anything.
void WriteKinds(const ContentFolder& folder, const std::string& biteGives = kBites) {
    folder.Kind("biter", KindText(Arc("jab", "10") + ", " + Arc("bite", "10", biteGives)), kHits);
    folder.Kind("pounder", KindText(kPound), kHits);
    folder.Kind("statue", KindText(Arc("grip", "10", kBites), R"(, "solid_part": "body")"), kHits);
    folder.Kind("toucher", KindText(Arc("touch", "0", kBites)), kHits);
    folder.Write("characters/characters.json", R"({"version": 1, "player": "player", "characters": ["player", "biter", "pounder", "statue", "toucher"]})");
}

const PW::GameContent& Givers() {
    static const PW::GameContent content = [] {
        const ContentFolder folder;
        WriteEffects(folder);
        WriteKinds(folder);
        std::string brains, spawns;
        // A spawn for each attack: its brain stands, and deals that one when it may.
        for (const auto& [attack, character] :
             std::vector<std::pair<std::string, std::string>>{{"jab", "biter"}, {"bite", "biter"}, {"pound", "pounder"}, {"grip", "statue"}, {"touch", "toucher"}}) {
            folder.Write("brains/" + attack + ".json", R"({"version": 4, "id": ")" + attack + R"(", "think_seconds": 0.1, "sight": {"zones": [{"degrees": 360, "from_metres": 0, "to_metres": 8}]},
                "hearing": 0, "states": [{"name": "guard", "choices": [{"name": "deal", "score": 1, "when": [{"is": "attack_ready", "attack": ")" + attack +
                R"("}], "do": {"action": "attack", "attack": ")" + attack + R"("}}, {"name": "wait", "score": 0, "do": {"action": "stand"}}]}]})");
            folder.Write("spawns/" + attack + ".json",
                         R"({"version": 3, "id": ")" + attack + R"(", "character": ")" + character + R"(", "brain": ")" + attack + "\"}");
            brains += (brains.empty() ? "\"" : ", \"") + attack + ".json\"";
        }
        folder.Write("brains/brains.json", R"({"version": 1, "brains": [)" + brains + "]}");
        folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": [)" + brains + "]}");
        folder.BareArena();
        std::string error;
        auto loaded = PW::LoadGameContent(folder.root.string(), error);
        REQUIRE_MESSAGE(loaded.has_value(), error);
        PW::GameContent copy = WithoutSurfaces(*ShippedContent());
        copy.characters = std::move(loaded->characters);
        copy.characterDigest = loaded->characterDigest;
        copy.effects = std::move(loaded->effects);
        copy.brains = std::move(loaded->brains);
        copy.monsterSpawns = std::move(loaded->monsterSpawns);
        return copy;
    }();
    return content;
}
std::shared_ptr<PW::GameContent> With(const std::string& attack) { return Furnished(Givers(), Point(701, attack, kHome, 0.0F)); }
// So far from its surface to a player's.
Math::Vec3 Off(const float gap, const float degrees = 0.0F) { return Around(gap + 0.75F, degrees); }

struct GivesMatch : MindMatch {
    K::EntityId monster = 0;
    explicit GivesMatch(std::shared_ptr<const PW::GameContent> content, std::vector<Math::Aabb> boxes = {}) : MindMatch(std::move(content), std::move(boxes)) {
        monster = Out();
    }
    explicit GivesMatch(const std::string& attack) : GivesMatch(With(attack)) {}
    // The step the attack it begins now strikes in.
    std::uint64_t Strikes() {
        const auto since = [&] { return World().Get<PW::MonsterAct>(monster)->since; };
        const std::uint64_t before = since();
        for (std::uint64_t step = 0; step < Ticks(2.0) && since() == before; ++step) Run(1);
        REQUIRE(since() != before);
        return since() + Ticks(kWindup);
    }
    const std::vector<PW::BodyEffect>& On(const K::EntityId player) { return World().Get<PW::BodyEffects>(player)->list; }
    std::uint32_t Lost(const K::EntityId player) { return World().Resource<PW::GameRules>()->characters.Player().stats.maximumHp - Combat(player).hp; }
};
using Effects = std::vector<PW::BodyEffect>;
} // namespace

TEST_CASE("world: gives: everybody a blow strikes gets each of its effects from that step on, for as long as it says; nobody else any") {
    GivesMatch match("bite");
    const K::EntityId front = match.AddPlayer(Off(0.4F)), behind = match.AddPlayer(Off(0.4F, 180.0F)), beyond = match.AddPlayer(Off(1.5F, 90.0F));
    const std::uint64_t strike = match.Strikes();
    match.RunTo(strike - 1);
    CHECK_MESSAGE(match.On(front).empty(), "[mg-gives] told, not dealt");
    match.RunTo(strike);
    const Effects given{{kBleeding, strike, 0}, {kLame, strike, strike + Ticks(kLameSeconds)}};
    CHECK_MESSAGE(match.On(front) == given, "[mg-gives]");
    CHECK_MESSAGE(match.On(behind) == given, "[mg-gives] each it strikes");
    REQUIRE(match.Lost(beyond) == 0U);
    CHECK_MESSAGE(match.On(beyond).empty(), "[mg-missed] out of its reach");
    CHECK_MESSAGE(match.Lost(front) == kDamage, "[mg-gives] the blow itself");
    match.RunTo(strike + Ticks(2.0));
    CHECK_MESSAGE(match.Lost(front) == kDamage + 1'000U, "[mg-gives] it bleeds a full interval later");
    CHECK_MESSAGE(match.On(front) == (Effects{{kBleeding, strike, 0}}), "[mg-gives] the other is over");
}

TEST_CASE("world: gives: one struck keeps the effects it has: what it bleeds of already goes on with its own beats, to the later end") {
    GivesMatch match("bite");
    const K::EntityId prey = match.AddPlayer(Off(0.4F));
    const std::uint64_t strike = match.Strikes(), before = strike - 10;
    const PW::BodyEffect swift{kSwift, before, 0}, bleeding{kBleeding, before, strike + 1};
    match.World().GetMut<PW::BodyEffects>(prey)->list = {swift, bleeding};
    match.RunTo(strike);
    CHECK_MESSAGE(match.On(prey) == (Effects{swift, {kBleeding, before, 0}, {kLame, strike, strike + Ticks(kLameSeconds)}}), "[mg-again]");
}

TEST_CASE("world: gives: an attack gives its own effects, not those of another of the same monster") {
    GivesMatch match("jab");
    const K::EntityId prey = match.AddPlayer(Off(0.4F));
    match.RunTo(match.Strikes());
    REQUIRE(match.Lost(prey) == kDamage);
    CHECK_MESSAGE(match.On(prey).empty(), "[mg-own]");
}

TEST_CASE("world: gives: an attack that goes to a landing gives as one round the monster does") {
    GivesMatch match("pound");
    const K::EntityId prey = match.AddPlayer(Off(3.0F));
    const std::uint64_t strike = match.Strikes();
    match.RunTo(strike);
    CHECK_MESSAGE(match.On(prey) == (Effects{{kLame, strike, 0}}), "[mg-landing]");
}

TEST_CASE("world: gives: one that stands in the way strikes out of its own solid, and gives as any other") {
    GivesMatch match("grip");
    const K::EntityId prey = match.AddPlayer(Off(0.4F));
    const std::uint64_t strike = match.Strikes();
    match.RunTo(strike);
    CHECK_MESSAGE(match.Lost(prey) == kDamage, "[boss-solid-gives]");
    CHECK_MESSAGE(match.On(prey) == (Effects{{kBleeding, strike, 0}, {kLame, strike, strike + Ticks(kLameSeconds)}}), "[boss-solid-gives]");
}

TEST_CASE("world: gives: nothing behind a wall, nor where the stage hurts no player, nor from a monster shot dead") {
    const auto given = [](GivesMatch& match) {
        const K::EntityId prey = match.AddPlayer(Off(0.6F));
        const std::uint64_t strike = match.Strikes();
        match.RunTo(strike);
        return !match.On(prey).empty();
    };
    GivesMatch open("bite");
    REQUIRE(given(open));
    {
        // The wall comes up in the windup: before a wall the attack does not begin.
        GivesMatch match("bite");
        const K::EntityId prey = match.AddPlayer(Off(0.6F));
        const std::uint64_t strike = match.Strikes();
        const Math::Vec3 middle = Around(0.8F, 0.0F);
        auto wall = GYO::Engine::Physics3d::BoxSet::Build(std::vector<Math::Aabb>{{{middle.x - 2.0F, 0.0F, middle.z - 0.05F}, {middle.x + 2.0F, 3.0F, middle.z + 0.05F}}});
        REQUIRE(static_cast<bool>(wall));
        match.World().Insert(PW::kArenaEntity, GYO::Engine::Physics3d::Collider{GYO::Engine::Physics3d::Shape{std::move(*wall)}});
        match.RunTo(strike);
        REQUIRE(match.Lost(prey) == 0U);
        CHECK_MESSAGE(match.On(prey).empty(), "[mg-missed] behind a wall");
    }
    auto content = With("bite");
    for (auto& stage : content->rules.stages) stage.layer.tables.harm.playersTakeDamage = false;
    GivesMatch harmless(content);
    CHECK_MESSAGE(!given(harmless), "[mg-harm]");
    {
        GivesMatch match("bite");
        const K::EntityId prey = match.AddPlayer(Off(0.4F));
        const std::uint64_t strike = match.Strikes();
        match.RunTo(strike - 1);
        *match.World().GetMut<PW::MonsterHealth>(match.monster) = {.hp = 0, .deathTick = strike - 1, .killer = 0};
        match.RunTo(strike);
        CHECK_MESSAGE(match.On(prey).empty(), "[mg-dead-striker]");
    }
}

TEST_CASE("world: gives: one the blow kills gets nothing, nor one shot dead in that very step") {
    {
        GivesMatch match("bite");
        const K::EntityId prey = match.AddPlayer(Off(0.4F));
        const std::uint64_t strike = match.Strikes();
        match.World().GetMut<PW::PlayerCombat>(prey)->hp = kDamage;
        match.RunTo(strike);
        REQUIRE(match.Combat(prey).life == sim::LifeState::Dead);
        CHECK_MESSAGE(match.On(prey).empty(), "[mg-killed]");
    }
    auto content = With("bite");
    content->rules.teamRules[Survival()].layer.tables.teammates.friendlyFire = true;
    GivesMatch match(content);
    const K::EntityId prey = match.AddPlayer(Off(0.4F)), other = match.AddPlayer(kHome + Math::Vec3{4.0F, 0.0F, 1.15F});
    const std::uint64_t strike = match.Strikes();
    match.World().GetMut<PW::PlayerCombat>(prey)->hp = 1;
    PW::PlayerInput look = LookFrom(match.Body(other).feet + Math::Vec3{0.0F, 1.6F, 0.0F}, match.Body(prey).feet + Math::Vec3{0.0F, 1.2F, 0.0F});
    match.Steer(other, look);
    match.RunTo(strike - 1);
    REQUIRE(match.Combat(prey).life == sim::LifeState::Alive);
    look.Press(PW::kPressFire, true);
    match.Steer(other, look);
    match.Run(1);
    REQUIRE(match.Combat(prey).life == sim::LifeState::Dead);
    REQUIRE(match.Combat(prey).lifeTick == strike);
    REQUIRE_MESSAGE(match.World().Get<PW::HitLog>(prey)->Last()->attacker == other, "shot, not struck");
    CHECK_MESSAGE(match.On(prey).empty(), "[mg-shot-first]");
}

TEST_CASE("world: gives: a blow of no damage gives its effects, and hurts nobody") {
    GivesMatch match("touch");
    const K::EntityId prey = match.AddPlayer(Off(0.4F));
    const std::uint64_t strike = match.Strikes(), before = match.Combat(prey).hurtTick;
    match.RunTo(strike);
    CHECK_MESSAGE(match.On(prey).size() == 2U, "[mg-no-damage]");
    CHECK_MESSAGE(match.Lost(prey) == 0U, "[mg-no-damage]");
    CHECK_MESSAGE(match.Combat(prey).hurtTick == before, "[mg-no-damage] what closes the pack is a hurt");
}

TEST_CASE("world: gives: an effect that is not in the list is refused with the character's file, the attack and the effect") {
    const ContentFolder folder;
    WriteEffects(folder);
    WriteKinds(folder, R"(, "gives": [{"effect": "bleeding"}, {"effect": "poison"}])");
    const PW::ContentRead read = PW::CheckGameContent(folder.root.string(), PW::SceneKinds(), {{.path = "items/later.json", .text = "{}"}});
    REQUIRE_FALSE(read.problems.empty());
    CHECK_MESSAGE(read.problems.front().path == "characters/biter/character.json", "[mg-unknown] " << read.problems.front().path);
    CHECK_MESSAGE(read.problems.front().what.member == "attacks[1].gives[1].effect", "[mg-unknown] " << read.problems.front().what.member);
    // The items are read after the characters' effects are found: one in the author's hands was not, because of that file.
    REQUIRE_MESSAGE(read.unread.size() == 1U, "[mg-unknown] " << read.unread.size());
    CHECK_MESSAGE(read.unread.front().path == "items/later.json", "[mg-unknown] " << read.unread.front().path);
    CHECK_MESSAGE(read.unread.front().because == "characters/biter/character.json", "[mg-unknown] " << read.unread.front().because);
    std::string error;
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[mg-unknown] played all the same");
    CHECK_MESSAGE(error.find("characters/biter/character.json: its effect 'poison' is not in effects/effects.json") != std::string::npos, "[mg-unknown] " << error);
}
