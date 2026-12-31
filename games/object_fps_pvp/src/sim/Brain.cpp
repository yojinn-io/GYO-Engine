#include "object_fps_pvp/sim/Brain.hpp"

#include "data/JsonFields.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/sim/SplitMix64.hpp"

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
    {"attack_ready", BrainConditionKind::AttackReady, "attack", Asked::Anywhere},
    {"heard", BrainConditionKind::Heard, "", Asked::InTo},
    {"hurt", BrainConditionKind::Hurt, "", Asked::InTo},
    {"arrived", BrainConditionKind::Arrived, "", Asked::InToOfGo},
    {"stuck", BrainConditionKind::Stuck, "seconds", Asked::InToOfGo},
    {"in_state", BrainConditionKind::InState, "seconds", Asked::InTo, "to_seconds"},
});

template <class Value>
struct Named final {
    std::string_view name;
    Value value;
};
constexpr auto kPlaces = std::to_array<Named<BrainPlace>>({{"last_known", BrainPlace::LastKnown}, {"home", BrainPlace::Home}});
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

BrainAction ReadAction(const Json::Value& json) {
    const auto action = data::AsObject(json, "do");
    const std::string name = data::String(data::Member(action, "action"), "action");
    if (name == "stand") {
        data::OnlyMembers(action, {"action"}, "stand");
        return Stand{};
    }
    if (name == "go") {
        data::OnlyMembers(action, {"action", "to", "speed_scale"}, "go");
        return GoTo{OneOf(kPlaces, data::Member(action, "to"), "to"), data::PositiveOr(action, "speed_scale", 1.0F)};
    }
    if (name == "face_target") {
        data::OnlyMembers(action, {"action"}, "face_target");
        return FaceTarget{};
    }
    if (name == "glance") {
        data::OnlyMembers(action, {"action", "degrees", "hold_seconds"}, "glance");
        Glance glance;
        for (const auto one : Filled(data::Member(action, "degrees"), "degrees")) {
            glance.degrees.push_back(data::Finite(one, "degrees"));
            if (std::abs(glance.degrees.back()) > 180.0F) throw std::runtime_error("degrees has one over half a turn");
        }
        glance.holdSeconds = data::PositiveSeconds(data::Member(action, "hold_seconds"), "hold_seconds");
        return glance;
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
    data::OnlyMembers(written, {"zones", "crouch_scale", "wary_at", "forget_seconds", "lose_seconds"}, "sight");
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
    return sight;
}

// The conditions of a to (inTo) or of an option. goes: whether the state they are written in goes somewhere.
std::vector<BrainCondition> ReadConditions(const Json::Value& json, const bool inTo, const bool goes) {
    std::vector<BrainCondition> conditions;
    for (const auto item : Filled(json, "when")) {
        const auto condition = data::AsObject(item, "a condition");
        const std::string name = data::String(data::Member(condition, "is"), "is");
        const auto form = std::find_if(kConditions.begin(), kConditions.end(), [&](const ConditionForm& one) { return one.name == name; });
        if (form == kConditions.end()) throw std::runtime_error("condition '" + name + "' is not known");
        if (form->asked != Asked::Anywhere && !inTo) throw std::runtime_error("condition '" + name + "' is only asked in a to");
        if (form->asked == Asked::InToOfGo && !goes) throw std::runtime_error("condition '" + name + "' is only asked of a state that goes");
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

// Reads the tree of states into its list, a state before those in it; the names its to say are looked up once all are read.
class StatesReader final {
public:
    std::vector<BrainState> Read(const Json::Value& json) {
        for (const auto item : Filled(json, "states")) (void)ReadState(item, std::nullopt, false);
        for (const Leading& leading : leading_) Resolve(leading);
        FindUnreached();
        return std::move(states_);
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

    void ReadOption(const Json::ObjectView& object, const std::uint32_t index) {
        data::OnlyMembers(object, {"name", "mood", "score", "when", "do"}, "an option");
        states_[index].action = ReadAction(data::Member(object, "do"));
        states_[index].score = ReadScore(data::Member(object, "score"));
        if (data::HasMember(object, "when")) states_[index].when = ReadConditions(data::Member(object, "when"), false, false);
    }

    void ReadBody(const Json::ObjectView& object, const std::uint32_t index) {
        data::OnlyMembers(object, {"name", "mood", "do", "steps", "choices", "to"}, "a state");
        const bool does = data::HasMember(object, "do"), steps = data::HasMember(object, "steps"), choices = data::HasMember(object, "choices");
        if (int{does} + int{steps} + int{choices} != 1) throw std::runtime_error("it has not one of do, steps and choices");
        if (does) states_[index].action = ReadAction(data::Member(object, "do"));
        if (data::HasMember(object, "to")) {
            const bool goes = does && std::holds_alternative<GoTo>(states_[index].action);
            for (const auto item : Filled(data::Member(object, "to"), "to")) {
                const auto to = data::AsObject(item, "a to");
                data::OnlyMembers(to, {"state", "when"}, "a to");
                leading_.push_back({index, data::String(data::Member(to, "state"), "state"), ReadConditions(data::Member(to, "when"), true, goes)});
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

    void FindUnreached() const {
        std::vector<bool> reached(states_.size(), false);
        std::vector<std::uint32_t> open{0};
        while (!open.empty()) {
            const std::uint32_t at = open.back();
            open.pop_back();
            if (reached[at]) continue;
            reached[at] = true;
            const BrainState& state = states_[at];
            for (const BrainTransition& to : state.to) open.push_back(to.state);
            if (state.kind == BrainStateKind::Steps) open.push_back(state.inner.front());
            if (state.kind == BrainStateKind::Choices) open.insert(open.end(), state.inner.begin(), state.inner.end());
        }
        const auto unreached = std::find(reached.begin(), reached.end(), false);
        if (unreached == reached.end()) return;
        throw std::runtime_error("state '" + states_[static_cast<std::size_t>(unreached - reached.begin())].name + "': nothing leads to it");
    }

    std::vector<BrainState> states_;
    std::vector<Leading> leading_;
};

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

// How long after it was entered at entered a state has been in for in_state. Drawn from whose brain it is and from the step, not
// by a generator: nothing is to be kept, and the same Match draws the same.
double SecondsIn(const BrainCondition& condition, const std::uint64_t entered, const BrainFacts& facts) {
    if (condition.upTo <= condition.value) return condition.value;
    const double share = static_cast<double>(MixBits(MixBits(facts.self) + entered) >> 11U) * 0x1.0p-53;
    return condition.value + (condition.upTo - condition.value) * share;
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
        case BrainConditionKind::AttackReady:
            return std::find(facts.readyAttacks.begin(), facts.readyAttacks.end(), condition.attack) != facts.readyAttacks.end();
        case BrainConditionKind::Heard: return facts.heard;
        case BrainConditionKind::Hurt: return facts.hurt;
        case BrainConditionKind::Arrived: return At(std::get<GoTo>(state.action).place, facts);
        case BrainConditionKind::Stuck:
            return !At(std::get<GoTo>(state.action).place, facts) && passedSince(std::max(facts.progressTick, entered));
        case BrainConditionKind::InState: return passed(SecondsIn(condition, entered, facts), entered);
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

std::string_view FirstMood(const Brain& brain) noexcept {
    const BrainState* state = &brain.states.front();
    // (Which of its choices it takes is not known before it thinks.)
    while (state->kind == BrainStateKind::Steps) state = &brain.states[state->inner.front()];
    return state->mood;
}

std::optional<Brain> ParseBrain(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the brain");
        data::OnlyMembers(json, {"version", "id", "think_seconds", "sight", "hearing", "states"}, "the brain");
        if (data::Integer(data::Member(json, "version"), "version") != 3) throw std::runtime_error("unsupported version");
        Brain brain;
        brain.id = data::String(data::Member(json, "id"), "id");
        if (brain.id.empty() || brain.id.size() > kMaxContentIdBytes) {
            throw std::runtime_error("id is not of 1 to " + std::to_string(kMaxContentIdBytes) + " bytes");
        }
        brain.thinkSeconds = data::PositiveSeconds(data::Member(json, "think_seconds"), "think_seconds");
        if (data::HasMember(json, "sight")) brain.sight = ReadSight(data::Member(json, "sight"));
        brain.hearing = data::NonNegative(data::Member(json, "hearing"), "hearing");
        brain.states = StatesReader{}.Read(data::Member(json, "states"));
        return brain;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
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
