#include "object_fps_pvp/sim/Brain.hpp"

#include "data/FieldTable.hpp"
#include "data/JsonFields.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/sim/SplitMix64.hpp"
#include "sim/Records.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace object_fps_pvp::sim {

namespace Json = GYO::Engine::Json;

namespace {

// Where a condition may be asked.
enum class Asked : std::uint8_t {
    Anywhere,
    // It is about the time since the state was entered or since the last thought: an option, picked anew each time, has none.
    InTo,
    // ... and about the state's go.
    InToOfGo,
    // ... or its rest.
    InToOfRest,
};
struct ConditionForm final {
    std::string_view name;
    BrainConditionKind is;
    // The member that says its value (empty: it has none).
    std::string_view value;
    Asked asked;
    // The member that says its upTo, which may be left out (empty: it has none).
    std::string_view upTo{};
};
constexpr auto kConditions = std::to_array<ConditionForm>({
    {"sees_target", BrainConditionKind::SeesTarget, "", Asked::Anywhere},
    {"suspects", BrainConditionKind::Suspects, "", Asked::Anywhere},
    {"target_unseen", BrainConditionKind::TargetUnseen, "seconds", Asked::Anywhere},
    {"no_target", BrainConditionKind::NoTarget, "", Asked::Anywhere},
    {"target_within", BrainConditionKind::TargetWithin, "metres", Asked::Anywhere},
    {"target_beyond", BrainConditionKind::TargetBeyond, "metres", Asked::Anywhere},
    {"attack_ready", BrainConditionKind::AttackReady, "attack", Asked::Anywhere},
    {"heard", BrainConditionKind::Heard, "", Asked::InTo},
    {"hurt", BrainConditionKind::Hurt, "", Asked::InTo},
    {"arrived", BrainConditionKind::Arrived, "", Asked::InToOfGo},
    {"stuck", BrainConditionKind::Stuck, "seconds", Asked::InToOfGo},
    {"in_state", BrainConditionKind::InState, "seconds", Asked::InTo, "to_seconds"},
    {"rested", BrainConditionKind::Rested, "", Asked::InToOfRest},
    {"has", BrainConditionKind::Has, "behaviour", Asked::Anywhere},
});

template <class Value>
struct Named final {
    std::string_view name;
    Value value;
};
// Those every brain has.
constexpr auto kPlaces = std::to_array<Named<BrainPlace>>({{"last_known", BrainPlace::LastKnown}, {"home", BrainPlace::Home}, {"post", BrainPlace::Post}});
constexpr auto kMeasures =
    std::to_array<Named<BrainMeasure>>({{"target_distance", BrainMeasure::TargetDistance}, {"health_share", BrainMeasure::HealthShare}});

template <class Value, std::size_t Count>
Value OneOf(const std::array<Named<Value>, Count>& all, const Json::Value& json, const std::string_view what) {
    const std::string name = data::String(json, what);
    const auto found = std::find_if(all.begin(), all.end(), [&](const auto& one) { return one.name == name; });
    if (found == all.end()) throw std::runtime_error(std::string{what} + " '" + name + "' is not known");
    return found->value;
}

Json::ArrayView Filled(const Json::Value& json, const std::string_view what) {
    const auto list = json.AsArray();
    if (!list) throw std::runtime_error(std::string{what} + " is not an array");
    if (list.value().Size() == 0) throw std::runtime_error(std::string{what} + " is empty");
    return list.value();
}

std::size_t ReadBehaviour(const Json::Value& json, const std::string_view what) {
    const std::string name = data::String(json, what);
    const auto behaviour = BehaviourNamed(name);
    if (!behaviour) throw std::runtime_error(std::string{what} + " '" + name + "' is not known");
    return *behaviour;
}

Glance ReadLooks(const Json::ObjectView& action) {
    Glance glance;
    for (const auto one : Filled(data::Member(action, "degrees"), "degrees")) {
        glance.degrees.push_back(data::Finite(one, "degrees"));
        if (std::abs(glance.degrees.back()) > 180.0F) throw std::runtime_error("degrees has one over half a turn");
    }
    glance.holdSeconds = data::PositiveSeconds(data::Member(action, "hold_seconds"), "hold_seconds");
    return glance;
}

// One of the brain's own places as an action names it, in which of its members. Which one that is is looked up once all is
// read (BrainOf).
struct OwnPlace final {
    std::string_view member;
    std::string name;
};

GoTo ReadGo(const Json::ObjectView& action, std::optional<OwnPlace>& own) {
    const std::string to = data::String(data::Member(action, "to"), "to");
    const auto known = std::ranges::find(kPlaces, to, &Named<BrainPlace>::name);
    if (known == kPlaces.end()) own = OwnPlace{"to", to};
    return {.place = own ? BrainPlace::Picked : known->value, .speedScale = data::PositiveOr(action, "speed_scale", 1.0F)};
}

BrainAction ReadAction(const Json::Value& json, std::optional<OwnPlace>& own) {
    const auto action = data::AsObject(json, "do");
    const std::string name = data::String(data::Member(action, "action"), "action");
    if (name == "stand") {
        data::OnlyMembers(action, {"action"}, "stand");
        return Stand{};
    }
    if (name == "go") {
        data::OnlyMembers(action, {"action", "to", "speed_scale"}, "go");
        return ReadGo(action, own);
    }
    if (name == "face_target") {
        data::OnlyMembers(action, {"action"}, "face_target");
        return FaceTarget{};
    }
    if (name == "glance") {
        data::OnlyMembers(action, {"action", "degrees", "hold_seconds"}, "glance");
        return ReadLooks(action);
    }
    if (name == "rest") {
        data::OnlyMembers(action, {"action", "degrees", "hold_seconds", "seconds", "to_seconds", "next"}, "rest");
        Rest rest{.looks = ReadLooks(action), .seconds = data::PositiveSeconds(data::Member(action, "seconds"), "seconds")};
        if (data::HasMember(action, "to_seconds")) {
            rest.toSeconds = data::PositiveSeconds(data::Member(action, "to_seconds"), "to_seconds");
            if (rest.toSeconds < rest.seconds) throw std::runtime_error("to_seconds is under its seconds");
        }
        if (data::HasMember(action, "next")) {
            own = OwnPlace{"next", data::String(data::Member(action, "next"), "next")};
            rest.next = 0;
        }
        return rest;
    }
    if (name == "attack") {
        data::OnlyMembers(action, {"action", "attack"}, "attack");
        return Attack{data::String(data::Member(action, "attack"), "attack")};
    }
    throw std::runtime_error("action '" + name + "' is not known");
}

SightZone ReadZone(const Json::Value& json) {
    const auto written = data::AsObject(json, "a zone");
    data::OnlyMembers(written, {"degrees", "from_metres", "to_metres", "near_seconds", "far_seconds"}, "a zone");
    SightZone zone{.degrees = data::Positive(data::Member(written, "degrees"), "degrees"),
                   .fromMetres = data::NonNegative(data::Member(written, "from_metres"), "from_metres"),
                   .toMetres = data::Positive(data::Member(written, "to_metres"), "to_metres")};
    if (zone.degrees > 360.0F) throw std::runtime_error("a zone's degrees are over 360");
    if (!(zone.fromMetres < zone.toMetres)) throw std::runtime_error("a zone's to_metres is not over its from_metres");
    if (data::HasMember(written, "near_seconds") || data::HasMember(written, "far_seconds")) {
        zone.nearSeconds = data::PositiveSeconds(data::Member(written, "near_seconds"), "near_seconds");
        zone.farSeconds = data::PositiveSeconds(data::Member(written, "far_seconds"), "far_seconds");
    }
    return zone;
}

Sight ReadSight(const Json::Value& json) {
    const auto written = data::AsObject(json, "sight");
    data::OnlyMembers(written, {"zones", "crouch_scale", "wary_at", "forget_seconds", "lose_seconds", "turned_away_seconds"}, "sight");
    Sight sight;
    for (const auto item : Filled(data::Member(written, "zones"), "sight.zones")) sight.zones.push_back(ReadZone(item));
    if (!TakesTime(sight)) {
        // They would do nothing: who wrote them meant the zones to take time.
        data::OnlyMembers(written, {"zones"}, "a sight none of whose zones takes time");
        return sight;
    }
    sight.crouchScale = data::Positive(data::Member(written, "crouch_scale"), "sight.crouch_scale");
    if (sight.crouchScale < 1.0F) throw std::runtime_error("sight.crouch_scale is under 1");
    sight.waryAt = data::Positive(data::Member(written, "wary_at"), "sight.wary_at");
    if (sight.waryAt > 1.0F) throw std::runtime_error("sight.wary_at is over 1");
    sight.forgetSeconds = data::PositiveSeconds(data::Member(written, "forget_seconds"), "sight.forget_seconds");
    sight.loseSeconds = data::PositiveSeconds(data::Member(written, "lose_seconds"), "sight.lose_seconds");
    if (data::HasMember(written, "turned_away_seconds")) {
        sight.turnedAwaySeconds = data::PositiveSeconds(data::Member(written, "turned_away_seconds"), "sight.turned_away_seconds");
    }
    return sight;
}

// The conditions of a to (inTo) or of an option. does: what the state they are written in does (nullptr: it has others in it).
std::vector<BrainCondition> ReadConditions(const Json::Value& json, const bool inTo, const BrainAction* const does) {
    std::vector<BrainCondition> conditions;
    for (const auto item : Filled(json, "when")) {
        const auto condition = data::AsObject(item, "a condition");
        const std::string name = data::String(data::Member(condition, "is"), "is");
        const auto form = std::find_if(kConditions.begin(), kConditions.end(), [&](const ConditionForm& one) { return one.name == name; });
        if (form == kConditions.end()) throw std::runtime_error("condition '" + name + "' is not known");
        if (form->asked != Asked::Anywhere && !inTo) throw std::runtime_error("condition '" + name + "' is only asked in a to");
        if (form->asked == Asked::InToOfGo && (does == nullptr || !std::holds_alternative<GoTo>(*does))) {
            throw std::runtime_error("condition '" + name + "' is only asked of a state that goes");
        }
        if (form->asked == Asked::InToOfRest && (does == nullptr || !std::holds_alternative<Rest>(*does))) {
            throw std::runtime_error("condition '" + name + "' is only asked of a state that rests");
        }
        BrainCondition read{form->is};
        if (form->value.empty()) {
            data::OnlyMembers(condition, {"is"}, name);
        } else {
            if (form->upTo.empty()) {
                data::OnlyMembers(condition, {"is", form->value}, name);
            } else {
                data::OnlyMembers(condition, {"is", form->value, form->upTo}, name);
            }
            const auto value = data::Member(condition, form->value);
            const std::string what = name + "." + std::string{form->value};
            if (form->is == BrainConditionKind::AttackReady) {
                read.attack = data::String(value, what);
            } else if (form->is == BrainConditionKind::Has) {
                read.behaviour = ReadBehaviour(value, what);
            } else {
                read.value = data::PositiveSeconds(value, what);
            }
            if (!form->upTo.empty() && data::HasMember(condition, form->upTo)) {
                const std::string most = name + "." + std::string{form->upTo};
                read.upTo = data::PositiveSeconds(data::Member(condition, form->upTo), most);
                if (read.upTo < read.value) throw std::runtime_error(most + " is under its " + std::string{form->value});
            }
        }
        conditions.push_back(read);
    }
    return conditions;
}

// One end of a score's line: [the measure, the score].
std::pair<float, float> ReadEnd(const Json::ObjectView& line, const std::string_view key) {
    const auto end = Filled(data::Member(line, key), key);
    if (end.Size() != 2) throw std::runtime_error(std::string{key} + " is not of two numbers");
    std::array<float, 2> read{};
    std::size_t at = 0;
    for (const auto number : end) read[at++] = data::Finite(number, key);
    return {read[0], read[1]};
}

BrainScore ReadScore(const Json::Value& json) {
    BrainScore score;
    if (json.AsDouble()) {
        score.base = data::Finite(json, "score");
        return score;
    }
    const auto sum = data::AsObject(json, "score");
    data::OnlyMembers(sum, {"base", "add"}, "score");
    score.base = data::Finite(data::Member(sum, "base"), "score.base");
    for (const auto item : Filled(data::Member(sum, "add"), "score.add")) {
        const auto written = data::AsObject(item, "a line of the score");
        data::OnlyMembers(written, {"of", "from", "to"}, "a line of the score");
        BrainScoreLine line;
        line.of = OneOf(kMeasures, data::Member(written, "of"), "of");
        std::tie(line.from, line.fromScore) = ReadEnd(written, "from");
        std::tie(line.to, line.toScore) = ReadEnd(written, "to");
        if (line.from == line.to) throw std::runtime_error("a line of the score is from and to the same measure");
        score.add.push_back(line);
    }
    return score;
}

// The states it comes to from the first, by those of its tos that are open.
template <class Open>
std::vector<bool> Reached(const std::vector<BrainState>& states, const Open& open) {
    std::vector<bool> reached(states.size(), false);
    std::vector<std::uint32_t> next{0};
    while (!next.empty()) {
        const std::uint32_t at = next.back();
        next.pop_back();
        if (reached[at]) continue;
        reached[at] = true;
        const BrainState& state = states[at];
        for (const BrainTransition& to : state.to) {
            if (open(to)) next.push_back(to.state);
        }
        if (state.kind == BrainStateKind::Steps) next.push_back(state.inner.front());
        if (state.kind == BrainStateKind::Choices) next.insert(next.end(), state.inner.begin(), state.inner.end());
    }
    return reached;
}

// Whether an open to leads out of a state, or out of one it is in.
template <class Open>
bool LeadsOut(const std::vector<BrainState>& states, const std::uint32_t state, const Open& open) {
    for (std::optional<std::uint32_t> at = state; at; at = states[*at].parent) {
        if (std::ranges::any_of(states[*at].to, [&](const BrainTransition& to) { return to.state != *at && open(to); })) return true;
    }
    return false;
}

// The states, and the places of the brain's own that they name.
struct StatesRead final {
    struct Use final {
        std::uint32_t state;
        OwnPlace place;
    };
    std::vector<BrainState> all;
    std::vector<Use> uses;
};

// Reads the tree of states into its list, a state before those in it; the names its to say are looked up once all are read.
class StatesReader final {
public:
    StatesRead Read(const Json::Value& json) {
        for (const auto item : Filled(json, "states")) (void)ReadState(item, std::nullopt, false);
        for (const Leading& leading : leading_) Resolve(leading);
        const std::vector<bool> reached = Reached(states_, [](const BrainTransition&) { return true; });
        const auto unreached = std::ranges::find(reached, false);
        if (unreached != reached.end()) {
            throw std::runtime_error("state '" + states_[static_cast<std::size_t>(unreached - reached.begin())].name + "': nothing leads to it");
        }
        return {std::move(states_), std::move(uses_)};
    }

private:
    struct Leading final {
        std::uint32_t from;
        std::string name;
        std::vector<BrainCondition> when;
    };

    std::uint32_t ReadState(const Json::Value& json, const std::optional<std::uint32_t> parent, const bool option) {
        const auto object = data::AsObject(json, "a state");
        const std::string name = data::String(data::Member(object, "name"), "name");
        if (name.empty()) throw std::runtime_error("a state's name is empty");
        try {
            if (std::any_of(states_.begin(), states_.end(), [&](const BrainState& one) { return one.name == name; })) {
                throw std::runtime_error("another state has the name");
            }
            if (states_.size() == kMaxBrainStates) throw std::runtime_error("there are more than " + std::to_string(kMaxBrainStates) + " states");
            BrainState state;
            state.name = name;
            state.parent = parent;
            state.level = parent ? states_[*parent].level + 1 : 0;
            if (data::HasMember(object, "mood")) {
                state.mood = data::String(data::Member(object, "mood"), "mood");
                if (state.mood.empty()) throw std::runtime_error("its mood is empty");
            } else if (parent) {
                state.mood = states_[*parent].mood;
            }
            if (state.level == kMaxBrainLevels) throw std::runtime_error("it is deeper than " + std::to_string(kMaxBrainLevels) + " levels");
            const auto index = static_cast<std::uint32_t>(states_.size());
            states_.push_back(std::move(state));
            if (option) {
                ReadOption(object, index);
            } else {
                ReadBody(object, index);
            }
            return index;
        } catch (const std::exception& exception) {
            throw std::runtime_error("state '" + name + "': " + exception.what());
        }
    }

    void ReadDo(const Json::ObjectView& object, const std::uint32_t index) {
        std::optional<OwnPlace> own;
        states_[index].action = ReadAction(data::Member(object, "do"), own);
        if (own) uses_.push_back({index, std::move(*own)});
    }

    void ReadOption(const Json::ObjectView& object, const std::uint32_t index) {
        data::OnlyMembers(object, {"name", "mood", "score", "when", "do"}, "an option");
        ReadDo(object, index);
        states_[index].score = ReadScore(data::Member(object, "score"));
        if (data::HasMember(object, "when")) states_[index].when = ReadConditions(data::Member(object, "when"), false, nullptr);
    }

    void ReadBody(const Json::ObjectView& object, const std::uint32_t index) {
        data::OnlyMembers(object, {"name", "mood", "do", "steps", "choices", "to"}, "a state");
        const bool does = data::HasMember(object, "do"), steps = data::HasMember(object, "steps"), choices = data::HasMember(object, "choices");
        if (int{does} + int{steps} + int{choices} != 1) throw std::runtime_error("it has not one of do, steps and choices");
        if (does) ReadDo(object, index);
        if (data::HasMember(object, "to")) {
            for (const auto item : Filled(data::Member(object, "to"), "to")) {
                const auto to = data::AsObject(item, "a to");
                data::OnlyMembers(to, {"state", "when"}, "a to");
                leading_.push_back({index, data::String(data::Member(to, "state"), "state"), ReadConditions(data::Member(to, "when"), true, does ? &states_[index].action : nullptr)});
            }
        }
        if (does) return;
        states_[index].kind = steps ? BrainStateKind::Steps : BrainStateKind::Choices;
        const std::string_view member = steps ? "steps" : "choices";
        for (const auto item : Filled(data::Member(object, member), member)) {
            const std::uint32_t inner = ReadState(item, index, choices);
            states_[index].inner.push_back(inner);
        }
        const auto& inner = states_[index].inner;
        if (choices && std::none_of(inner.begin(), inner.end(), [&](const std::uint32_t one) { return states_[one].when.empty(); })) {
            throw std::runtime_error("each of its choices has a when: there may be none to pick");
        }
    }

    // A to leads to a state beside its own or beside one its own is in: what is around both stays as it is.
    void Resolve(const Leading& leading) {
        const std::string where = "state '" + states_[leading.from].name + "': its to '" + leading.name + "' ";
        const auto found = std::find_if(states_.begin(), states_.end(), [&](const BrainState& one) { return one.name == leading.name; });
        if (found == states_.end()) throw std::runtime_error(where + "is no state");
        for (std::optional<std::uint32_t> at = leading.from; at; at = states_[*at].parent) {
            if (states_[*at].parent != found->parent) continue;
            states_[leading.from].to.push_back({static_cast<std::uint32_t>(found - states_.begin()), leading.when});
            return;
        }
        throw std::runtime_error(where + "is neither beside it nor beside a state it is in");
    }

    std::vector<BrainState> states_;
    std::vector<StatesRead::Use> uses_;
    std::vector<Leading> leading_;
};

// ---- The whole brain, once its members are read

// How the refusal of members that are each right ends (DescriptionTests: no range of a field tells it).
constexpr std::string_view kNotTogether = ": they do not go together";

// The brain as its file has it.
struct BrainFields final {
    std::string id;
    double thinkSeconds = 0.0;
    std::optional<Sight> sight{};
    float hearing = 0.0F;
    std::optional<std::size_t> hearingBehaviour{};
    std::optional<BehaviourSet> behaviours{};
    std::optional<Wander> wander{};
    std::optional<std::vector<RingPlace>> places{};
    StatesRead states;
};

std::optional<std::uint32_t> PlaceNamed(const BrainFields& read, const std::string_view name) {
    if (!read.places) return std::nullopt;
    const auto found = std::ranges::find(*read.places, name, &RingPlace::name);
    if (found == read.places->end()) return std::nullopt;
    return static_cast<std::uint32_t>(found - read.places->begin());
}

std::optional<std::string> UnknownPlace(const BrainFields& read) {
    for (const auto& [state, place] : read.states.uses) {
        if (!PlaceNamed(read, place.name)) return "state '" + read.states.all[state].name + "': " + std::string(place.member) + " '" + place.name + "' is not known";
    }
    return std::nullopt;
}

Brain BrainOf(const BrainFields& read) {
    Brain brain{.id = read.id,
                .thinkSeconds = read.thinkSeconds,
                .sight = read.sight.value_or(Sight{}),
                .hearing = read.hearing,
                .hearingBehaviour = read.hearingBehaviour,
                .behaviours = read.behaviours.value_or(BehaviourSet{}),
                .wander = read.wander,
                .places = read.places.value_or(std::vector<RingPlace>{}),
                .states = read.states.all};
    for (const auto& [state, place] : read.states.uses) {
        // (One that is none is refused: UnknownPlace.)
        const std::uint32_t which = PlaceNamed(read, place.name).value_or(0);
        BrainAction& action = brain.states[state].action;
        if (auto* const goes = std::get_if<GoTo>(&action)) goes->picked = which;
        if (auto* const rests = std::get_if<Rest>(&action)) rests->next = which;
    }
    return brain;
}

BehaviourSet AskedFor(const Brain& brain) {
    BehaviourSet asked;
    if (brain.hearingBehaviour) asked.set(*brain.hearingBehaviour);
    const auto add = [&asked](const std::vector<BrainCondition>& when) {
        for (const BrainCondition& one : when) {
            if (one.is == BrainConditionKind::Has) asked.set(one.behaviour);
        }
    };
    for (const BrainState& state : brain.states) {
        add(state.when);
        for (const BrainTransition& to : state.to) add(to.when);
    }
    return asked;
}

std::string NamesOf(const BehaviourSet& some) {
    std::string names;
    for (std::size_t i = 0; i < some.size(); ++i) {
        if (some.test(i)) names += (names.empty() ? "'" : ", '") + std::string(kBehaviours[i].name) + "'";
    }
    return names.empty() ? "none" : names;
}

std::optional<std::string> OthersThanAsked(const Brain& brain) {
    const BehaviourSet asked = AskedFor(brain);
    if (asked == brain.behaviours) return std::nullopt;
    return "behaviours has " + NamesOf(brain.behaviours) + ", its states and its hearing ask for " + NamesOf(asked) + std::string(kNotTogether);
}

// Every state it comes to with some of its behaviours off, and can leave with all on, it can leave then too: else a point
// with those off has a monster that stops there for good.
std::optional<std::string> ShutIn(const Brain& brain) {
    for (std::size_t bits = 0; bits < std::size_t{1} << kBehaviours.size(); ++bits) {
        const BehaviourSet on(bits);
        if ((on & ~brain.behaviours).any()) continue;
        const bool hears = !brain.hearingBehaviour || on.test(*brain.hearingBehaviour);
        const auto open = [&](const BrainTransition& to) {
            return std::ranges::none_of(to.when, [&](const BrainCondition& one) {
                return (one.is == BrainConditionKind::Has && !on.test(one.behaviour)) || (one.is == BrainConditionKind::Heard && !hears);
            });
        };
        const std::vector<bool> reached = Reached(brain.states, open);
        for (std::uint32_t state = 0; state < brain.states.size(); ++state) {
            if (!reached[state] || LeadsOut(brain.states, state, open) || !LeadsOut(brain.states, state, [](const BrainTransition&) { return true; })) continue;
            return "state '" + brain.states[state].name + "': with " + NamesOf(brain.behaviours & ~on) + " off nothing leads out of it";
        }
    }
    return std::nullopt;
}

std::optional<std::string> PostsWithoutWander(const Brain& brain) {
    const auto posts = std::ranges::find_if(brain.states, [](const BrainState& state) {
        const GoTo* const goes = std::get_if<GoTo>(&state.action);
        const Rest* const rests = std::get_if<Rest>(&state.action);
        return (rests != nullptr && !rests->next) || (goes != nullptr && goes->place == BrainPlace::Post);
    });
    if (brain.wander || posts == brain.states.end()) return std::nullopt;
    return "state '" + posts->name + "' rests or goes to its post, and there is no wander" + std::string(kNotTogether);
}

template <class Fields>
using Table = data::FieldTable<Fields, data::NoTables>;

Table<BehaviourSet> BehavioursTable() {
    Table<BehaviourSet> table;
    for (std::size_t i = 0; i < kBehaviours.size(); ++i) {
        table.Mark(std::string(kBehaviours[i].name), {std::string(kBehaviours[i].ja), std::string(kBehaviours[i].en)}, [i](BehaviourSet& has) { has.set(i); });
    }
    return table;
}

Table<Wander> WanderTable() {
    return Table<Wander>()
        .Number("radius_metres", &Wander::radius, {"歩き回る範囲", "Radius"},
                {.range = {.min = 1.0, .max = 20.0}, .initial = 5.0, .unit = "m", .refusal = "is not from 1 to 20"})
        .Number("least_metres", &Wander::least, {"一度に歩く最短の距離", "Least way"}, {.range = {.above = 0.0}, .initial = 2.0, .unit = "m"})
        .Number("way_metres", &Wander::way, {"出現地点からの道のり", "Way from where it comes out"},
                {.range = {.max = 40.0, .above = 0.0}, .initial = 10.0, .unit = "m", .refusal = "is not over 0 and at most 40"})
        .Rule("least_metres", {"「歩き回る範囲」より小さくしてください", "Make it less than the radius"}, [](const Wander& read, const data::NoTables&) {
            return read.least < read.radius ? std::nullopt : std::optional("least_metres is not under radius_metres" + std::string(kNotTogether));
        })
        .Rule("way_metres", {"「歩き回る範囲」以上にしてください", "Make it at least the radius"}, [](const Wander& read, const data::NoTables&) {
            return read.way >= read.radius ? std::nullopt : std::optional("way_metres is under radius_metres" + std::string(kNotTogether));
        });
}

Table<RingPlace> RingPlaceTable() {
    return Table<RingPlace>()
        .Id("name", &RingPlace::name, {"名前", "Name"}, kMaxContentIdBytes, "nearby")
        .Choice("about", &RingPlace::about, {"中心", "About"}, {{"last_known", RingCentre::LastKnown, {"最後に相手がいた所", "Where it last knew you to be"}}})
        .Number("from_metres", &RingPlace::from, {"中心からの最短の距離", "At least from it"}, {.range = {.min = 0.0}, .initial = 0.0, .unit = "m", .refusal = "is below 0"})
        .Number("to_metres", &RingPlace::to, {"中心からの最長の距離", "At most from it"}, {.range = {.above = 0.0}, .initial = 6.0, .unit = "m"})
        .Number("least_metres", &RingPlace::least, {"一度に歩く最短の距離", "Least way"}, {.range = {.above = 0.0}, .initial = 2.0, .unit = "m"})
        .Number("way_metres", &RingPlace::way, {"一度に歩く最長の道のり", "Longest way"}, {.range = {.above = 0.0}, .initial = 12.0, .unit = "m"})
        .Rule("name", {"この名前は、どの行動にもある場所のものです", "Every behaviour has a place of this name already"}, [](const RingPlace& read, const data::NoTables&) {
            const bool taken = std::ranges::find(kPlaces, read.name, &Named<BrainPlace>::name) != kPlaces.end();
            return taken ? std::optional("name '" + read.name + "' is of a place every brain has") : std::nullopt;
        })
        .Rule("to_metres", {"「中心からの最短の距離」より大きくしてください", "Make it more than the least from it"}, [](const RingPlace& read, const data::NoTables&) {
            return read.from < read.to ? std::nullopt : std::optional("to_metres is not over from_metres" + std::string(kNotTogether));
        });
}

const Table<BrainFields>& BrainTable() {
    static const Table<BrainFields> table = [] {
        const auto rule = [](std::optional<std::string> (*says)(const Brain&)) { return [says](const BrainFields& read, const data::NoTables&) { return says(BrainOf(read)); }; };
        // (raw: the editor has no page of the brains yet.)
        return Table<BrainFields>()
            .Version(5)
            .Id("id", &BrainFields::id, {"ID", "Id"}, kMaxContentIdBytes)
            .Raw("think_seconds", &BrainFields::thinkSeconds, {"考える間隔", "Thinks every"},
                 [](const Json::Value& value, const std::string& at, const data::NoTables&) { return data::PositiveSeconds(value, at); })
            .Raw("sight", &BrainFields::sight, {"視覚", "Sight"}, [](const Json::Value& value, const std::string&, const data::NoTables&) { return ReadSight(value); })
            .Raw("hearing", &BrainFields::hearing, {"聴覚", "Hearing"},
                 [](const Json::Value& value, const std::string& at, const data::NoTables&) { return data::NonNegative(value, at); })
            .Raw("hearing_behaviour", &BrainFields::hearingBehaviour, {"聴覚の切り替え", "Hearing is off without"},
                 [](const Json::Value& value, const std::string& at, const data::NoTables&) { return ReadBehaviour(value, at); })
            .Group("behaviours", &BrainFields::behaviours, {"切り替えられる行動", "May be off"}, BehavioursTable())
            .Group("wander", &BrainFields::wander, {"近くを歩き回る", "Wander"}, WanderTable())
            .List("places", &BrainFields::places, {"近くの場所", "Places nearby"}, data::GroupElement<RingPlace, data::NoTables>({"場所", "Place"}, RingPlaceTable()),
                  {.min = 1, .unique = "name"})
            .Raw("states", &BrainFields::states, {"状態", "States"},
                 [](const Json::Value& value, const std::string&, const data::NoTables&) { return StatesReader{}.Read(value); })
            .Rule("behaviours", {"この行動が実際に使うものと合っていません", "These are not the ones it uses"}, rule(&OthersThanAsked))
            .Rule("states", {"「近くの場所」にない名前を使っています", "They name a place that is not one of the places nearby"},
                  [](const BrainFields& read, const data::NoTables&) { return UnknownPlace(read); })
            .Rule("states", {"オフにすると、動けなくなる状態があります", "With some of them off, it would stop for good"}, rule(&ShutIn))
            .Rule("wander", {"見回る行動には「近くを歩き回る」が必要です", "A behaviour that patrols needs this"}, rule(&PostsWithoutWander));
    }();
    return table;
}

// ---- Thinking

// Comes to a state: the first of its steps, and of theirs, is entered with it. What is around it goes on.
void Enter(const Brain& brain, BrainStanding& standing, std::uint32_t state, const std::uint64_t tick) {
    while (true) {
        const BrainState& entered = brain.states[state];
        standing.state = state;
        standing.entered[entered.level] = tick;
        if (entered.kind != BrainStateKind::Steps) break;
        state = entered.inner.front();
    }
    standing.doing.reset();
}

bool At(const BrainPlace place, const BrainFacts& facts) {
    switch (place) {
        case BrainPlace::LastKnown: return facts.atLastKnown;
        case BrainPlace::Home: return facts.atHome;
        case BrainPlace::Post: return facts.atPost;
        case BrainPlace::Picked: return facts.atPicked;
    }
    GYO_ASSERT(false && "every place is above");
    return false;
}

float MeasureOf(const BrainMeasure measure, const BrainFacts& facts) {
    switch (measure) {
        case BrainMeasure::TargetDistance: return facts.targetDistance;
        case BrainMeasure::HealthShare: return facts.healthShare;
    }
    GYO_ASSERT(false && "every measure is above");
    return 0.0F;
}

// Whether a condition written in state holds.
bool Holds(const BrainCondition& condition, const BrainState& state, const BrainStanding& standing, const BrainFacts& facts) {
    const auto passed = [&](const double seconds, const std::uint64_t tick) { return facts.tick >= tick + TicksFor(seconds, facts.stepNanos); };
    const auto passedSince = [&](const std::uint64_t tick) { return passed(condition.value, tick); };
    const std::uint64_t entered = standing.entered[state.level];
    switch (condition.is) {
        case BrainConditionKind::SeesTarget: return facts.seesTarget;
        case BrainConditionKind::Suspects: return facts.suspects;
        case BrainConditionKind::TargetUnseen: return facts.hasTarget && !facts.seesTarget && passedSince(facts.seenTick);
        case BrainConditionKind::NoTarget: return !facts.hasTarget;
        case BrainConditionKind::TargetWithin: return facts.seesTarget && static_cast<double>(facts.targetDistance) <= condition.value;
        case BrainConditionKind::TargetBeyond: return facts.seesTarget && static_cast<double>(facts.targetDistance) > condition.value;
        case BrainConditionKind::AttackReady:
            return std::find(facts.readyAttacks.begin(), facts.readyAttacks.end(), condition.attack) != facts.readyAttacks.end();
        case BrainConditionKind::Heard: return facts.heard;
        case BrainConditionKind::Hurt: return facts.hurt;
        case BrainConditionKind::Arrived: return At(std::get<GoTo>(state.action).place, facts);
        case BrainConditionKind::Stuck:
            return !At(std::get<GoTo>(state.action).place, facts) && passedSince(std::max(facts.progressTick, entered));
        case BrainConditionKind::InState: return passed(DrawnSeconds(condition.value, condition.upTo, facts.self, entered), entered);
        case BrainConditionKind::Rested: return std::get<Rest>(state.action).next ? facts.restedAndPicked : facts.rested;
        case BrainConditionKind::Has: return facts.behaviours.test(condition.behaviour);
    }
    GYO_ASSERT(false && "every kind of condition is above");
    return false;
}

bool AllHold(const std::vector<BrainCondition>& when, const BrainState& state, const BrainStanding& standing, const BrainFacts& facts) {
    return std::all_of(when.begin(), when.end(), [&](const BrainCondition& one) { return Holds(one, state, standing, facts); });
}

// The one to it takes, if any.
const BrainTransition* Taken(const Brain& brain, const BrainStanding& standing, const BrainFacts& facts) {
    std::array<const BrainState*, kMaxBrainLevels> around{};
    for (std::optional<std::uint32_t> at = standing.state; at; at = brain.states[*at].parent) around[brain.states[*at].level] = &brain.states[*at];
    for (const BrainState* state : around) {
        if (state == nullptr) break;
        for (const BrainTransition& to : state->to) {
            if (AllHold(to.when, *state, standing, facts)) return &to;
        }
    }
    return nullptr;
}

float ScoreOf(const BrainScore& score, const BrainFacts& facts) {
    float sum = score.base;
    for (const BrainScoreLine& line : score.add) {
        const float along = std::clamp((MeasureOf(line.of, facts) - line.from) / (line.to - line.from), 0.0F, 1.0F);
        sum += line.fromScore + (line.toScore - line.fromScore) * along;
    }
    return sum;
}

std::uint32_t Pick(const Brain& brain, const BrainState& choices, const BrainStanding& standing, const BrainFacts& facts) {
    std::optional<std::uint32_t> best;
    float most = 0.0F;
    for (const std::uint32_t option : choices.inner) {
        const BrainState& one = brain.states[option];
        if (!AllHold(one.when, one, standing, facts)) continue;
        const float score = ScoreOf(one.score, facts);
        if (best && !(score > most)) continue;
        best = option;
        most = score;
    }
    GYO_ASSERT(best && "one of the choices has no when (ParseBrain)");
    return *best;
}

} // namespace

bool Moves(const Brain& brain) noexcept {
    return std::any_of(brain.states.begin(), brain.states.end(), [](const BrainState& state) {
        return state.kind == BrainStateKind::Do && !std::holds_alternative<Stand>(state.action) && !std::holds_alternative<Attack>(state.action);
    });
}

std::vector<std::string> AttacksOf(const Brain& brain) {
    std::vector<std::string> names;
    const auto asked = [&names](const std::vector<BrainCondition>& when) {
        for (const BrainCondition& condition : when) {
            if (condition.is == BrainConditionKind::AttackReady) names.push_back(condition.attack);
        }
    };
    for (const BrainState& state : brain.states) {
        if (const Attack* attack = std::get_if<Attack>(&state.action)) names.push_back(attack->name);
        asked(state.when);
        for (const BrainTransition& to : state.to) asked(to.when);
    }
    return names;
}

std::vector<std::string> MoodsOf(const Brain& brain) {
    std::vector<std::string> names;
    for (const BrainState& state : brain.states) {
        if (!state.mood.empty()) names.push_back(state.mood);
    }
    return names;
}

float HearingOf(const Brain& brain, const BehaviourSet& on) noexcept {
    return !brain.hearingBehaviour || on.test(*brain.hearingBehaviour) ? brain.hearing : 0.0F;
}

std::string_view FirstMood(const Brain& brain) noexcept {
    const BrainState* state = &brain.states.front();
    // (Which of its choices it takes is not known before it thinks.)
    while (state->kind == BrainStateKind::Steps) state = &brain.states[state->inner.front()];
    return state->mood;
}

data::ContentList BrainFiles() { return {"brains", {"行動", "Behaviours"}, data::ListedFiles{"brains/brains.json", "brains"}}; }

data::RecordNote BrainRecord() { return {.files = BrainFiles(), .page = false, .id = "id", .fields = BrainTable().Notes()}; }

std::optional<Brain> ParseBrain(const std::string_view text, data::Refusal& refusal) {
    return data::ReadOrRefuse(refusal, [&] {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the brain");
        if (data::HasMember(json, "id")) {
            // (In words of its own, before the table's.)
            const std::string id = data::String(data::Member(json, "id"), "id");
            if (id.empty() || id.size() > kMaxContentIdBytes) {
                throw data::FieldRefused("id", "id is not of 1 to " + std::to_string(kMaxContentIdBytes) + " bytes");
            }
        }
        return BrainOf(BrainTable().Read(json, {}, "the brain"));
    });
}

std::optional<Brain> ParseBrain(const std::string_view text, std::string& error) {
    data::Refusal refusal;
    auto brain = ParseBrain(text, refusal);
    error = std::move(refusal.detail);
    return brain;
}

std::uint32_t KeeperOf(const Brain& brain, const BrainStanding& standing) {
    const std::uint32_t doing = standing.doing.value_or(standing.state);
    return brain.states[doing].parent.value_or(doing);
}

std::optional<std::uint64_t> CameTo(const Brain& brain, const BrainStanding& standing, const std::uint32_t state) {
    for (std::optional<std::uint32_t> at = standing.state; at; at = brain.states[*at].parent) {
        if (*at == state) return standing.entered[brain.states[state].level];
    }
    return std::nullopt;
}

double DrawnSeconds(const double least, const double most, const std::uint64_t self, const std::uint64_t tick) noexcept {
    if (most <= least) return least;
    return least + (most - least) * ShareOf(MixBits(MixBits(self) + tick));
}

BrainDecision Decide(const Brain& brain, const std::optional<BrainStanding>& standing, const BrainFacts& facts) {
    BrainDecision decision;
    BrainStanding& next = decision.standing;
    if (standing) {
        next = *standing;
    } else {
        Enter(brain, next, 0, facts.tick);
    }
    // Also in its first thought: what it heard before that is told but once.
    if (const BrainTransition* taken = Taken(brain, next, facts)) Enter(brain, next, taken->state, facts.tick);
    const BrainState& state = brain.states[next.state];
    const std::uint32_t doing = state.kind == BrainStateKind::Choices ? Pick(brain, state, next, facts) : next.state;
    decision.begins = next.doing != doing;
    next.doing = doing;
    decision.action = brain.states[doing].action;
    decision.mood = brain.states[doing].mood;
    return decision;
}

} // namespace object_fps_pvp::sim
