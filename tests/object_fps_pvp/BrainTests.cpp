// How a monster decides (sim/Brain.hpp; monster-brain declaration 10.1: B6's brains and B7): what a brain's file may not
// say, and what Decide does with one, without a World. The brains are the tests' own but the shipped one.
#include <doctest/doctest.h>

#include "object_fps_pvp/sim/Brain.hpp"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <limits>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace {
using namespace object_fps_pvp::sim;

constexpr std::uint64_t kNanos = 15'625'000;  // 64 steps a second
constexpr std::uint64_t kSecond = 64;

std::string FileText(const std::string& path) {
    std::ifstream file(std::string(PVP_CONTENT_ROOT) + "/" + path);
    REQUIRE(file);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

std::string BrainText(const std::string& states, const std::string& more = R"("think_seconds": 0.1, "sight": {"zones": [{"degrees": 120, "from_metres": 0, "to_metres": 8}]}, "hearing": 1)") {
    return R"({"version": 5, "id": "b", )" + more + R"(, "states": [)" + states + "]}";
}
Brain Read(const std::string& states) {
    std::string error;
    auto brain = ParseBrain(BrainText(states), error);
    REQUIRE_MESSAGE(brain.has_value(), error);
    return std::move(*brain);
}
// A state that stands, with the tos given.
std::string Standing(const std::string& name, const std::string& to = "") {
    return R"({"name": ")" + name + R"(", "do": {"action": "stand"})" + (to.empty() ? "" : R"(, "to": [)" + to + "]") + "}";
}
std::string To(const std::string& state, const std::string& when) { return R"({"state": ")" + state + R"(", "when": [)" + when + "]}"; }
std::string Is(const std::string& name, const std::string& more = "") { return R"({"is": ")" + name + "\"" + (more.empty() ? "" : ", " + more) + "}"; }

// A brain thinking on: its facts, and where it is after each thought.
struct Mind {
    Brain brain;
    BrainFacts facts{.tick = 1000, .stepNanos = kNanos};
    std::optional<BrainStanding> standing;
    BrainDecision last;
    explicit Mind(const std::string& states) : brain(Read(states)) {}
    // Thinks ticks later; gives the name of what it does.
    std::string Think(const std::uint64_t ticks = 1) {
        facts.tick += ticks;
        last = Decide(brain, standing, facts);
        standing = last.standing;
        REQUIRE(standing->doing.has_value());
        return brain.states.at(*standing->doing).name;
    }
};
} // namespace

TEST_CASE("PvP brains: the shipped stalker reads: calm, a patrol of two, wary in three steps, a leaving of two, a search of five, a stop as it finds him, a hunt that picks") {
    std::string error;
    const auto brain = ParseBrain(FileText("brains/stalker.json"), error);
    REQUIRE_MESSAGE(brain.has_value(), error);
    CHECK(brain->id == "stalker");
    CHECK(brain->thinkSeconds == 0.1);
    CHECK(brain->hearing == 1.0F);
    CHECK_MESSAGE(brain->sight == (Sight{{{120.0F, 0.0F, 8.0F, 0.4, 2.0}, {220.0F, 0.0F, 4.0F, 0.8, 1.6}, {360.0F, 0.0F, 1.5F, 0.3, 0.3}}, 3.0F, 0.4F, 5.0, 1.0, 2.0}), "[mn-read]");
    std::vector<std::string> names;
    for (const BrainState& state : brain->states) names.push_back(state.name);
    REQUIRE(names == (std::vector<std::string>{"calm", "patrol", "stroll", "rest", "wary", "stare", "check", "peer", "leave", "walk_off", "look_back", "circle", "look", "turn", "watch",
                                               "go_a", "go_b", "spot", "hunt", "slam", "face", "chase", "gaze"}));
    const auto at = [&](const char* name) { return static_cast<std::uint32_t>(std::find(names.begin(), names.end(), name) - names.begin()); };
    const auto state = [&](const char* name) -> const BrainState& { return brain->states.at(at(name)); };
    CHECK_MESSAGE((state("calm").action == BrainAction{GoTo{BrainPlace::Home, 0.4F}}), "[mm-read]");
    CHECK_MESSAGE(state("calm").to.front() == (BrainTransition{at("spot"), {{BrainConditionKind::SeesTarget, 0.0}}}), "[mm-read]");
    CHECK_MESSAGE(state("calm").to.at(2) == (BrainTransition{at("wary"), {{BrainConditionKind::Suspects, 0.0}}}), "[mn-read]");
    CHECK_MESSAGE(state("stare").to.front() == (BrainTransition{at("check"), {{BrainConditionKind::InState, 1.0, 1.5}}}), "[mn-read] a time drawn");
    CHECK_MESSAGE((state("check").action == BrainAction{GoTo{BrainPlace::LastKnown, 0.5F}}), "[mn-read] slowly");
    CHECK_MESSAGE((state("peer").action == BrainAction{Glance{{-70.0F, 70.0F, 180.0F}, 0.6}}), "[mn-read]");
    CHECK_MESSAGE((state("look").action == BrainAction{Rest{{{0.0F, -70.0F, 70.0F}, 0.3}, 1.5, 2.5, 0U}}), "[mn-read] first to where he was");
    CHECK_MESSAGE(state("calm").to.back() == (BrainTransition{at("patrol"), {{.is = BrainConditionKind::Has, .behaviour = *BehaviourNamed("patrol")}}}), "[mp2-read]");
    CHECK_MESSAGE((state("stroll").action == BrainAction{GoTo{BrainPlace::Post, 0.4F}}), "[mp2-read]");
    CHECK_MESSAGE((state("rest").action == BrainAction{Rest{{{-60.0F, 60.0F, 0.0F}, 1.0}, 2.0, 5.0}}), "[mp2-read]");
    CHECK_MESSAGE(state("rest").to.front() == (BrainTransition{at("stroll"), {{BrainConditionKind::Rested}}}), "[mp2-read]");
    CHECK_MESSAGE((brain->behaviours.all() && brain->hearingBehaviour == BehaviourNamed("investigate") && brain->wander == Wander{5.0F, 2.0F, 10.0F}), "[mp2-read]");
    CHECK_MESSAGE((state("circle").kind == BrainStateKind::Steps &&
                   state("circle").inner == std::vector<std::uint32_t>{at("look"), at("turn"), at("watch"), at("go_a"), at("go_b")}), "[mm-read] its steps");
    CHECK_MESSAGE((state("go_a").level == 1U && state("go_a").parent == std::optional<std::uint32_t>{at("circle")}), "[mm-read] where a step is");
    CHECK_MESSAGE(state("go_b").to.at(1) == (BrainTransition{at("look"), {{BrainConditionKind::Stuck, 1.0}}}), "[mm-read] a value");
    CHECK_MESSAGE((state("hunt").kind == BrainStateKind::Choices && state("hunt").inner == std::vector<std::uint32_t>{at("slam"), at("face"), at("chase"), at("gaze")}),
                  "[mm-read] its choices");
    CHECK_MESSAGE(state("slam").action == BrainAction{Attack{"slam"}}, "[ms-brain-read]");
    CHECK_MESSAGE(state("slam").when.back() == (BrainCondition{BrainConditionKind::AttackReady, 0.0, 0.0, "slam"}), "[ms-brain-read]");
    CHECK_MESSAGE((state("face").score == BrainScore{2.0F, {}} && state("face").when.size() == 1U), "[mm-read]");
    CHECK_MESSAGE((state("chase").action == BrainAction{GoTo{BrainPlace::LastKnown, 1.5F}} &&
                   state("chase").when == std::vector<BrainCondition>{{BrainConditionKind::SeesTarget, 0.0}}), "[mm-read] only while it sees him");
    for (const auto& [name, mood] : std::vector<std::pair<const char*, const char*>>{
             {"calm", "calm"}, {"stare", "wary"}, {"peer", "wary"}, {"walk_off", "calm"}, {"look_back", "calm"}, {"look", "search"}, {"slam", "hunt"}, {"chase", "hunt"}}) {
        CHECK_MESSAGE(state(name).mood == mood, "[mv-shipped-moods] " << name);
    }
    CHECK_MESSAGE(Moves(*brain), "[mm-moves]");
    CHECK_MESSAGE(!Moves(Read(Standing("a"))), "[mm-moves] one that only stands");
    const auto blind = ParseBrain(BrainText(Standing("a"), R"("think_seconds": 0.1, "hearing": 1)"), error);
    REQUIRE_MESSAGE(blind.has_value(), error);
    CHECK_MESSAGE(blind->sight == Sight{}, "[mn-read] without a sight it sees nobody");
    // The ends of what may be written: crouching changes nothing, it is wary only as it is certain, a time that is not drawn.
    const auto ends = ParseBrain(BrainText(Standing("a", To("a", Is("in_state", R"("seconds": 2, "to_seconds": 2)"))),
                                           R"("think_seconds": 0.1, "hearing": 1, "sight": {"zones": [{"degrees": 360, "from_metres": 0, "to_metres": 8, "near_seconds": 1,
                                              "far_seconds": 1}], "crouch_scale": 1, "wary_at": 1, "forget_seconds": 5, "lose_seconds": 1})"),
                                 error);
    REQUIRE_MESSAGE(ends.has_value(), "[mn-read-ends] " << error);
    CHECK_MESSAGE((ends->sight.crouchScale == 1.0F && ends->sight.waryAt == 1.0F), "[mn-read-ends]");
    CHECK_MESSAGE(ends->sight.turnedAwaySeconds == 0.0, "[mk-read] it may be left out");
    const Brain rooted = Read(R"({"name": "a", "do": {"action": "attack", "attack": "bite"}, "to": [)" + To("b", Is("attack_ready", R"("attack": "spit")")) +
                              "]}, " + Standing("b"));
    CHECK_MESSAGE(!Moves(rooted), "[ms-brain-legs] an attack takes none");
    CHECK_MESSAGE(AttacksOf(rooted) == (std::vector<std::string>{"bite", "spit"}), "[ms-brain-attacks] what it does and what it asks");
    CHECK_MESSAGE(AttacksOf(*brain) == (std::vector<std::string>{"slam", "slam"}), "[ms-brain-attacks] a choice's when too");
}

TEST_CASE("PvP brains: each thing a brain may not say is refused, naming the state") {
    const auto refused = [](const std::string& text, const std::string& why) {
        CAPTURE(text);
        std::string error;
        CHECK_FALSE_MESSAGE(ParseBrain(text, error).has_value(), "[mm-refused]");
        CHECK_MESSAGE(error.find(why) != std::string::npos, "[mm-refused] expected '" << why << "', read: " << error);
    };
    const auto states = [&](const std::string& text, const std::string& why) { refused(BrainText(text), why); };
    // The brain's own members.
    const std::string sight = R"("sight": {"zones": [{"degrees": 120, "from_metres": 0, "to_metres": 8}]})", think = R"("think_seconds": 0.1)", hearing = R"("hearing": 1)";
    refused(R"({"version": 4})", "unsupported version");
    refused(R"({"version": 6})", "unsupported version");
    refused(R"({"version": 5, "id": "b", "mood": "calm"})", "the brain takes no 'mood'");
    refused(R"({"version": 5, "id": "", )" + think + ", " + sight + ", " + hearing + R"(, "states": [)" + Standing("a") + "]}", "id is not of 1 to 64 bytes");
    refused(R"({"version": 5, "id": ")" + std::string(65, 'b') + R"("})", "id is not of 1 to 64 bytes");
    refused(BrainText(Standing("a"), sight + ", " + hearing), "missing member think_seconds");
    refused(BrainText(Standing("a"), R"("think_seconds": 0, )" + sight + ", " + hearing), "think_seconds is not a finite positive number");
    const auto seeing = [&](const std::string& text, const std::string& why) {
        refused(BrainText(Standing("a"), think + R"(, "sight": )" + text + ", " + hearing), why);
    };
    const std::string timed = R"({"degrees": 120, "from_metres": 0, "to_metres": 8, "near_seconds": 0.4, "far_seconds": 2})",
                      plain = R"({"degrees": 120, "from_metres": 0, "to_metres": 8})";
    seeing("{}", "missing member zones");
    seeing(R"({"zones": []})", "sight.zones is empty");
    seeing(R"({"zones": [)" + plain + R"(], "up": 1})", "takes no 'up'");
    seeing(R"({"zones": [{"degrees": 120, "to_metres": 8}]})", "missing member from_metres");
    seeing(R"({"zones": [{"degrees": 0, "from_metres": 0, "to_metres": 8}]})", "degrees is not a finite positive number");
    seeing(R"({"zones": [{"degrees": 361, "from_metres": 0, "to_metres": 8}]})", "a zone's degrees are over 360");
    seeing(R"({"zones": [{"degrees": 120, "from_metres": -1, "to_metres": 8}]})", "from_metres is below 0");
    seeing(R"({"zones": [{"degrees": 120, "from_metres": 8, "to_metres": 8}]})", "to_metres is not over its from_metres");
    seeing(R"({"zones": [{"degrees": 120, "from_metres": 0, "to_metres": 8, "near_seconds": 1}]})", "missing member far_seconds");
    seeing(R"({"zones": [{"degrees": 120, "from_metres": 0, "to_metres": 8, "far_seconds": 1}]})", "missing member near_seconds");
    seeing(R"({"zones": [{"degrees": 120, "from_metres": 0, "to_metres": 8, "near_seconds": 0, "far_seconds": 1}]})", "near_seconds is not a finite positive number");
    seeing(R"({"zones": [)" + plain + R"(], "wary_at": 0.4})", "a sight none of whose zones takes time takes no 'wary_at'");
    const auto tuned = [&](const std::string& more, const std::string& why) { seeing(R"({"zones": [)" + plain + ", " + timed + "]" + more + "}", why); };
    tuned("", "missing member crouch_scale");
    tuned(R"(, "crouch_scale": 0.9, "wary_at": 0.4, "forget_seconds": 5, "lose_seconds": 1)", "sight.crouch_scale is under 1");
    tuned(R"(, "crouch_scale": 3, "forget_seconds": 5, "lose_seconds": 1)", "missing member wary_at");
    tuned(R"(, "crouch_scale": 3, "wary_at": 0, "forget_seconds": 5, "lose_seconds": 1)", "sight.wary_at is not a finite positive number");
    tuned(R"(, "crouch_scale": 3, "wary_at": 1.1, "forget_seconds": 5, "lose_seconds": 1)", "sight.wary_at is over 1");
    tuned(R"(, "crouch_scale": 3, "wary_at": 0.4, "lose_seconds": 1)", "missing member forget_seconds");
    tuned(R"(, "crouch_scale": 3, "wary_at": 0.4, "forget_seconds": 5)", "missing member lose_seconds");
    tuned(R"(, "crouch_scale": 3, "wary_at": 0.4, "forget_seconds": 5, "lose_seconds": 1, "turned_away_seconds": 0)", "sight.turned_away_seconds is not a finite positive number");
    seeing(R"({"zones": [)" + plain + R"(], "turned_away_seconds": 2})", "a sight none of whose zones takes time takes no 'turned_away_seconds'");
    refused(BrainText(Standing("a"), think + ", " + sight), "missing member hearing");
    refused(BrainText(Standing("a"), think + ", " + sight + R"(, "hearing": -0.5)"), "hearing is below 0");
    refused(BrainText(""), "states is empty");
    // A state.
    states(R"({"do": {"action": "stand"}})", "missing member name");
    states(R"({"name": "", "do": {"action": "stand"}})", "a state's name is empty");
    states(R"({"name": "a", "do": {"action": "stand"}, "mood": 1})", "state 'a': mood");
    states(R"({"name": "a", "do": {"action": "stand"}, "mood": ""})", "state 'a': its mood is empty");
    states(R"({"name": "a", "do": {"action": "stand"}, "tone": "calm"})", "state 'a': a state takes no 'tone'");
    states(R"({"name": "a"})", "state 'a': it has not one of do, steps and choices");
    states(R"({"name": "a", "do": {"action": "stand"}, "steps": [)" + Standing("b") + "]}", "state 'a': it has not one of do, steps and choices");
    states(R"({"name": "a", "steps": []})", "state 'a': steps is empty");
    states(R"({"name": "a", "choices": []})", "state 'a': choices is empty");
    states(Standing("a", To("b", Is("heard"))) + ", " + Standing("b") + ", " + Standing("b"), "state 'b': another state has the name");
    states(R"({"name": "a", "steps": [)" + Standing("a") + "]}", "state 'a': state 'a': another state has the name");
    // An action.
    const auto action = [&](const std::string& text, const std::string& why) { states(R"({"name": "a", "do": )" + text + "}", "state 'a': " + why); };
    action(R"({"action": "dance"})", "action 'dance' is not known");
    action(R"({"action": "stand", "to": "home"})", "stand takes no 'to'");
    action(R"({"action": "go"})", "missing member to");
    action(R"({"action": "go", "to": "away"})", "to 'away' is not known");
    action(R"({"action": "face_target", "turns": 1})", "face_target takes no 'turns'");
    action(R"({"action": "go", "to": "home", "speed_scale": 0})", "speed_scale is not a finite positive number");
    action(R"({"action": "look_around", "turns": 1})", "action 'look_around' is not known");
    action(R"({"action": "glance", "degrees": [90]})", "missing member hold_seconds");
    action(R"({"action": "glance", "degrees": [], "hold_seconds": 1})", "degrees is empty");
    action(R"({"action": "glance", "degrees": [90, 181], "hold_seconds": 1})", "degrees has one over half a turn");
    action(R"({"action": "glance", "degrees": [90], "hold_seconds": 0})", "hold_seconds is not a finite positive number");
    action(R"({"action": "attack"})", "missing member attack");
    action(R"({"action": "attack", "attack": "slam", "to": "home"})", "attack takes no 'to'");
    // A to and its conditions.
    states(Standing("a", To("ghost", Is("heard"))), "state 'a': its to 'ghost' is no state");
    states(Standing("a", R"({"state": "a"})"), "state 'a': missing member when");
    states(Standing("a", To("a", "")), "state 'a': when is empty");
    states(Standing("a", R"({"state": "a", "when": [)" + Is("heard") + R"(], "after": 1})"), "a to takes no 'after'");
    states(Standing("a", To("a", Is("bored"))), "condition 'bored' is not known");
    states(Standing("a", To("a", Is("heard", R"("seconds": 1)"))), "heard takes no 'seconds'");
    states(Standing("a", To("a", Is("in_state"))), "missing member seconds");
    states(Standing("a", To("a", Is("in_state", R"("seconds": 0)"))), "in_state.seconds is not a finite positive number");
    states(Standing("a", To("a", Is("in_state", R"("seconds": 2, "to_seconds": 1.9)"))), "in_state.to_seconds is under its seconds");
    states(Standing("a", To("a", Is("target_unseen", R"("seconds": 1, "to_seconds": 2)"))), "target_unseen takes no 'to_seconds'");
    states(Standing("a", To("a", Is("suspects", R"("seconds": 1)"))), "suspects takes no 'seconds'");
    states(Standing("a", To("a", Is("target_within", R"("metres": -1)"))), "target_within.metres is not a finite positive number");
    states(Standing("a", To("a", Is("attack_ready"))), "missing member attack");
    states(Standing("a", To("a", Is("attack_ready", R"("attack": 1)"))), "attack_ready.attack");
    states(Standing("a", To("a", Is("arrived"))), "condition 'arrived' is only asked of a state that goes");
    states(R"({"name": "a", "steps": [)" + Standing("b") + R"(], "to": [)" + To("a", Is("stuck", R"("seconds": 1)")) + "]}",
           "condition 'stuck' is only asked of a state that goes");
    // Into another state's steps, from beside it or from a step of another.
    const std::string inner = R"({"name": "s", "steps": [)" + Standing("in") + "]}";
    states(Standing("a", To("s", Is("heard")) + ", " + To("in", Is("hurt"))) + ", " + inner, "state 'a': its to 'in' is neither beside it nor beside a state it is in");
    states(Standing("a") + ", " + Standing("b"), "state 'b': nothing leads to it");
    states(R"({"name": "s", "steps": [)" + Standing("in") + ", " + Standing("next") + "]}", "state 'next': nothing leads to it");
    // Choices.
    const auto choices = [&](const std::string& options, const std::string& why) { states(R"({"name": "a", "choices": [)" + options + "]}", why); };
    const std::string stands = R"("do": {"action": "stand"})";
    choices(R"({"name": "o", )" + stands + "}", "state 'a': state 'o': missing member score");
    choices(R"({"name": "o", "score": 1, "steps": []})", "an option takes no 'steps'");
    choices(R"({"name": "o", "score": 1, )" + stands + R"(, "to": []})", "an option takes no 'to'");
    choices(R"({"name": "o", "score": 1, )" + stands + R"(, "when": [)" + Is("sees_target") + "]}", "each of its choices has a when");
    for (const char* asked : {"heard", "hurt", "arrived", "stuck", "in_state"}) {
        choices(R"({"name": "o", "score": 1, "do": {"action": "go", "to": "home"}, "when": [)" + Is(asked) + "]}",
                "condition '" + std::string(asked) + "' is only asked in a to");
    }
    const auto score = [&](const std::string& text, const std::string& why) { choices(R"({"name": "o", )" + stands + R"(, "score": )" + text + "}", why); };
    score(R"("high")", "score");
    score(R"({"base": 1})", "missing member add");
    score(R"({"base": 1, "add": []})", "score.add is empty");
    score(R"({"base": 1, "add": [{"of": "luck", "from": [0, 0], "to": [1, 1]}]})", "of 'luck' is not known");
    score(R"({"base": 1, "add": [{"of": "health_share", "from": [0], "to": [1, 1]}]})", "from is not of two numbers");
    score(R"({"base": 1, "add": [{"of": "health_share", "from": [1, 0], "to": [1, 1]}]})", "is from and to the same measure");
    // Too deep, and too many; the most of each reads.
    const auto nested = [](const int levels) {
        std::string text = Standing("s" + std::to_string(levels));
        for (int level = levels - 1; level >= 1; --level) text = R"({"name": "s)" + std::to_string(level) + R"(", "steps": [)" + text + "]}";
        return text;
    };
    CHECK_MESSAGE(Read(nested(4)).states.size() == 4U, "[mm-most]");
    states(nested(5), "it is deeper than 4 levels");
    const auto chain = [](const int count) {
        std::string text;
        for (int i = 0; i < count; ++i) text += (i == 0 ? "" : ", ") + Standing("s" + std::to_string(i), To("s" + std::to_string((i + 1) % count), Is("heard")));
        return text;
    };
    CHECK_MESSAGE(Read(chain(64)).states.size() == 64U, "[mm-most]");
    states(chain(65), "there are more than 64 states");
}

TEST_CASE("PvP brains: a state's mood is its own, or that of the state it is in; a decision says that of what it does") {
    Mind mind(R"({"name": "search", "mood": "wary", "to": [)" + To("hunt", Is("sees_target")) + R"(], "steps": [)" + Standing("walk", To("look", Is("heard"))) +
              R"(, {"name": "look", "mood": "lost", "do": {"action": "stand"}}]}, {"name": "hunt", "mood": "hunt", "to": [)" + To("still", Is("no_target")) +
              R"(], "choices": [{"name": "strike", "mood": "rage", "score": 2, "when": [)" + Is("target_within", R"("metres": 1)") +
              R"(], "do": {"action": "stand"}}, {"name": "chase", "score": 1, "do": {"action": "stand"}}]}, )" + Standing("still"));
    CHECK_MESSAGE(FirstMood(mind.brain) == "wary", "[mv-first-mood] its first step's");
    CHECK_MESSAGE(FirstMood(Read(R"({"name": "a", "mood": "x", "steps": [{"name": "b", "mood": "y", "do": {"action": "stand"}}]})")) == "y", "[mv-first-mood]");
    CHECK_MESSAGE(FirstMood(Read(Standing("a"))).empty(), "[mv-first-mood] none");
    CHECK_MESSAGE(MoodsOf(mind.brain) == (std::vector<std::string>{"wary", "wary", "lost", "hunt", "rage", "hunt"}), "[mv-moods] and the last has none");
    REQUIRE(mind.Think() == "walk");
    CHECK_MESSAGE(mind.last.mood == "wary", "[mv-mood-outer] a step without one");
    mind.facts.heard = true;
    REQUIRE(mind.Think() == "look");
    CHECK_MESSAGE(mind.last.mood == "lost", "[mv-mood-own] a step with one");
    mind.facts.seesTarget = mind.facts.hasTarget = true;
    REQUIRE(mind.Think() == "chase");
    CHECK_MESSAGE(mind.last.mood == "hunt", "[mv-mood-outer] an option without one");
    mind.facts.targetDistance = 0.5F;
    REQUIRE(mind.Think() == "strike");
    CHECK_MESSAGE(mind.last.mood == "rage", "[mv-mood-own] an option with one");
    mind.facts = BrainFacts{.tick = mind.facts.tick, .stepNanos = kNanos};
    REQUIRE(mind.Think() == "still");
    CHECK_MESSAGE(mind.last.mood.empty(), "[mv-mood-none] that of the state before it does not stay");
}

TEST_CASE("PvP brains: it begins at its first state; an outer state's to comes before an inner one's, and one is taken at a time") {
    // Both the search's and its step's to hold at once.
    Mind mind(R"({"name": "search", "to": [)" + To("hunt", Is("sees_target")) + R"(], "steps": [)" + Standing("walk", To("look", Is("heard"))) + ", " +
              Standing("look", To("walk", Is("hurt"))) + "]}, " + Standing("hunt"));
    CHECK_MESSAGE(mind.Think() == "walk", "[mm-begin] the first step of the first state");
    CHECK_MESSAGE(mind.last.begins, "[mm-begin]");
    CHECK_MESSAGE(mind.Think() == "walk", "[mm-steps] a step is left by a to alone");
    CHECK_MESSAGE(!mind.last.begins, "[mm-begin] it goes on");
    mind.facts.heard = true;
    CHECK_MESSAGE(mind.Think() == "look", "[mm-inner] the step's own");
    CHECK_MESSAGE(mind.last.begins, "[mm-begin] another");
    mind.facts.hurt = true;
    mind.facts.seesTarget = mind.facts.hasTarget = true;
    CHECK_MESSAGE(mind.Think() == "hunt", "[mm-outer-first]");
    // Each leads on at once; and the first thought too takes a to, for what was heard before it.
    Mind chain(Standing("a", To("b", Is("heard"))) + ", " + Standing("b", To("c", Is("heard"))) + ", " + Standing("c"));
    chain.facts.heard = true;
    CHECK_MESSAGE(chain.Think() == "b", "[mm-one-at-a-time]");
    CHECK_MESSAGE(chain.Think() == "c", "[mm-one-at-a-time] the next only when it thinks again");
    Mind deaf(Standing("a", To("b", Is("heard"))) + ", " + Standing("b"));
    CHECK_MESSAGE(deaf.Think() == "a", "[mm-first-thought]");
}

TEST_CASE("PvP brains: of the tos of a state the first written whose conditions all hold is taken") {
    Mind mind(Standing("a", To("b", Is("heard") + ", " + Is("hurt")) + ", " + To("c", Is("heard")) + ", " + To("d", Is("heard"))) + ", " +
              Standing("b", To("a", Is("no_target"))) + ", " + Standing("c", To("a", Is("sees_target"))) + ", " + Standing("d"));
    mind.Think();
    mind.facts.heard = true;
    CHECK_MESSAGE(mind.Think() == "c", "[mm-all-hold] the first needs both");
    mind.facts.seesTarget = mind.facts.hasTarget = true;
    REQUIRE(mind.Think() == "a");
    mind.facts.hurt = true;
    CHECK_MESSAGE(mind.Think() == "b", "[mm-first-written]");
}

TEST_CASE("PvP brains: steps are entered at the first again, a state that leads to itself begins again, and in_state counts from its own state") {
    const std::string after = Is("in_state", R"("seconds": 1)");
    Mind mind(R"({"name": "s", "to": [)" + To("out", after) + R"(], "steps": [)" + Standing("one", To("two", Is("heard"))) + ", " +
              Standing("two", To("two", Is("hurt"))) + "]}, " + Standing("out", To("s", Is("heard")) + ", " + To("out", after)));
    CHECK(mind.Think() == "one");
    mind.facts.heard = true;
    CHECK(mind.Think(40) == "two");
    mind.facts.heard = false;
    mind.facts.hurt = true;
    CHECK_MESSAGE(mind.Think(10) == "two", "[mm-self]");
    CHECK_MESSAGE(mind.last.begins, "[mm-self] once more");
    mind.facts.hurt = false;
    CHECK_MESSAGE(mind.Think(13) == "two", "[mm-in-state] 63 steps in s");
    CHECK_MESSAGE(mind.Think(1) == "out", "[mm-in-state] a second since s, not since its step");
    CHECK_MESSAGE(mind.Think(kSecond - 1) == "out", "[mm-in-state]");
    CHECK_MESSAGE(!mind.last.begins, "[mm-in-state] not a second yet");
    mind.Think(1);
    CHECK_MESSAGE(mind.last.begins, "[mm-in-state] counted anew");
    mind.facts.heard = true;
    CHECK_MESSAGE(mind.Think() == "one", "[mm-steps] from the first again");
}

TEST_CASE("PvP brains: choices are picked anew each thought: what may be, the highest score, the first of equals") {
    const auto option = [](const std::string& name, const std::string& score, const std::string& when = "") {
        return R"({"name": ")" + name + R"(", "score": )" + score + (when.empty() ? "" : R"(, "when": [)" + when + "]") + R"(, "do": {"action": "stand"}})";
    };
    Mind mind(R"({"name": "a", "choices": [)" + option("low", "-1") + ", " + option("seen", "5", Is("sees_target")) + ", " + option("first", "2") + ", " +
              option("second", "2") + "]}");
    CHECK_MESSAGE(mind.Think() == "first", "[mm-choice] the first written of two equals");
    CHECK_MESSAGE(mind.last.begins, "[mm-choice]");
    mind.Think();
    CHECK_MESSAGE(!mind.last.begins, "[mm-choice] the same again goes on");
    mind.facts.seesTarget = mind.facts.hasTarget = true;
    CHECK_MESSAGE(mind.Think() == "seen", "[mm-choice] the highest");
    CHECK_MESSAGE(mind.last.begins, "[mm-choice] another");
    mind.facts.seesTarget = false;
    CHECK_MESSAGE(mind.Think() == "first", "[mm-choice] what may not be is out");
    // Lines: near, the one; far, the other; the same beyond their ends; and with no target, as far as can be.
    Mind far(R"({"name": "a", "choices": [)" + option("near", "2") + ", " +
             option("far", R"({"base": 1, "add": [{"of": "target_distance", "from": [2, 0], "to": [10, 3]}]})") + ", " +
             option("weak", R"({"base": -10, "add": [{"of": "health_share", "from": [0.5, 0], "to": [0.1, 20]}]})") + "]}");
    const auto at = [&](const float distance, const float health = 1.0F) {
        far.facts.targetDistance = distance;
        far.facts.healthShare = health;
        return far.Think();
    };
    CHECK_MESSAGE(at(0.0F) == "near", "[mm-line]");
    CHECK_MESSAGE(at(4.6F) == "near", "[mm-line] 1 + 0.975");
    CHECK_MESSAGE(at(4.8F) == "far", "[mm-line] 1 + 1.05");
    CHECK_MESSAGE(at(std::numeric_limits<float>::infinity()) == "far", "[mm-line] no target");
    CHECK_MESSAGE(at(0.0F, 0.3F) == "near", "[mm-line] -10 + 10");
    CHECK_MESSAGE(at(0.0F, 0.25F) == "weak", "[mm-line] -10 + 12.5, a line that falls");
    CHECK_MESSAGE(at(1.0e6F, 0.4F) == "far", "[mm-line] 4 and no more");
    CHECK_MESSAGE(at(1.0e6F, 0.2F) == "weak", "[mm-line] -10 + 15 over it");
}

TEST_CASE("PvP brains: each condition holds when what it asks is so, and not before") {
    // Whether the condition of a state that goes home holds with the facts, changed from none, 100 steps after it came to it.
    const auto holds = [](const std::string& condition, const auto& change) {
        Mind mind(R"({"name": "a", "do": {"action": "go", "to": "home"}, "to": [)" + To("b", condition) + "]}, " + Standing("b"));
        // In its first thought none holds: it has a target, seen this very step.
        mind.facts.hasTarget = true;
        mind.facts.seenTick = mind.facts.tick + 1;
        REQUIRE(mind.Think() == "a");
        mind.facts.hasTarget = false;
        mind.facts.seenTick = 0;
        mind.facts.tick += 100;
        change(mind.facts);
        return mind.Think(0) == "b";
    };
    const auto none = [](BrainFacts&) {};
    CHECK_MESSAGE(!holds(Is("sees_target"), none), "[mm-condition]");
    CHECK_MESSAGE(holds(Is("sees_target"), [](BrainFacts& f) { f.seesTarget = true; }), "[mm-condition]");
    CHECK_MESSAGE(holds(Is("no_target"), none), "[mm-condition]");
    CHECK_MESSAGE(!holds(Is("no_target"), [](BrainFacts& f) { f.hasTarget = true; }), "[mm-condition]");
    CHECK_MESSAGE(holds(Is("heard"), [](BrainFacts& f) { f.heard = true; }), "[mm-condition]");
    CHECK_MESSAGE(!holds(Is("heard"), [](BrainFacts& f) { f.hurt = true; }), "[mm-condition]");
    CHECK_MESSAGE(holds(Is("hurt"), [](BrainFacts& f) { f.hurt = true; }), "[mm-condition]");
    CHECK_MESSAGE(!holds(Is("hurt"), [](BrainFacts& f) { f.heard = true; }), "[mm-condition]");
    CHECK_MESSAGE(!holds(Is("suspects"), [](BrainFacts& f) { f.seesTarget = true; }), "[mn-condition] suspects");
    CHECK_MESSAGE(holds(Is("suspects"), [](BrainFacts& f) { f.suspects = true; }), "[mn-condition] suspects");
    const std::string unseen = Is("target_unseen", R"("seconds": 1)");
    const auto unseenFor = [&](const std::uint64_t ticks, const bool sees = false) {
        return holds(unseen, [&](BrainFacts& f) {
            f.hasTarget = true;
            f.seesTarget = sees;
            f.seenTick = f.tick - ticks;
        });
    };
    CHECK_MESSAGE(!unseenFor(kSecond - 1), "[mm-condition] target_unseen");
    CHECK_MESSAGE(unseenFor(kSecond), "[mm-condition] target_unseen");
    CHECK_MESSAGE(!unseenFor(kSecond, true), "[mm-condition] it sees it");
    CHECK_MESSAGE(!holds(unseen, none), "[mm-condition] nobody to see");
    const auto within = [&](const float distance, const bool sees) {
        return holds(Is("target_within", R"("metres": 0.5)"), [&](BrainFacts& f) {
            f.hasTarget = true;
            f.seesTarget = sees;
            f.targetDistance = distance;
        });
    };
    CHECK_MESSAGE(within(0.5F, true), "[mm-condition] target_within");
    CHECK_MESSAGE(!within(0.51F, true), "[mm-condition] target_within");
    CHECK_MESSAGE(!within(0.5F, false), "[mm-condition] target_within: it must see it");
    const auto ready = [&](const char* attack) {
        return holds(Is("attack_ready", R"("attack": "slam")"), [&](BrainFacts& f) { f.readyAttacks = {"poke", attack}; });
    };
    CHECK_MESSAGE(ready("slam"), "[ms-brain-ready]");
    CHECK_MESSAGE(!ready("kick"), "[ms-brain-ready] others are");
    CHECK_MESSAGE(holds(Is("arrived"), [](BrainFacts& f) { f.atHome = true; }), "[mm-condition]");
    CHECK_MESSAGE(!holds(Is("arrived"), [](BrainFacts& f) { f.atLastKnown = true; }), "[mm-condition] somewhere else");
    const auto stuck = [&](const std::uint64_t progress, const bool there = false) {
        return holds(Is("stuck", R"("seconds": 1)"), [&](BrainFacts& f) {
            f.progressTick = f.tick - progress;
            f.atHome = there;
        });
    };
    CHECK_MESSAGE(stuck(kSecond), "[mm-condition] stuck");
    CHECK_MESSAGE(!stuck(kSecond - 1), "[mm-condition] stuck");
    CHECK_MESSAGE(!stuck(kSecond, true), "[mm-condition] it is there");
    // Its legs stood still before it came to the state: that is not this go's.
    CHECK_MESSAGE(!holds(Is("stuck", R"("seconds": 2)"), none), "[mm-condition] stuck counts from when it came to the state");
}

TEST_CASE("PvP brains: in_state with a to_seconds is over at a time between the two, another each time it is entered, the same for the same monster and step") {
    // How long each of twenty stays was, in steps; it thinks every so many.
    const auto stays = [](const std::uint64_t self, const std::uint64_t every = 1) {
        const std::string to = Is("in_state", R"("seconds": 1, "to_seconds": 1.5)");
        Mind mind(Standing("a", To("b", to)) + ", " + Standing("b", To("a", to)));
        mind.facts.self = self;
        std::vector<std::uint64_t> lengths;
        std::string at = mind.Think();
        std::uint64_t since = mind.facts.tick;
        while (lengths.size() < 20U && mind.facts.tick < 1000 + 40 * kSecond) {
            const std::string now = mind.Think(every);
            if (now == at) continue;
            lengths.push_back(mind.facts.tick - since);
            since = mind.facts.tick;
            at = now;
        }
        return lengths;
    };
    std::vector<std::uint64_t> mine = stays(7);
    REQUIRE(mine.size() == 20U);
    CHECK_MESSAGE(mine == stays(7), "[mn-drawn-same]");
    CHECK_MESSAGE(mine != stays(8), "[mn-drawn-other] another monster");
    for (const std::uint64_t length : mine) CHECK_MESSAGE((length >= kSecond && length <= kSecond * 3 / 2), "[mn-drawn-range] " << length);
    for (const std::uint64_t length : stays(7, 7)) CHECK_MESSAGE((length >= kSecond && length < kSecond * 3 / 2 + 7), "[mn-drawn-late] a thought at most: " << length);
    std::sort(mine.begin(), mine.end());
    CHECK_MESSAGE(std::unique(mine.begin(), mine.end()) - mine.begin() >= 3, "[mn-drawn-varied]");
}

namespace {
// What it does with a behaviour on and with it off, and the behaviours it says it has.
const std::string kHas = Is("has", R"("behaviour": "search")");
std::string Patrolling(const std::string& more, const std::string& states) {
    return BrainText(states, R"("think_seconds": 0.1, "hearing": 1)" + more);
}
constexpr const char* kWander = R"(, "wander": {"radius_metres": 5, "least_metres": 2, "way_metres": 10})";
constexpr const char* kRest = R"({"action": "rest", "degrees": [-60, 60], "hold_seconds": 1, "seconds": 2})";
} // namespace

TEST_CASE("PvP brains: has holds with the behaviour on; without it the next to that holds is taken") {
    std::string error;
    auto brain = ParseBrain(Patrolling(R"(, "behaviours": {"search": true})",
                                       Standing("a", To("b", Is("no_target") + ", " + kHas) + ", " + To("c", Is("no_target"))) + ", " + Standing("b") + ", " + Standing("c")),
                            error);
    REQUIRE_MESSAGE(brain.has_value(), error);
    const auto goes = [&](const char* on) {
        BrainFacts facts{.tick = 1000, .stepNanos = kNanos};
        if (on != nullptr) facts.behaviours.set(*BehaviourNamed(on));
        return brain->states.at(*Decide(*brain, std::nullopt, facts).standing.doing).name;
    };
    CHECK_MESSAGE(goes("search") == "b", "[mp2-has]");
    CHECK_MESSAGE(goes(nullptr) == "c", "[mp2-has]");
    CHECK_MESSAGE(goes("patrol") == "c", "[mp2-has] another is on");
    // An option's when may ask it too.
    brain = ParseBrain(Patrolling(R"(, "behaviours": {"search": true})",
                                  R"({"name": "a", "choices": [{"name": "b", "score": 2, "do": {"action": "stand"}, "when": [)" + kHas +
                                      R"(]}, {"name": "c", "score": 1, "do": {"action": "stand"}}]})"),
                       error);
    REQUIRE_MESSAGE(brain.has_value(), error);
    CHECK_MESSAGE((goes("search") == "b" && goes(nullptr) == "c"), "[mp2-has] in an option");
}

TEST_CASE("PvP brains: a post is arrived at, a rest is over, when the caller says so; hearing goes with its behaviour") {
    std::string error;
    const auto brain = ParseBrain(Patrolling(std::string(R"(, "hearing_behaviour": "investigate", "behaviours": {"investigate": true})") + kWander,
                                             R"({"name": "walks", "do": {"action": "go", "to": "post"}, "to": [)" + To("rests", Is("arrived")) +
                                                 R"(]}, {"name": "rests", "do": )" + kRest + R"(, "to": [)" + To("walks", Is("rested")) + "]}"),
                                  error);
    REQUIRE_MESSAGE(brain.has_value(), error);
    const auto next = [&](const std::uint32_t from, const bool atPost, const bool rested) {
        BrainFacts facts{.tick = 1000, .stepNanos = kNanos, .atHome = true, .atPost = atPost, .rested = rested};
        return Decide(*brain, BrainStanding{.state = from, .doing = std::nullopt}, facts).standing.state;
    };
    CHECK_MESSAGE((next(0, false, true) == 0U && next(0, true, false) == 1U), "[mp2-post]");
    CHECK_MESSAGE((next(1, true, false) == 1U && next(1, false, true) == 0U), "[mp2-rested]");
    CHECK_MESSAGE(Moves(*brain), "[mp2-post] it takes legs");
    CHECK_MESSAGE((HearingOf(*brain, BehaviourSet{}.set()) == 1.0F && HearingOf(*brain, BehaviourSet{}) == 0.0F), "[mp2-hearing]");
    CHECK_MESSAGE(HearingOf(Read(Standing("a")), BehaviourSet{}) == 1.0F, "[mp2-hearing] of a brain that says none it does not go");
}

TEST_CASE("PvP brains: what a brain may not say of its behaviours, its rest and its wander is refused") {
    const auto refused = [](const std::string& more, const std::string& states, const std::string& why, const std::string& member) {
        CAPTURE(more);
        CAPTURE(states);
        object_fps_pvp::data::Refusal refusal;
        CHECK_FALSE_MESSAGE(ParseBrain(Patrolling(more, states), refusal).has_value(), "[mp2-refused]");
        CHECK_MESSAGE(refusal.detail.find(why) != std::string::npos, "[mp2-refused] expected '" << why << "', read: " << refusal.detail);
        CHECK_MESSAGE(refusal.member == member, "[mp2-refused] at " << refusal.member);
    };
    const std::string asks = Standing("a", To("b", Is("no_target") + ", " + kHas) + ", " + To("b", Is("sees_target"))) + ", " + Standing("b");
    const std::string search = R"(, "behaviours": {"search": true})";
    // The names, and that those it says it has are those it asks for.
    refused(R"(, "behaviours": {"dance": true})", asks, "takes no 'dance'", "behaviours.dance");
    refused(R"(, "behaviours": {"search": false})", asks, "behaviours.search is not true", "behaviours.search");
    refused(search, Standing("a", To("a", Is("has", R"("behaviour": "dance")"))), "has.behaviour 'dance' is not known", "states");
    refused(R"(, "hearing_behaviour": "dance")", Standing("a"), "hearing_behaviour 'dance' is not known", "hearing_behaviour");
    refused("", asks, "behaviours has none, its states and its hearing ask for 'search'", "behaviours");
    refused(R"(, "behaviours": {"search": true, "patrol": true})", asks, "behaviours has 'patrol', 'search', its states", "behaviours");
    refused(R"(, "hearing_behaviour": "investigate")", Standing("a"), "ask for 'investigate'", "behaviours");
    // With some off a state it comes to has no way out: by has, by what it would hear, and by one only reached then.
    const std::string only = Standing("a", To("b", Is("sees_target"))) + ", " + Standing("b", To("a", Is("no_target") + ", " + kHas));
    refused(search, only, "state 'b': with 'search' off nothing leads out of it", "states");
    const std::string hears = R"(, "hearing_behaviour": "investigate", "behaviours": {"investigate": true})";
    refused(hears, Standing("a", To("b", Is("heard"))) + ", " + Standing("b"), "state 'a': with 'investigate' off nothing leads out of it", "states");
    refused(search, Standing("a", To("b", Is("sees_target"))) + ", " + Standing("b", To("b", Is("hurt")) + ", " + To("a", kHas)), "state 'b': with 'search' off", "states");
    refused(R"(, "behaviours": {"patrol": true, "search": true})",
            Standing("a", To("b", Is("sees_target"))) + ", " + Standing("b", To("a", kHas) + ", " + To("a", Is("has", R"("behaviour": "patrol")"))),
            "state 'b': with 'patrol', 'search' off", "states");
    // One it never comes to with both off, and does not get out of with one.
    refused(R"(, "behaviours": {"patrol": true, "search": true})",
            Standing("a", To("b", Is("has", R"("behaviour": "patrol")")) + ", " + To("c", Is("no_target"))) + ", " + Standing("b", To("a", kHas)) + ", " +
                Standing("c", To("a", Is("no_target"))),
            "state 'b': with 'search' off", "states");
    std::string error;
    CHECK_MESSAGE(ParseBrain(Patrolling(search, asks), error).has_value(), "[mp2-refused] b never has a way out: " << error);
    const std::string around = R"({"name": "a", "steps": [)" + Standing("in", To("next", kHas)) + ", " + Standing("next") + R"(], "to": [)" + To("b", Is("hurt")) + "]}, " + Standing("b");
    CHECK_MESSAGE(ParseBrain(Patrolling(search, around), error).has_value(), "[mp2-refused] the state it is in is left: " << error);
    // A rest, and what is asked of one.
    const auto rest = [&](const std::string& action, const std::string& why) { refused(kWander, R"({"name": "a", "do": )" + action + "}", why, "states"); };
    rest(R"({"action": "rest", "degrees": [], "hold_seconds": 1, "seconds": 2})", "degrees is empty");
    rest(R"({"action": "rest", "degrees": [60], "hold_seconds": 1})", "missing member seconds");
    rest(R"({"action": "rest", "degrees": [60], "hold_seconds": 1, "seconds": 2, "to_seconds": 1})", "to_seconds is under its seconds");
    refused("", Standing("a", To("a", Is("rested"))), "condition 'rested' is only asked of a state that rests", "states");
    // The wander.
    refused("", std::string(R"({"name": "a", "do": )") + kRest + "}", "state 'a' rests or goes to its post, and there is no wander", "wander");
    refused("", R"({"name": "a", "do": {"action": "go", "to": "post"}})", "state 'a' rests or goes to its post, and there is no wander", "wander");
    const auto wander = [&](const std::string& numbers, const std::string& why, const std::string& member) {
        refused(R"(, "wander": {)" + numbers + "}", Standing("a"), why, "wander." + member);
    };
    wander(R"("radius_metres": 0.9, "least_metres": 0.5, "way_metres": 10)", "is not from 1 to 20", "radius_metres");
    wander(R"("radius_metres": 20.1, "least_metres": 2, "way_metres": 30)", "is not from 1 to 20", "radius_metres");
    wander(R"("radius_metres": 5, "least_metres": 0, "way_metres": 10)", "is not a finite positive number", "least_metres");
    wander(R"("radius_metres": 5, "least_metres": 5, "way_metres": 10)", "least_metres is not under radius_metres", "least_metres");
    wander(R"("radius_metres": 5, "least_metres": 2, "way_metres": 4.9)", "way_metres is under radius_metres", "way_metres");
    wander(R"("radius_metres": 5, "least_metres": 2, "way_metres": 40.1)", "at most 40", "way_metres");
    CHECK_MESSAGE(ParseBrain(Patrolling(R"(, "wander": {"radius_metres": 5, "least_metres": 2, "way_metres": 5})",
                                        R"({"name": "a", "do": {"action": "rest", "degrees": [60], "hold_seconds": 1, "seconds": 2, "to_seconds": 2}})"), error).has_value(),
                  "[mp2-refused] the two the same: " << error);
}

TEST_CASE("PvP brains: target_beyond holds for whom it sees farther off than that, and for nobody else") {
    const auto beyond = [](const float distance, const bool sees, const bool has = true) {
        Mind mind(Standing("a", To("b", Is("target_beyond", R"("metres": 0.5)"))) + ", " + Standing("b"));
        mind.facts.hasTarget = has;
        mind.facts.seesTarget = sees;
        mind.facts.targetDistance = distance;
        return mind.Think() == "b";
    };
    CHECK_MESSAGE(beyond(0.51F, true), "[mb-beyond]");
    CHECK_MESSAGE(!beyond(0.5F, true), "[mb-beyond] just so far");
    CHECK_MESSAGE(!beyond(0.49F, true), "[mb-beyond] nearer");
    CHECK_MESSAGE(!beyond(3.0F, false), "[mb-beyond] it does not see it");
    CHECK_MESSAGE(!beyond(std::numeric_limits<float>::infinity(), false, false), "[mb-beyond] nobody, who is as far as can be");
}

namespace {
std::string Ring(const std::string& name = "nearby", const std::string& numbers = R"("from_metres": 5, "to_metres": 9, "least_metres": 3, "way_metres": 16)",
                 const std::string& about = "last_known") {
    return R"({"name": ")" + name + R"(", "about": ")" + about + R"(", )" + numbers + "}";
}
std::string Rings(const std::string& all) { return R"(, "places": [)" + all + "]"; }
std::string Goes(const std::string& name, const std::string& to, const std::string& leads) {
    return R"({"name": ")" + name + R"(", "do": {"action": "go", "to": ")" + to + R"("}, "to": [)" + leads + "]}";
}
std::string Picks(const std::string& name, const std::string& next, const std::string& leads) {
    return R"({"name": ")" + name + R"(", "do": {"action": "rest", "degrees": [0, -70, 70], "hold_seconds": 0.4, "seconds": 1.5, "to_seconds": 2.5, "next": ")" + next +
           R"("}, "to": [)" + leads + "]}";
}
} // namespace

TEST_CASE("PvP brains: the places it picks about another are read; a name that is none, or is taken, and a ring inside out are refused") {
    std::string error;
    const std::string stand = Standing("a"), turns = Goes("a", "nearby", To("b", Is("arrived"))) + ", " + Picks("b", "far_off", To("a", Is("rested")));
    // Without a wander: it rests at no post.
    const auto brain = ParseBrain(Patrolling(Rings(Ring() + ", " + Ring("far_off")), turns), error);
    REQUIRE_MESSAGE(brain.has_value(), error);
    CHECK_MESSAGE(brain->places.at(0) == (RingPlace{"nearby", RingCentre::LastKnown, 5.0F, 9.0F, 3.0F, 16.0F}), "[mb-read]");
    CHECK_MESSAGE((brain->states.at(0).action == BrainAction{GoTo{BrainPlace::Picked, 1.0F, 0U}}), "[mb-read]");
    CHECK_MESSAGE((brain->states.at(1).action == BrainAction{Rest{{{0.0F, -70.0F, 70.0F}, 0.4}, 1.5, 2.5, 1U}}), "[mb-read]");
    const auto refused = [](const std::string& more, const std::string& states, const std::string& why, const std::string& member) {
        CAPTURE(more);
        CAPTURE(states);
        object_fps_pvp::data::Refusal refusal;
        CHECK_FALSE_MESSAGE(ParseBrain(Patrolling(more, states), refusal).has_value(), "[mb-refused]");
        CHECK_MESSAGE(refusal.detail.find(why) != std::string::npos, "[mb-refused] expected '" << why << "', read: " << refusal.detail);
        CHECK_MESSAGE(refusal.member == member, "[mb-refused] at " << refusal.member);
    };
    refused("", turns, "state 'a': to 'nearby' is not known", "states");
    refused(Rings(Ring("nearly")), turns, "state 'a': to 'nearby' is not known", "states");
    refused(Rings(Ring()), Picks("a", "nearly", To("a", Is("rested"))), "state 'a': next 'nearly' is not known", "states");
    refused(Rings(Ring()), Picks("a", "home", To("a", Is("rested"))), "state 'a': next 'home' is not known", "states");
    refused(Rings(Ring() + ", " + Ring()), stand, "two are named 'nearby'", "places[1].name");
    for (const std::string taken : {"last_known", "home", "post"}) {
        refused(Rings(Ring() + ", " + Ring(taken)), stand, "name '" + taken + "' is of a place every brain has", "places[1].name");
    }
    const auto numbers = [&](const std::string& from, const std::string& to) {
        return Rings(Ring("nearby", R"("from_metres": )" + from + R"(, "to_metres": )" + to + R"(, "least_metres": 3, "way_metres": 16)"));
    };
    refused(numbers("9", "5"), stand, "to_metres is not over from_metres", "places[0].to_metres");
    refused(numbers("5", "5"), stand, "to_metres is not over from_metres", "places[0].to_metres");
    refused(numbers("-1", "5"), stand, "from_metres is below 0", "places[0].from_metres");
    refused(Rings(Ring("nearby", R"("from_metres": 0, "to_metres": 6, "least_metres": 2, "way_metres": 12)", "home")), stand, "about is not 'last_known'", "places[0].about");
    CHECK_MESSAGE(ParseBrain(Patrolling(numbers("0", "5"), stand), error).has_value(), "[mb-refused] all of it: " << error);
}

TEST_CASE("PvP brains: a search that goes from place to place: it looks about, turns to a shot, watches whom it suspects, and is stopped but once on its way") {
    // The five steps of the declaration's 3.1.
    const std::string there = Is("arrived"), held = Is("stuck", R"("seconds": 1)"), disturbed = To("turn", Is("hurt")) + ", " + To("watch", Is("suspects")) + ", ";
    const auto faces = [](const std::string& name, const std::string& seconds) {
        return R"({"name": ")" + name + R"(", "do": {"action": "face_target"}, "to": [)" + To("go_b", Is("in_state", R"("seconds": )" + seconds)) + "]}";
    };
    std::string error;
    auto read = ParseBrain(Patrolling(Rings(Ring()), R"({"name": "circle", "to": [)" + To("leave", Is("in_state", R"("seconds": 10, "to_seconds": 14)")) + R"(], "steps": [)" +
                                                         Picks("look", "nearby", disturbed + To("go_a", Is("rested"))) + ", " + faces("turn", "0.6") + ", " + faces("watch", "1.3") + ", " +
                                                         Goes("go_a", "nearby", disturbed + To("look", there) + ", " + To("look", held)) + ", " +
                                                         Goes("go_b", "nearby", To("look", there) + ", " + To("look", held)) + "]}, " + Standing("leave")),
                           error);
    REQUIRE_MESSAGE(read.has_value(), error);
    Mind mind(Standing("a"));
    mind.brain = std::move(*read);
    REQUIRE(mind.Think() == "look");
    const std::uint64_t came = mind.facts.tick;
    mind.facts.rested = true;
    CHECK_MESSAGE(mind.Think() == "look", "[mb-steps] a post is known, but no place is picked");
    mind.facts.rested = false;
    mind.facts.restedAndPicked = true;
    mind.facts.atLastKnown = mind.facts.atHome = mind.facts.atPost = true;
    CHECK_MESSAGE(mind.Think() == "go_a", "[mb-steps]");
    CHECK_MESSAGE(mind.Think() == "go_a", "[mb-steps] it is at every place but that");
    mind.facts.hurt = mind.facts.suspects = true;
    CHECK_MESSAGE(mind.Think() == "turn", "[mb-steps]");
    CHECK_MESSAGE(mind.Think(kSecond) == "go_b", "[mb-steps]");
    CHECK_MESSAGE(mind.Think() == "go_b", "[mb-steps] struck again it goes on");
    // Every step of the search has one keeper, which it is in from first to last.
    CHECK_MESSAGE((KeeperOf(mind.brain, *mind.standing) == 0U && CameTo(mind.brain, *mind.standing, 0) == came), "[mb-keeper]");
    CHECK_MESSAGE(!CameTo(mind.brain, *mind.standing, 1).has_value(), "[mb-keeper] not in one beside its own");
    mind.facts.atPicked = true;
    CHECK_MESSAGE(mind.Think() == "look", "[mb-steps]");
    REQUIRE(mind.Think(14 * kSecond) == "leave");
    CHECK_MESSAGE((KeeperOf(mind.brain, *mind.standing) == mind.standing->state && !CameTo(mind.brain, *mind.standing, 0).has_value()), "[mb-keeper] an outermost keeps its own");
}
