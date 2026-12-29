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

// used: the act follows from its thing being used.
std::variant<Joined, Wrong> Join(const SceneContent& scene, const std::vector<SceneKind>& kinds, const WrittenAct& written, const bool used) {
    const auto target = std::ranges::find(scene.objects, written.target, &SceneObject::id);
    if (target == scene.objects.end()) {
        return Wrong{"target", "no object " + std::to_string(written.target),
                     {"つなぎ先のオブジェクトがありません", "The object it is connected to is not there"}};
    }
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
    return Joined{BoundAct{SceneEntity(target->id), *action}, needsUser};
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

std::optional<SceneFault> LinkBindings(SceneContent& scene, const std::vector<SceneKind>& kinds) {
    for (std::size_t at = 0; at < scene.objects.size(); ++at) {
        SceneObject& object = scene.objects[at];
        const auto fault = [at](const std::string& member, const std::string& what, const Words& message) {
            return SceneFault{.object = at, .what = member + ": " + what, .member = member, .message = message};
        };
        object.bindings = {};
        for (const auto& [name, written] : object.on) {
            const std::optional<std::uint32_t> event = EventOf(KindNamed(kinds, object.kind), name);
            GYO_ASSERT(event && "ReadBindings refuses an event the kind does not have");
            std::vector<BoundAct>& acts = object.bindings.events.emplace_back(EventActs{.event = *event, .acts = {}}).acts;
            bool taken = false;
            for (std::size_t i = 0; i < written.size(); ++i) {
                const auto joined = Join(scene, kinds, written[i], *event == kUsedEvent);
                if (const Wrong* wrong = std::get_if<Wrong>(&joined)) {
                    return fault("on." + name + "[" + std::to_string(i) + "]." + wrong->member, wrong->what, wrong->message);
                }
                const Joined& one = std::get<Joined>(joined);
                // Each of them opens a page or ends the round: one press of the key can say only one.
                if (one.needsUser && std::exchange(taken, true)) {
                    return fault("on." + name, "only one action may need someone",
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
