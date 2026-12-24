#include "client/MonsterView.hpp"

#include "client/BoxModel.hpp"
#include "client/ClientScreen.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/client/Overhead.hpp"

#include "engine/image/ImageData.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/transform/Transform.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <type_traits>
#include <utility>

namespace object_fps_pvp::client {

namespace IM = GYO::Engine::Image;
namespace Math = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;
namespace WT = GYO::Engine::WorldTime;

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
    // A monster of the Client's own content has no model; a Match of other content (told, and left, a little later) can
    // name any kind of the table: its shapes hang on a pose no monster has.
    if (kind.rig) return {};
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

// One shape of a drawn monster (of; its index in the kind's shapes).
struct MonsterPart final {
    static constexpr bool kInSummary = false;
    K::EntityId of = 0;
    std::uint32_t shape = 0;
};

// What drawing the monsters keeps: each shape's box and its picture in each look (every monster of a kind draws the
// same ones), and each monster's health as last shown, to see it fall.
struct MonsterPictures final {
    static constexpr bool kInSummary = false;
    struct Drawn final {
        std::shared_ptr<const GYO::Engine::Model::ModelData> box;
        std::array<std::shared_ptr<const IM::ImageData>, 3> looks;
    };
    std::map<std::pair<std::uint8_t, std::uint32_t>, Drawn> shapes;
    struct Seen final {
        std::uint32_t hp = 0;
        std::optional<double> hurtAt;
    };
    std::map<K::EntityId, Seen> seen;
};

// A box's six faces as its picture's six pixels (BoxModel).
std::shared_ptr<const IM::ImageData> FacePicture(const std::array<Math::Vec3, 6>& colors) {
    std::vector<std::uint8_t> pixels;
    for (const Math::Vec3& color : colors) {
        for (const float component : {color.x, color.y, color.z}) pixels.push_back(static_cast<std::uint8_t>(std::lround(component * 255.0F)));
        pixels.push_back(255);
    }
    return std::make_shared<const IM::ImageData>(static_cast<std::uint32_t>(colors.size()), 1U, IM::ColorSpace::Srgb, std::move(pixels));
}

MonsterPictures::Drawn DrawnShape(const character::CharacterDefinition& kind, const std::size_t shape, const present::BlockBodySettings& settings) {
    const character::HitShapeDefinition& definition = kind.hitShapes[shape];
    MonsterPictures::Drawn drawn;
    drawn.box = BoxModel(definition.half * 2.0F, Math::Vec3{0.5F, 0.5F, 0.5F});
    const Math::Vec3 color = kind.blocks[static_cast<std::size_t>(definition.part) - 1];
    for (const present::BlockLook look : {present::BlockLook::Whole, present::BlockLook::Hit, present::BlockLook::Dead}) {
        drawn.looks[static_cast<std::size_t>(look)] = FacePicture(present::BlockFaceColors(color, look, settings));
    }
    return drawn;
}

// Frame World, Main/Update: every monster as the boxes a shot is judged by, one entity each, where it stands and in the
// colours of its look. A box goes with its monster.
K::SystemResult ShowMonsters(K::Res<ClientScreen> screen, K::Res<PW::GameRules> rules, K::Res<WT::ActiveTime> time,
                             K::Query<K::Read<PW::CharacterKindId>, K::Read<PW::MonsterBody>, K::Read<PW::MonsterHealth>> monsters,
                             K::Query<K::Read<MonsterPart>, K::Write<T::Transform>, K::Write<R::Mesh3d>> parts, K::ResMut<MonsterPictures> pictures,
                             K::Spawn<K::Bundle<R::Mesh3d, T::Transform, T::GlobalTransform, MonsterPart>> spawn, K::Despawn despawn) {
    MonsterPictures& kept = pictures.Get();
    const present::BlockBodySettings& settings = screen->presentation->blockBodies;
    const double now = static_cast<double>(time->elapsed) / 1e9;
    struct Shown final {
        T::Transform at;
        const MonsterPictures::Drawn* drawn = nullptr;
        present::BlockLook look = present::BlockLook::Whole;
    };
    std::map<std::pair<K::EntityId, std::uint32_t>, Shown> shown;
    monsters.ForEach([&](const K::EntityId id, const PW::CharacterKindId& kindId, const PW::MonsterBody& body, const PW::MonsterHealth& health) {
        const character::CharacterDefinition& kind = PW::KindOf(*rules, kindId);
        MonsterPictures::Seen& seen = kept.seen.try_emplace(id, MonsterPictures::Seen{health.hp, std::nullopt}).first->second;
        if (health.hp < seen.hp) seen.hurtAt = now;
        seen.hp = health.hp;
        const present::BlockLook look = present::BlockLookAt(health.Alive(), seen.hurtAt, now, settings);
        const std::vector<character::HitShape> placed = MonsterShapes(kind, body);
        for (std::uint32_t shape = 0; shape < placed.size(); ++shape) {
            auto drawn = kept.shapes.find({kindId.value, shape});
            if (drawn == kept.shapes.end()) drawn = kept.shapes.emplace(std::pair{kindId.value, shape}, DrawnShape(kind, shape, settings)).first;
            shown[{id, shape}] = Shown{T::Transform{placed[shape].a, placed[shape].box->rotation}, &drawn->second, look};
        }
    });
    std::erase_if(kept.seen, [&](const auto& entry) { return !monsters.Contains(entry.first); });
    parts.ForEach([&](const K::EntityId part, const MonsterPart& which, K::Mut<T::Transform> transform, K::Mut<R::Mesh3d> mesh) {
        const auto found = shown.find({which.of, which.shape});
        if (found == shown.end()) {
            despawn.Entity(part);
            return;
        }
        if (!(transform.Read() == found->second.at)) transform.Get() = found->second.at;
        const R::ImageRef image = found->second.drawn->looks[static_cast<std::size_t>(found->second.look)];
        if (mesh.Read().image != image) mesh.Get().image = image;
        shown.erase(found);
    });
    // The rest has no box yet.
    for (const auto& [which, one] : shown) {
        R::Mesh3d mesh;
        mesh.model = one.drawn->box;
        mesh.image = one.drawn->looks[static_cast<std::size_t>(one.look)];
        // Each face is one pixel of it.
        mesh.filter = R::TextureFilter::Nearest;
        (void)spawn.New(std::move(mesh), one.at, T::GlobalTransform{T::ToMatrix(one.at)}, MonsterPart{which.first, which.second});
    }
    return {};
}

// Frame World, Main/Update: a living monster's bar, shown while the own player is engaged with it; no name.
K::SystemResult TagMonsterOverheads(K::Res<ClientScreen> screen, K::Res<PW::GameRules> rules,
                                    K::Query<K::Read<PW::CharacterKindId>, K::Read<PW::MonsterBody>, K::Read<PW::MonsterHealth>> monsters,
                                    K::Query<K::Write<Overhead>> labels, K::CommandsFor<K::Inserts<Overhead>, K::Removes<Overhead>> commands) {
    // Neither a name nor a bar: no label.
    const std::optional<present::OverheadSettings::Label>& settings = screen->presentation->overhead.label;
    if (!settings) return {};
    monsters.ForEach([&](const K::EntityId id, const PW::CharacterKindId& kindId, const PW::MonsterBody& body, const PW::MonsterHealth& health) {
        auto now = labels.GetMut<Overhead>(id);
        if (!health.Alive()) {
            if (now) commands.Remove<Overhead>(id);
            return;
        }
        const character::CharacterDefinition& kind = PW::KindOf(*rules, kindId);
        Overhead label{body.feet + Math::Vec3{0.0F, kind.bodySize.height + settings->headClearanceMetres, 0.0F}, {},
                       present::HealthFraction(health.hp, kind.stats.maximumHp), present::OverheadPolicy::Engaged};
        if (now) {
            now.Get() = std::move(label);
        } else {
            commands.Insert(id, std::move(label));
        }
    });
    return {};
}

} // namespace

void RegisterMonsterViewTypes(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    // The Sim World's monsters, as copies (the same names: one game, two Worlds).
    r.Component<PW::MonsterBody>({.name = "MonsterBody"});
    r.Component<PW::MonsterHealth>({.name = "MonsterHealth"});
    r.Component<MonsterPart>({.name = "object_fps_pvp.MonsterPart"});
    r.Resource<MonsterPictures>({.name = "object_fps_pvp.MonsterPictures"});
}

void BuildMonsterView(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.AddSystem<&InterpolateMonsters>(
        InFrame("object_fps_pvp.InterpolateMonsters", O::DefaultSchedules::preUpdate, {InterpolateRemotesSystem{}}));
    r.AddSystem<&ShowMonsters>(InUpdate("object_fps_pvp.ShowMonsters"));
    r.AddSystem<&TagMonsterOverheads>(InUpdate("object_fps_pvp.TagMonsterOverheads"));
}

} // namespace object_fps_pvp::client
