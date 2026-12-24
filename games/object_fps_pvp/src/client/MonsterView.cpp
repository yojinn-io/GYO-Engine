#include "client/MonsterView.hpp"

#include "client/SystemMounts.hpp"

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <type_traits>

namespace object_fps_pvp::client {

MonsterSample Blend(const MonsterSample& a, const MonsterSample& b, const double fraction) {
    MonsterSample out = a;
    // A monster has one life: the next one of its point is another entity.
    const present::RemotePose blended = present::BlendPose({.feet = a.body.feet, .yaw = a.body.yaw}, {.feet = b.body.feet, .yaw = b.body.yaw}, fraction);
    out.body.feet = blended.feet;
    out.body.yaw = blended.yaw;
    return out;
}

std::vector<MonsterSnapshot> MonstersOf(K::World& world) {
    std::vector<MonsterSnapshot> monsters;
    for (const K::EntityId id : world.Keys<PW::MonsterBody>()) {
        const PW::CharacterKindId* kind = world.Get<PW::CharacterKindId>(id);
        const PW::MonsterHealth* health = world.Get<PW::MonsterHealth>(id);
        if (kind == nullptr || health == nullptr) continue;
        monsters.push_back(MonsterSnapshot{id, *kind, *world.Get<PW::MonsterBody>(id), *health});
    }
    std::sort(monsters.begin(), monsters.end(), [](const MonsterSnapshot& a, const MonsterSnapshot& b) { return a.id < b.id; });
    return monsters;
}

void ApplyMonsters(K::World& world, const WorldSnapshot& snapshot) {
    RemoteView& remote = *world.ResourceMut<RemoteView>();
    // A World that is the authority itself (Solo) confirms nothing: its picture is of its own tick.
    const std::uint64_t at = snapshot.view.latestConfirmed.value_or(snapshot.view.tick);
    std::set<K::EntityId> pictured;
    for (const MonsterSnapshot& monster : snapshot.monsters) {
        pictured.insert(monster.id);
        // Its kind never changes.
        if (world.Get<PW::CharacterKindId>(monster.id) == nullptr) world.Insert(monster.id, monster.kind);
        RemoteHistory<MonsterSample>& history = remote.monsters[monster.id];
        history.goneAt.reset();
        if (history.samples.empty() || history.samples.back().tick < at) {
            history.samples.push_back(MonsterSample{at, monster.body, monster.health});
        }
    }
    for (auto& [id, history] : remote.monsters) {
        if (!pictured.contains(id) && !history.goneAt) history.goneAt = at;
    }
}

std::vector<character::HitShape> MonsterShapes(const character::CharacterDefinition& kind, const PW::MonsterBody& body) {
    return character::PlaceHitShapes(kind.hitShapes, nullptr, body.feet, body.yaw);
}

namespace {

// Frame World: every monster's copy is its history at the timeline's tick.
K::SystemResult InterpolateMonsters(K::ResMut<RemoteView> remote, K::Query<K::Write<PW::MonsterBody>> bodies,
                                    K::Query<K::Write<PW::MonsterHealth>> healths,
                                    K::CommandsFor<K::Inserts<PW::MonsterBody, PW::MonsterHealth>, K::Removes<>> commands, K::Despawn despawn) {
    RemoteView& view = remote.Get();
    // Written only when changed: the Systems that read them see what changed as it changes.
    const auto write = [&commands](const K::EntityId id, auto& query, const auto& value) {
        using T = std::remove_cvref_t<decltype(value)>;
        auto now = query.template GetMut<T>(id);
        if (!now) {
            commands.Insert(id, value);
        } else if (!(now.Read() == value)) {
            now.Get() = value;
        }
    };
    for (auto it = view.monsters.begin(); it != view.monsters.end();) {
        if (Gone(it->second, view.timeline)) {
            despawn.Entity(it->first);
            it = view.monsters.erase(it);
            continue;
        }
        const MonsterSample shown = ShownNow(it->second, view.timeline);
        write(it->first, bodies, shown.body);
        write(it->first, healths, shown.health);
        ++it;
    }
    return {};
}

} // namespace

void RegisterMonsterViewTypes(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    // The Sim World's monsters, as copies (the same names: one game, two Worlds).
    r.Component<PW::MonsterBody>({.name = "MonsterBody"});
    r.Component<PW::MonsterHealth>({.name = "MonsterHealth"});
}

void BuildMonsterView(O::WorldSetup& setup) {
    setup.Registrar().AddSystem<&InterpolateMonsters>(
        InFrame("object_fps_pvp.InterpolateMonsters", O::DefaultSchedules::preUpdate, {InterpolateRemotesSystem{}}));
}

} // namespace object_fps_pvp::client
