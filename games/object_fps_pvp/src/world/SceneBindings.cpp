#include "world/SceneBindings.hpp"

#include "data/FieldTable.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace object_fps_pvp::world {

namespace Json = GYO::Engine::Json;

namespace {

constexpr std::size_t kMaxActionBytes = 32;

const data::FieldTable<WrittenAct, data::NoTables>& ActTable() {
    static const auto table = data::FieldTable<WrittenAct, data::NoTables>()
                                  .Integer("target", &WrittenAct::target, {"対象", "Target"}, 1, {.min = 1, .max = kMaxSceneObjectId},
                                           "target is not 1 to " + std::to_string(kMaxSceneObjectId))
                                  .Id("action", &WrittenAct::action, {"動作", "Action"}, kMaxActionBytes);
    return table;
}

struct WrittenState final {
    std::uint32_t of = 0;
};

const data::FieldTable<WrittenState, data::NoTables>& StateTable() {
    static const auto table = data::FieldTable<WrittenState, data::NoTables>()
                                  .Integer("of", &WrittenState::of, {"つなぎ先", "Object"}, 1, {.min = 1, .max = kMaxSceneObjectId},
                                           "of is not 1 to " + std::to_string(kMaxSceneObjectId));
    return table;
}

// By its name, its place in a kind's list.
template <typename Named>
std::optional<std::uint32_t> PlaceOf(const std::vector<Named>& list, const std::string_view name) {
    const auto found = std::ranges::find(list, name, &Named::name);
    if (found == list.end()) return std::nullopt;
    return static_cast<std::uint32_t>(found - list.begin());
}

std::optional<std::uint32_t> EventOf(const SceneKind& kind, const std::string_view name) {
    if (name == UsedEvent().name) return kind.usable ? std::optional(kUsedEvent) : std::nullopt;
    const std::optional<std::uint32_t> place = PlaceOf(kind.events, name);
    return place ? std::optional(kUsedEvent + 1 + *place) : std::nullopt;
}

const SceneKind& KindNamed(const std::vector<SceneKind>& kinds, const std::string& name) {
    const auto found = std::ranges::find(kinds, name, &SceneKind::name);
    GYO_ASSERT(found != kinds.end() && "an object is read by its kind");
    return *found;
}

struct Joined final {
    BoundAct act;
    bool needsUser = false;
};
// member: behind the act's place.
struct Wrong final {
    std::string member;
    std::string what;
    Words message;
};

std::string NoObject(const std::uint32_t id) { return "no object " + std::to_string(id); }
const Words kNoObject{"つなぎ先のオブジェクトがありません", "The object it is connected to is not there"};

// The object whose state it has: its own, unless it says another's.
std::uint32_t StateOf(const SceneObject& object) { return object.stateOf.value_or(object.id); }

// used: the act follows from its thing (from) being used.
std::variant<Joined, Wrong> Join(const SceneContent& scene, const std::vector<SceneKind>& kinds, const SceneObject& from, const WrittenAct& written,
                                 const bool used) {
    const auto target = std::ranges::find(scene.objects, written.target, &SceneObject::id);
    if (target == scene.objects.end()) return Wrong{"target", NoObject(written.target), kNoObject};
    const SceneKind& kind = KindNamed(kinds, target->kind);
    const std::optional<std::uint32_t> action = PlaceOf(kind.actions, written.action);
    if (!action) {
        return Wrong{"action", "'" + kind.name + "' has no action '" + written.action + "'",
                     {"つなぎ先にその動作はありません", "The object it is connected to does not do that"}};
    }
    const bool needsUser = kind.actions[*action].usedOnly;
    if (needsUser && !used) {
        return Wrong{"action", "'" + written.action + "' needs someone who uses it",
                     {"この動作は「使われた」にだけつなげます", "That can only follow from being used"}};
    }
    // Left from before the two had one state: a hand at a door that cannot turn is no request, so the switch would not turn
    // either, and an event of a step ago would undo what is pressed now.
    if (kind.onOff && *action < kOnOffActions && target->id != from.id && StateOf(*target) == StateOf(from)) {
        return Wrong{"target", "object " + std::to_string(target->id) + " has the same state already",
                     {"状態がもうつながっているので、この線はいりません", "They have the same state already: this connection is not needed"}};
    }
    return Joined{BoundAct{SceneEntity(target->id), *action}, needsUser};
}

SceneFault FaultAt(const std::size_t object, const std::string& member, const std::string& what, const Words& message) {
    return SceneFault{.object = object, .what = member + ": " + what, .member = member, .message = message};
}

} // namespace

WrittenBindings ReadBindings(const Json::Value& on, const SceneKind& kind) {
    WrittenBindings written;
    data::RefusingAt("on", [&] {
        for (const auto member : data::AsObject(on, "on")) {
            const std::string name(member.key);
            const std::string at = "on." + name;
            data::RefusingAt(at, [&] {
                if (!EventOf(kind, name)) throw std::runtime_error(at + ": '" + kind.name + "' has no event '" + name + "'");
                std::vector<WrittenAct>& acts = written[name];
                data::ReadListField({}, member.value, at, [&](const Json::Value& each, const std::string& eachAt) {
                    acts.push_back(ActTable().Read(data::AsObject(each, eachAt), {}, eachAt, eachAt + "."));
                });
            });
        }
    });
    return written;
}

std::uint32_t ReadStateOf(const Json::Value& state, const SceneKind& kind) {
    std::uint32_t of = 0;
    data::RefusingAt("state", [&] {
        if (!kind.onOff) throw std::runtime_error("state: '" + kind.name + "' is not on or off");
        of = StateTable().Read(data::AsObject(state, "state"), {}, "state", "state.").of;
    });
    return of;
}

std::optional<SceneFault> LinkStates(SceneContent& scene, const std::vector<SceneKind>& kinds) {
    for (std::size_t at = 0; at < scene.objects.size(); ++at) {
        SceneObject& object = scene.objects[at];
        object.onOff.reset();
        if (!KindNamed(kinds, object.kind).onOff) continue;
        if (!object.stateOf) {
            object.onOff = OnOffStart{.on = object.data.startsOn.value_or(false)};
            continue;
        }
        const std::uint32_t id = *object.stateOf;
        if (id == object.id) return FaultAt(at, "state.of", "it is the object itself", {"自分自身にはつなげません", "An object cannot have its own state"});
        const auto other = std::ranges::find(scene.objects, id, &SceneObject::id);
        if (other == scene.objects.end()) return FaultAt(at, "state.of", NoObject(id), kNoObject);
        if (!KindNamed(kinds, other->kind).onOff) {
            return FaultAt(at, "state.of", "'" + other->kind + "' is not on or off",
                           {"つなぎ先にはオンとオフがありません", "The object it is connected to is not on or off"});
        }
        if (other->stateOf) {
            const std::string its = std::to_string(*other->stateOf);
            return FaultAt(at, "state.of", "object " + std::to_string(id) + " has object " + its + "'s state: name " + its,
                           {"つなぎ先も別のオブジェクトにつながっています。その先に直接つないでください",
                            "The object it is connected to has another's state: connect it to that one"});
        }
        const bool on = other->data.startsOn.value_or(false);
        if (object.data.startsOn.value_or(on) != on) {
            const auto starts = [](const bool is) { return std::string("starts ") + (is ? "on" : "off"); };
            return FaultAt(at, "state", starts(!on) + ", object " + std::to_string(id) + " " + starts(on),
                           {"最初の状態がつなぎ先と違います", "It does not start as the object it is connected to does"});
        }
        object.onOff = OnOffStart{.on = on, .follows = SceneEntity(id)};
    }
    return std::nullopt;
}

std::optional<SceneFault> LinkBindings(SceneContent& scene, const std::vector<SceneKind>& kinds) {
    for (std::size_t at = 0; at < scene.objects.size(); ++at) {
        SceneObject& object = scene.objects[at];
        object.bindings = {};
        for (const auto& [name, written] : object.on) {
            const std::optional<std::uint32_t> event = EventOf(KindNamed(kinds, object.kind), name);
            GYO_ASSERT(event && "ReadBindings refuses an event the kind does not have");
            std::vector<BoundAct>& acts = object.bindings.events.emplace_back(EventActs{.event = *event, .acts = {}}).acts;
            bool taken = false;
            for (std::size_t i = 0; i < written.size(); ++i) {
                const auto joined = Join(scene, kinds, object, written[i], *event == kUsedEvent);
                if (const Wrong* wrong = std::get_if<Wrong>(&joined)) {
                    return FaultAt(at, "on." + name + "[" + std::to_string(i) + "]." + wrong->member, wrong->what, wrong->message);
                }
                const Joined& one = std::get<Joined>(joined);
                // Each of them opens a page or ends the round: one press of the key can say only one.
                if (one.needsUser && std::exchange(taken, true)) {
                    return FaultAt(at, "on." + name, "only one action may need someone",
                                 {"使う人が必要な動作は一つだけです", "Only one action may need someone who uses it"});
                }
                acts.push_back(one.act);
            }
        }
        // They were read in their names' order.
        std::ranges::sort(object.bindings.events, {}, &EventActs::event);
    }
    return std::nullopt;
}

} // namespace object_fps_pvp::world
