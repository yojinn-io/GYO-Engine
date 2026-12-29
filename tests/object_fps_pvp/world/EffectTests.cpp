// The effects on a body (pvp-effects-round1 declaration 4.4, 8.1 J1 to J4 and J6): their files, how a body gets one, what
// they do to its HP and its walk, when they go, and that a Client's own are the Match's.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Effects.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/Rules.hpp"

#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

constexpr auto kStepNanos = static_cast<std::uint64_t>(kStep);

sim::EffectDefinition Beating(const std::string& id, const double seconds, const std::int64_t hp, const std::optional<std::uint32_t> stopsAt = std::nullopt) {
    return {.id = id, .name = {"effect." + id + ".name", id}, .every = sim::EffectBeat{seconds, hp, stopsAt}, .changes = {}};
}
sim::EffectDefinition Walking(const std::string& id, const std::int64_t speed) {
    return {.id = id, .name = {"effect." + id + ".name", id}, .every = {}, .changes = sim::EffectChanges{speed}};
}

// The effects of these tests, by their place in the list.
enum : std::uint16_t { kBleeding, kPoison, kHealing, kSwift, kSlow, kLame };
std::vector<sim::EffectDefinition> Effects() {
    return {Beating("bleeding", 2.0, -1, 1), Beating("poison", 2.0, -30), Beating("healing", 1.0, 2), Walking("swift", 400), Walking("slow", -200), Walking("lame", -1500)};
}
std::shared_ptr<PW::GameContent> Content(std::vector<sim::EffectDefinition> effects = Effects()) {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    content->effects = std::move(effects);
    return content;
}

struct EffectMatch : PlayedMatch {
    explicit EffectMatch(std::shared_ptr<const PW::GameContent> content = Content()) : PlayedMatch(std::move(content), Survival()) {
        player = AddPlayer({5, 0, 3});
        Run(2);
    }
    std::uint64_t Now() { return TickOf(World()); }
    // From now on for so many seconds (0: until it is cured).
    void Give(const std::uint16_t effect, const double seconds = 0.0) {
        PW::GiveEffect(*World().GetMut<PW::BodyEffects>(player), Combat(player), effect, Now(), seconds == 0.0 ? 0 : Now() + sim::TicksFor(seconds, kStepNanos));
    }
    void SetHp(const std::uint32_t hp) { World().GetMut<PW::PlayerCombat>(player)->hp = hp; }
    std::uint32_t Hp() { return Combat(player).hp; }
    const std::vector<PW::BodyEffect>& On() { return World().Get<PW::BodyEffects>(player)->list; }
    K::EntityId player = 0;
};

std::string EffectText(const std::string& members) { return R"({"version": 1, "id": "a", "name": {"line": "effect.a.name", "text": "A"}, "good": false)" + members + "}"; }

// The HP a step's beats leave of hp, of a character of 100 points.
std::uint32_t After(const std::uint32_t hp, const std::vector<PW::BodyEffect>& on, const std::uint64_t now, const bool harms = true,
                    const std::vector<sim::EffectDefinition>& effects = Effects()) {
    return PW::HpAfterBeats(effects, {on}, {.hp = hp, .maximumHp = 100'000, .harms = harms}, now, kStepNanos);
}

} // namespace

TEST_CASE("world: effects: a file that says something wrong is refused, naming it") {
    std::string error;
    const auto read = sim::ParseEffect(EffectText(R"(, "every": {"seconds": 2.0, "hp": -1, "stops_at": 1}, "changes": {"movement_speed": -200})"), error);
    REQUIRE_MESSAGE(read.has_value(), error);
    CHECK((read->id == "a" && read->name == sim::ItemLine{"effect.a.name", "A"} && !read->good));
    CHECK((read->every == sim::EffectBeat{2.0, -1, 1U} && read->changes == sim::EffectChanges{-200}));
    const std::vector<std::pair<std::string, std::string>> refused{
        {EffectText(""), "neither every nor changes"},
        {EffectText(R"(, "every": {"seconds": 0.0, "hp": 1})"), "every.seconds"},
        {EffectText(R"(, "every": {"seconds": -1.0, "hp": 1})"), "every.seconds"},
        {EffectText(R"(, "every": {"seconds": 86401.0, "hp": 1})"), "every.seconds"},
        {EffectText(R"(, "every": {"hp": 1})"), "seconds"},
        {EffectText(R"(, "every": {"seconds": 1.0, "hp": 0})"), "every.hp"},
        {EffectText(R"(, "every": {"seconds": 1.0, "hp": 1.5})"), "every.hp"},
        {EffectText(R"(, "every": {"seconds": 1.0, "hp": -1, "stops_at": -1})"), "every.stops_at"},
        {EffectText(R"(, "every": {"seconds": 1.0, "hp": 1, "stops_at": 1})"), "stops_at with hp above 0"},
        {EffectText(R"(, "every": {"seconds": 1.0, "hp": 1, "at_most": 1})"), "at_most"},
        {EffectText(R"(, "changes": {})"), "movement_speed"},
        {EffectText(R"(, "changes": {"movement_speed": 10001})"), "changes.movement_speed"},
        {EffectText(R"(, "changes": {"jump": 1, "movement_speed": 1})"), "jump"},
        {EffectText(R"(, "changes": {"movement_speed": 1}, "color": 1)"), "color"},
        {R"({"version": 2, "id": "a", "name": {"line": "l", "text": "A"}, "good": true, "changes": {"movement_speed": 1}})", "version"},
        {R"({"version": 1, "id": "A b", "name": {"line": "l", "text": "A"}, "good": true, "changes": {"movement_speed": 1}})", "id"},
        {R"({"version": 1, "id": "a", "name": {"line": "l", "text": ""}, "good": true, "changes": {"movement_speed": 1}})", "name"},
        {R"({"version": 1, "id": "a", "name": {"line": "l", "text": "A"}, "changes": {"movement_speed": 1}})", "good"}};
    for (const auto& [text, what] : refused) {
        CHECK_MESSAGE(!sim::ParseEffect(text, error).has_value(), "[pvp-effect-refused] " << text);
        CHECK_MESSAGE(error.find(what) != std::string::npos, "[pvp-effect-refused] " << text << ": " << error);
    }
}

TEST_CASE("world: effects: the content's list may be empty; two of one id, or one line id of two texts, stop the load") {
    ContentFolder folder;
    const auto write = [&](const std::string& file, const std::string& id, const std::string& line, const std::string& text) {
        folder.Write("effects/" + file, R"({"version": 1, "id": ")" + id + R"(", "name": {"line": ")" + line + R"(", "text": ")" + text +
                                            R"("}, "good": true, "changes": {"movement_speed": 1}})");
    };
    const auto load = [&](std::string& error) -> std::optional<std::vector<sim::EffectDefinition>> {
        auto content = PW::LoadGameContent(folder.root.string(), error);
        if (!content) return std::nullopt;
        return std::move(content->effects);
    };
    std::string error;
    folder.Write("effects/effects.json", R"({"version": 1, "effects": []})");
    const auto none = load(error);
    CHECK_MESSAGE((none && none->empty()), "[pvp-effect-list] " << error);
    folder.Write("effects/effects.json", R"({"version": 1, "effects": ["b.json", "a.json"]})");
    CHECK_FALSE_MESSAGE(load(error).has_value(), "[pvp-effect-list] a file not there");
    CHECK(error.find("b.json") != std::string::npos);
    write("a.json", "a", "one", "One");
    write("b.json", "b", "one", "One");
    const auto two = load(error);
    REQUIRE_MESSAGE(two.has_value(), error);
    CHECK_MESSAGE((two->size() == 2U && two->front().id == "b"), "[pvp-effect-list] in the list's order");
    write("a.json", "b", "two", "Two");
    CHECK_FALSE_MESSAGE(load(error).has_value(), "[pvp-effect-list] one id twice");
    CHECK(error.find("another effect has the id 'b'") != std::string::npos);
    write("a.json", "a", "one", "Two");
    CHECK_FALSE_MESSAGE(load(error).has_value(), "[pvp-effect-list] one line id, two texts");
    CHECK(error.find("the line 'one'") != std::string::npos);
    std::string many;
    for (int i = 0; i <= 65'535; ++i) many += (i == 0 ? "\"e" : ", \"e") + std::to_string(i) + ".json\"";
    folder.Write("effects/effects.json", R"({"version": 1, "effects": [)" + many + "]}");
    CHECK_FALSE_MESSAGE(load(error).has_value(), "[pvp-effect-list] more than are numbered");
    CHECK(error.find("too many effects") != std::string::npos);
}

TEST_CASE("world: effects: the rules digest follows every value of an effect") {
    const PW::GameContent& content = *ShippedContent();
    const auto digest = [&](const std::vector<sim::EffectDefinition>& effects) {
        return PW::RulesDigest(MatchTables(content), content.weapons, content.items, content.loot, effects);
    };
    CHECK_MESSAGE(digest(Effects()) == Content()->RulesOf(PW::WorldEnd::Match, 0, 0).digest, "[pvp-effect-digest] the World's rules have the content's");
    const auto changed = [&](const std::string& what, const auto& change) {
        std::vector<sim::EffectDefinition> effects = Effects();
        change(effects);
        CHECK_MESSAGE(digest(effects) != digest(Effects()), "[pvp-effect-digest] " << what);
    };
    changed("an id", [](auto& effects) { effects[0].id = "b"; });
    changed("a line", [](auto& effects) { effects[0].name.line = "b"; });
    changed("a text", [](auto& effects) { effects[0].name.text = "b"; });
    changed("good", [](auto& effects) { effects[0].good = true; });
    changed("the seconds", [](auto& effects) { effects[0].every->seconds = 3.0; });
    changed("the hp", [](auto& effects) { effects[0].every->hp = -2; });
    changed("where it stops", [](auto& effects) { effects[0].every->stopsAt = 2; });
    changed("that it stops", [](auto& effects) { effects[1].every->stopsAt = 0; });
    changed("no beat", [](auto& effects) { effects[0].every.reset(); });
    changed("a change", [](auto& effects) { effects[3].changes->movementSpeed = 1; });
    changed("no change", [](auto& effects) { effects[3].changes.reset(); });
    changed("one fewer", [](auto& effects) { effects.pop_back(); });
    changed("their order", [](auto& effects) { std::swap(effects[0], effects[1]); });
}

TEST_CASE("world: effects: a body's changes to its walk add up, never below standing still") {
    EffectMatch match;
    const PW::GameRules& rules = *match.World().Resource<PW::GameRules>();
    const PW::CharacterKindId kind = *match.World().Get<PW::CharacterKindId>(match.player);
    const auto movement = [&](const std::optional<PW::BodyEffects>& on) {
        const PW::StatView view{.rules = rules, .item = [](K::EntityId) -> const PW::Item* { return nullptr; }};
        return PW::FinalMovement(view, match.player, kind, on ? &*on : nullptr, nullptr);
    };
    const sim::Movement base = movement(std::nullopt);
    const auto speed = [&](const std::vector<std::uint16_t>& which) {
        PW::BodyEffects on;
        for (const std::uint16_t effect : which) on.list.push_back({effect, 1, 0});
        const sim::Movement changed = movement(on);
        CHECK_MESSAGE((changed.jumpSpeed == base.jumpSpeed && changed.gravity == base.gravity && changed.crouchSpeedScale == base.crouchSpeedScale),
                      "[pvp-effect-speed] the walk alone");
        return changed.movementSpeed / base.movementSpeed;
    };
    CHECK_MESSAGE(speed({}) == 1.0F, "[pvp-effect-speed] none");
    CHECK_MESSAGE(speed({kBleeding}) == 1.0F, "[pvp-effect-speed] one that changes nothing");
    CHECK_MESSAGE(speed({9}) == 1.0F, "[pvp-effect-unknown]");
    CHECK_MESSAGE(speed({kSwift, kSlow}) == doctest::Approx(1.2), "[pvp-effect-speed] +400 and -200");
    CHECK_MESSAGE(speed({kSlow, kSwift}) == speed({kSwift, kSlow}), "[pvp-effect-speed] in any order");
    CHECK_MESSAGE(speed({kLame}) == 0.0F, "[pvp-effect-speed] -1500 stands still");
    CHECK_MESSAGE(speed({kLame, kSwift}) == 0.0F, "[pvp-effect-speed] the sum is held, not each");

    // As it walks in the match, a second each.
    const auto walked = [](const std::optional<std::uint16_t> effect) {
        EffectMatch walk;
        if (effect) walk.Give(*effect);
        const float from = walk.Body(walk.player).feet.z;
        PW::PlayerInput input;
        input.present = 1;
        input.forward = 1.0F;
        walk.Steer(walk.player, input);
        walk.Run(32);
        return walk.Body(walk.player).feet.z - from;
    };
    const float plain = walked(std::nullopt);
    REQUIRE(plain != 0.0F);
    CHECK_MESSAGE(walked(kSlow) / plain == doctest::Approx(0.8).epsilon(0.01), "[pvp-effect-speed] in the match");
    CHECK_MESSAGE(walked(kLame) == 0.0F, "[pvp-effect-speed] in the match");
}

TEST_CASE("world: effects: beats fall on the full intervals from the start, the end's step too") {
    const std::uint64_t second = sim::TicksFor(1.0, kStepNanos);
    const auto count = [&](const PW::BodyEffect& on) {
        std::vector<std::uint64_t> at;
        for (std::uint64_t now = 0; now <= 1'000 + 12 * second; ++now) {
            if (After(50'000, {on}, now) != 50'000U) at.push_back(now);
        }
        return at;
    };
    CHECK_MESSAGE((count({kBleeding, 1'000, 1'000 + 6 * second}) == std::vector<std::uint64_t>{1'000 + 2 * second, 1'000 + 4 * second, 1'000 + 6 * second}),
                  "[pvp-effect-beat]");
    CHECK_MESSAGE(count({kBleeding, 1'000, 0}).size() == 6U, "[pvp-effect-beat] until it is cured");
    // Each gives or takes its own; all that give before any that takes, whatever the body got first.
    CHECK_MESSAGE(After(50'000, {{kHealing, 0, 0}}, second) == 52'000U, "[pvp-effect-hp]");
    CHECK_MESSAGE(After(50'000, {{kBleeding, 0, 0}, {kHealing, 0, 0}, {kPoison, 0, 0}}, 2 * second) == 21'000U, "[pvp-effect-hp] all three");
    CHECK_MESSAGE(After(29'000, {{kPoison, 0, 0}, {kHealing, 0, 0}}, 2 * second) == 1'000U, "[pvp-effect-hp] what gives goes first");
    CHECK_MESSAGE(After(31'500, {{kPoison, 0, 0}, {kBleeding, 0, 0}}, 2 * second) == 500U, "[pvp-effect-hp] of those that take, the content's first");
    CHECK_MESSAGE(After(50'000, {{9, 0, 0}, {kHealing, 0, 0}}, second) == 52'000U, "[pvp-effect-unknown] one this end does not know does nothing");
    CHECK_MESSAGE(After(99'000, {{kHealing, 0, 0}}, second) == 100'000U, "[pvp-effect-hp] no more than its most");
    CHECK_MESSAGE(After(2'000, {{kBleeding, 0, 0}}, 2 * second) == 1'000U, "[pvp-effect-stops]");
    CHECK_MESSAGE(After(1'500, {{kBleeding, 0, 0}}, 2 * second) == 1'000U, "[pvp-effect-stops] no further");
    CHECK_MESSAGE(After(1'000, {{kBleeding, 0, 0}}, 2 * second) == 1'000U, "[pvp-effect-stops] at it");
    CHECK_MESSAGE(After(500, {{kBleeding, 0, 0}}, 2 * second) == 500U, "[pvp-effect-stops] below it: nothing");
    CHECK_MESSAGE(After(20'000, {{kPoison, 0, 0}}, 2 * second) == 0U, "[pvp-effect-hp] nowhere to stop: all");
    CHECK_MESSAGE(After(20'000, {{kPoison, 0, 0}, {kHealing, 0, 0}}, 2 * second, false) == 22'000U, "[pvp-effect-harm] where the players are not hurt none takes");
}

// What lies past the span does the most there is, so that reading it would be seen.
TEST_CASE("world: effects: the first number past the content's list is one this end does not know") {
    const std::vector<sim::EffectDefinition> more{Beating("bleeding", 1.0, -1), Beating("past", 1.0, -30)};
    const std::span<const sim::EffectDefinition> known = std::span(more).first(1);
    const PW::BodyEffects past{{{1, 0, 0}}};
    CHECK_MESSAGE(PW::HpAfterBeats(known, past, {.hp = 50'000, .maximumHp = 100'000, .harms = true}, sim::TicksFor(1.0, kStepNanos), kStepNanos) == 50'000U,
                  "[pvp-effect-unknown]");
}

TEST_CASE("world: effects: one got again lasts to the later end and keeps its beats; of more than there may be the first to end goes") {
    PW::PlayerCombat living;
    living.hp = 1;
    PW::BodyEffects body;
    const auto give = [&](const std::uint16_t effect, const std::uint64_t now, const std::uint64_t end) { PW::GiveEffect(body, living, effect, now, end); };
    give(3, 100, 500);
    give(1, 110, 300);
    give(3, 200, 400);
    CHECK_MESSAGE((body.list == std::vector<PW::BodyEffect>{{3, 100, 500}, {1, 110, 300}}), "[pvp-effect-again] an earlier end changes nothing");
    give(3, 200, 600);
    CHECK_MESSAGE((body.list.front() == PW::BodyEffect{3, 100, 600}), "[pvp-effect-again] the later end, the same start");
    give(3, 210, 0);
    CHECK_MESSAGE((body.list.front() == PW::BodyEffect{3, 100, 0}), "[pvp-effect-again] to be cured is the latest");
    give(3, 220, 900);
    CHECK_MESSAGE((body.list.front() == PW::BodyEffect{3, 100, 0}), "[pvp-effect-again] and stays it");

    const auto ends = [&](const std::vector<std::uint64_t>& each) {
        body.list.clear();
        for (std::uint16_t i = 0; i < each.size(); ++i) give(i, 10, each[i]);
        std::vector<std::uint16_t> left;
        for (const PW::BodyEffect& on : body.list) left.push_back(on.effect);
        return left;
    };
    using Left = std::vector<std::uint16_t>;
    CHECK_MESSAGE((ends({0, 90, 80, 70, 60, 50, 40, 30, 95}) == Left{0, 1, 2, 3, 4, 5, 6, 8}), "[pvp-effect-full] the first to end");
    CHECK_MESSAGE((ends({0, 90, 80, 70, 60, 50, 40, 30, 20}) == Left{0, 1, 2, 3, 4, 5, 6, 7}), "[pvp-effect-full] the new one, when it is");
    CHECK_MESSAGE((ends({90, 30, 80, 30, 60, 50, 40, 70, 30}) == Left{0, 2, 3, 4, 5, 6, 7, 8}), "[pvp-effect-full] of those that end together the one got first");
    CHECK_MESSAGE((ends({0, 0, 0, 0, 0, 0, 0, 0, 0}) == Left{1, 2, 3, 4, 5, 6, 7, 8}), "[pvp-effect-full] all to be cured");

    {
        PW::PlayerCombat gone;
        gone.life = sim::LifeState::Dead;
        PW::BodyEffects none;
        PW::GiveEffect(none, gone, 0, 10, 0);
        CHECK_MESSAGE(none.list.empty(), "[pvp-effect-dead] only the living get one");
    }
}

TEST_CASE("world: effects: in a match one beats, ends, and hurts nobody as a blow does") {
    EffectMatch match;
    match.SetHp(50'000);
    match.Give(kBleeding, 6.0);
    const auto second = static_cast<int>(sim::TicksFor(1.0, kStepNanos));
    match.Run(2 * second - 1);
    CHECK_MESSAGE(match.Hp() == 50'000U, "[pvp-effect-match] not yet");
    match.Run(1);
    CHECK_MESSAGE(match.Hp() == 49'000U, "[pvp-effect-match]");
    // Again in between: the beats stay where they were.
    match.Run(second);
    match.Give(kBleeding, 1.0);
    match.Run(second);
    CHECK_MESSAGE(match.Hp() == 48'000U, "[pvp-effect-match] got again");
    match.Run(2 * second - 1);
    CHECK((match.Hp() == 48'000U && match.On().size() == 1U));
    match.Run(1);
    CHECK_MESSAGE(match.Hp() == 47'000U, "[pvp-effect-match] the end's step too");
    CHECK_MESSAGE(match.On().empty(), "[pvp-effect-match] over");
    match.Give(kHealing, 10.0);
    match.Run(12 * second);
    CHECK_MESSAGE(match.Hp() == 67'000U, "[pvp-effect-match] 2 a second for 10 seconds");
    CHECK_MESSAGE(match.Combat(match.player).hurtTick == 0U, "[pvp-effect-no-blow] never struck");
    CHECK_MESSAGE(match.World().Get<PW::HitLog>(match.player)->Count() == 0U, "[pvp-effect-no-blow]");
}

TEST_CASE("world: effects: one that takes the last HP kills; the dead have none, nor have those that respawn") {
    const auto second = static_cast<int>(sim::TicksFor(1.0, kStepNanos));
    {
        EffectMatch match;
        match.SetHp(30'000);
        match.Give(kPoison);
        match.Give(kSwift);
        match.Run(2 * second);
        CHECK_MESSAGE((match.Hp() == 0U && match.Combat(match.player).life == sim::LifeState::Dead), "[pvp-effect-kills]");
        CHECK_MESSAGE(match.Combat(match.player).lifeTick == match.Now(), "[pvp-effect-kills] in that step");
        CHECK_MESSAGE(match.On().empty(), "[pvp-effect-cleared] dead of one");
        match.World().GetMut<PW::PlayerCombat>(match.player)->respawnTick = match.Now() + 6;
        match.Run(10);
        REQUIRE(match.Combat(match.player).life == sim::LifeState::Alive);
        CHECK_MESSAGE(match.On().empty(), "[pvp-effect-cleared] respawned");
    }
    {
        // Dead of something else, and hurt before: the respawn keeps when.
        EffectMatch match;
        match.Give(kSwift);
        auto combat = match.World().GetMut<PW::PlayerCombat>(match.player);
        PW::StruckTo(*combat, 0, match.Now());
        const std::uint64_t struck = combat->hurtTick;
        REQUIRE(struck != 0U);
        combat->life = sim::LifeState::Dead;
        combat->respawnTick = match.Now() + 6;
        match.Run(1);
        CHECK_MESSAGE(match.On().empty(), "[pvp-effect-cleared] dead of a blow");
        match.Run(10);
        REQUIRE(match.Combat(match.player).life == sim::LifeState::Alive);
        CHECK_MESSAGE(match.On().empty(), "[pvp-effect-cleared] respawned");
        CHECK_MESSAGE(match.Combat(match.player).hurtTick == struck, "[pvp-hurt-tick] kept over a respawn");
    }
}

TEST_CASE("world: effects: where the stage does not hurt the players one takes nothing, and the rest goes on") {
    const auto second = static_cast<int>(sim::TicksFor(1.0, kStepNanos));
    auto content = Content();
    for (auto& stage : content->rules.stages) stage.layer.tables.harm.playersTakeDamage = false;
    EffectMatch match(content);
    match.SetHp(50'000);
    match.Give(kPoison, 4.0);
    match.Run(3 * second);
    CHECK_MESSAGE(match.Hp() == 50'000U, "[pvp-effect-harm]");
    match.Give(kHealing);
    match.Run(second);
    CHECK_MESSAGE(match.Hp() == 52'000U, "[pvp-effect-harm]");
    CHECK_MESSAGE(match.On().size() == 1U, "[pvp-effect-harm] it ends as anywhere");
}

TEST_CASE("world: effects: a blow that takes HP is told by its tick, and one that takes none is not") {
    PW::PlayerCombat combat;
    combat.hp = 10;
    PW::StruckTo(combat, 10, 5);
    CHECK_MESSAGE(combat.hurtTick == 0U, "[pvp-hurt-tick] nothing taken");
    PW::StruckTo(combat, 4, 6);
    CHECK_MESSAGE((combat.hp == 4U && combat.hurtTick == 6U), "[pvp-hurt-tick]");

    // A shot, and what gives more HP in that very step.
    EffectMatch match(Content({Beating("healing", 1.0, 90)}));
    const K::EntityId shooter = match.AddPlayer({5, 0, 7}, std::numbers::pi_v<float>);
    match.Run(2);
    match.SetHp(40'000);
    match.Give(0);
    match.Run(static_cast<int>(sim::TicksFor(1.0, kStepNanos)) - 1);
    match.Press(shooter, PW::kPressFire, std::numbers::pi_v<float>);
    match.Run(1);
    REQUIRE_MESSAGE(match.World().Get<PW::ShotRecord>(shooter)->target == match.player, "the premise: the shot met the player");
    CHECK_MESSAGE(match.Hp() > 40'000U, "the premise: more HP than before");
    CHECK_MESSAGE(match.Combat(match.player).hurtTick == match.Now(), "[pvp-hurt-tick] struck all the same");
}

// J6: a round trip of about 100 ms, one datagram in 20 lost.
TEST_CASE("world: effects: a Client's own HP and effects are the Match's in the end; no other Client is told of the effects") {
    Session session(2, 4, 0, Content(), {}, 60, std::nullopt, Content(), Survival(), {}, LoadoutForUsers(), {}, {},
                    {.lossPer10000 = 500, .fixedDelaySteps = 3});
    session.Frames(150);
    K::World& match = session.Match();
    const K::EntityId one = PlayerOf(match, 1);
    REQUIRE(one != 0);
    const auto second = sim::TicksFor(1.0, kStepNanos);
    match.GetMut<PW::PlayerCombat>(one)->hp = 50'000;
    const std::uint64_t now = TickOf(match);
    auto body = match.GetMut<PW::BodyEffects>(one);
    PW::GiveEffect(*body, *match.Get<PW::PlayerCombat>(one), kBleeding, now, 0);
    PW::GiveEffect(*body, *match.Get<PW::PlayerCombat>(one), kHealing, now, now + 5 * second);
    PW::GiveEffect(*body, *match.Get<PW::PlayerCombat>(one), kSlow, now, now + 8 * second);
    bool had = false;
    bool ahead = false;
    for (std::uint64_t i = 0; i < 9 * second; ++i) {
        session.Frame();
        const PW::BodyEffects* own = session.Client(0).Get<PW::BodyEffects>(one);
        REQUIRE(own != nullptr);
        had = had || own->list.size() == 3U;
        // It ends the first of them before the Match does: it is ahead.
        ahead = ahead || own->list.size() < match.Get<PW::BodyEffects>(one)->list.size();
        REQUIRE_MESSAGE(session.Client(1).Get<PW::BodyEffects>(one) == nullptr, "[pvp-effect-private]");
    }
    CHECK_MESSAGE(had, "[pvp-effect-net] the Client has them");
    CHECK_MESSAGE(ahead, "[pvp-effect-net] and predicts them");
    session.Frames(40);
    const PW::BodyEffects& there = *match.Get<PW::BodyEffects>(one);
    CHECK_MESSAGE((there.list.size() == 1U && there.list.front().effect == kBleeding), "the premise: the two ended");
    CHECK_MESSAGE(*session.Client(0).Get<PW::BodyEffects>(one) == there, "[pvp-effect-net]");
    // Between two of its beats both ends have the same HP.
    for (std::uint64_t i = 0; i < 2 * second && (TickOf(match) - now) % (2 * second) != second; ++i) session.Frame();
    CHECK_MESSAGE(session.Client(0).Get<PW::PlayerCombat>(one)->hp == match.Get<PW::PlayerCombat>(one)->hp, "[pvp-effect-net]");
    CHECK_MESSAGE(session.Client(1).Get<PW::PlayerCombat>(one)->hp == match.Get<PW::PlayerCombat>(one)->hp, "[pvp-effect-net] the other one sees its HP");
    CHECK(match.Get<PW::PlayerCombat>(one)->hp < 60'000U);
}
