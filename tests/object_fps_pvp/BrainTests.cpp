// How a monster decides (sim/Brain.hpp; monster-brain declaration 10.1: B6's brains and B7): what a brain's file may not
// say, and what Decide does with one, without a World. The brains are the tests' own but the shipped one.
#include <doctest/doctest.h>

#include "object_fps_pvp/sim/Brain.hpp"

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

std::string BrainText(const std::string& states, const std::string& more = R"("think_seconds": 0.1, "sight": {"metres": 8, "degrees": 120}, "hearing": 1)") {
    return R"({"version": 2, "id": "b", )" + more + R"(, "states": [)" + states + "]}";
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

TEST_CASE("PvP brains: the shipped stalker reads: calm, a search of two steps, a hunt that picks") {
    std::string error;
    const auto brain = ParseBrain(FileText("brains/stalker.json"), error);
    REQUIRE_MESSAGE(brain.has_value(), error);
    CHECK(brain->id == "stalker");
    CHECK(brain->thinkSeconds == 0.1);
    CHECK(brain->sightMetres == 8.0F);
    CHECK(brain->sightDegrees == 120.0F);
    CHECK(brain->hearing == 1.0F);
    std::vector<std::string> names;
    for (const BrainState& state : brain->states) names.push_back(state.name);
    REQUIRE(names == (std::vector<std::string>{"calm", "search", "walk", "look", "hunt", "slam", "face", "chase"}));
    const BrainState &calm = brain->states[0], &search = brain->states[1], &walk = brain->states[2], &look = brain->states[3], &hunt = brain->states[4],
                     &slam = brain->states[5], &face = brain->states[6], &chase = brain->states[7];
    CHECK_MESSAGE(calm.action == BrainAction{GoTo{BrainPlace::Home}}, "[mm-read]");
    CHECK_MESSAGE(calm.to.front() == (BrainTransition{4, {{BrainConditionKind::SeesTarget, 0.0}}}), "[mm-read]");
    CHECK_MESSAGE((search.kind == BrainStateKind::Steps && search.inner == std::vector<std::uint32_t>{2, 3}), "[mm-read] its steps");
    CHECK_MESSAGE((walk.level == 1U && walk.parent == std::optional<std::uint32_t>{1}), "[mm-read] where a step is");
    CHECK_MESSAGE(walk.to.at(1) == (BrainTransition{3, {{BrainConditionKind::Stuck, 1.0}}}), "[mm-read] a value");
    CHECK_MESSAGE(look.action == BrainAction{LookAround{1.0F}}, "[mm-read]");
    CHECK_MESSAGE((hunt.kind == BrainStateKind::Choices && hunt.inner == std::vector<std::uint32_t>{5, 6, 7}), "[mm-read] its choices");
    CHECK_MESSAGE(slam.action == BrainAction{Attack{"slam"}}, "[ms-brain-read]");
    CHECK_MESSAGE(slam.when.back() == (BrainCondition{BrainConditionKind::AttackReady, 0.0, "slam"}), "[ms-brain-read]");
    CHECK_MESSAGE((face.score == BrainScore{2.0F, {}} && face.when.size() == 1U), "[mm-read]");
    CHECK_MESSAGE((chase.action == BrainAction{GoTo{BrainPlace::LastKnown}} && chase.when.empty()), "[mm-read]");
    CHECK_MESSAGE((calm.mood == "calm" && search.mood == "search" && hunt.mood == "hunt"), "[mv-shipped-moods]");
    CHECK_MESSAGE((walk.mood == "search" && look.mood == "search" && slam.mood == "hunt" && chase.mood == "hunt"), "[mv-shipped-moods] what is in them");
    CHECK_MESSAGE(Moves(*brain), "[mm-moves]");
    CHECK_MESSAGE(!Moves(Read(Standing("a"))), "[mm-moves] one that only stands");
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
    const std::string sight = R"("sight": {"metres": 8, "degrees": 120})", think = R"("think_seconds": 0.1)", hearing = R"("hearing": 1)";
    refused(R"({"version": 1})", "unsupported version");
    refused(R"({"version": 3})", "unsupported version");
    refused(R"({"version": 2, "id": "b", "mood": "calm"})", "the brain takes no 'mood'");
    refused(R"({"version": 2, "id": "", )" + think + ", " + sight + ", " + hearing + R"(, "states": [)" + Standing("a") + "]}", "id is not of 1 to 64 bytes");
    refused(R"({"version": 2, "id": ")" + std::string(65, 'b') + R"("})", "id is not of 1 to 64 bytes");
    refused(BrainText(Standing("a"), sight + ", " + hearing), "missing member think_seconds");
    refused(BrainText(Standing("a"), R"("think_seconds": 0, )" + sight + ", " + hearing), "think_seconds is not a finite positive number");
    refused(BrainText(Standing("a"), think + ", " + hearing), "missing member sight");
    refused(BrainText(Standing("a"), think + R"(, "sight": {"metres": 0, "degrees": 120}, )" + hearing), "sight.metres");
    refused(BrainText(Standing("a"), think + R"(, "sight": {"metres": 8, "degrees": -1}, )" + hearing), "sight.degrees");
    refused(BrainText(Standing("a"), think + R"(, "sight": {"metres": 8, "degrees": 120, "up": 1}, )" + hearing), "sight takes no 'up'");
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
    action(R"({"action": "look_around"})", "missing member turns");
    action(R"({"action": "look_around", "turns": 0})", "turns is not a finite positive number");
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
