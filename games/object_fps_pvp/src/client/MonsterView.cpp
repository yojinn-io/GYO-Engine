#include "client/MonsterView.hpp"

#include "client/BoxModel.hpp"
#include "client/ClientScreen.hpp"
#include "client/ModelDraw.hpp"
#include "client/MonsterModelView.hpp"
#include "client/SceneLight.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/character/MonsterModel.hpp"
#include "object_fps_pvp/world/Areas.hpp"
#include "object_fps_pvp/world/BodyHits.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "world/Corpses.hpp"

#include "engine/base/Assert.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/transform/Transform.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <numbers>
#include <optional>
#include <set>
#include <string>
#include <type_traits>
#include <utility>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;
namespace Math = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;
namespace WT = GYO::Engine::WorldTime;

std::vector<MonsterSnapshot> MonstersOf(K::World& world) {
    std::vector<MonsterSnapshot> monsters;
    const PW::PlayerBody* own = world.Get<PW::PlayerBody>(PW::OwnPlayer(world));
    const PW::Area* ownArea = own != nullptr ? PW::AreaAt(world, own->feet) : nullptr;
    for (const K::EntityId id : world.Keys<PW::MonsterBody>()) {
        const PW::CharacterKindId* kind = world.Get<PW::CharacterKindId>(id);
        const PW::MonsterHealth* health = world.Get<PW::MonsterHealth>(id);
        if (kind == nullptr || health == nullptr) continue;
        // One without a brain has neither: it never attacks, and is in no mood.
        const PW::MonsterAct* act = world.Get<PW::MonsterAct>(id);
        const PW::MonsterMood* mood = world.Get<PW::MonsterMood>(id);
        const PW::MonsterBody& body = *world.Get<PW::MonsterBody>(id);
        // Of the area it stands in. The Match asks which its point is in: the same, but while one that walks is led or
        // pushed out of it (pvp-boss declaration 6.1).
        const bool here = ownArea != nullptr && ownArea->Holds(body.feet);
        monsters.push_back(MonsterSnapshot{id, *kind, body, *health, act != nullptr ? *act : PW::MonsterAct{},
                                           mood != nullptr ? *mood : PW::MonsterMood{}, here});
    }
    std::sort(monsters.begin(), monsters.end(), [](const MonsterSnapshot& a, const MonsterSnapshot& b) { return a.id < b.id; });
    return monsters;
}

void ApplyMonsters(K::World& world, const WorldSnapshot& snapshot) {
    RemoteView& remote = *world.ResourceMut<RemoteView>();
    // A World that is the authority itself (Solo) confirms nothing: its picture is of its own tick.
    const std::uint64_t at = snapshot.view.latestConfirmed.value_or(snapshot.view.tick);
    std::set<K::EntityId> pictured;
    remote.here.clear();
    for (const MonsterSnapshot& monster : snapshot.monsters) {
        pictured.insert(monster.id);
        if (monster.here) remote.here.insert(monster.id);
        // Its kind never changes.
        if (world.Get<PW::CharacterKindId>(monster.id) == nullptr) world.Insert(monster.id, monster.kind);
        RemoteHistory<MonsterSample>& history = remote.monsters[monster.id];
        history.goneAt.reset();
        if (history.samples.empty() || history.samples.back().tick < at) {
            history.samples.push_back(MonsterSample{at, monster.body, monster.health, monster.act, monster.mood});
        }
    }
    for (auto& [id, history] : remote.monsters) {
        if (!pictured.contains(id) && !history.goneAt) history.goneAt = at;
    }
}

PW::ActMoment MomentNow(const RemoteView& remote, const ClientView& sim, const K::EntityId monster) {
    const auto history = remote.monsters.find(monster);
    if (history == remote.monsters.end() || history->second.samples.empty()) return {};
    const MonsterSample& newest = history->second.samples.back();
    return PW::MomentOf(newest.act, newest.health, sim.tick, sim.stepNanoseconds);
}

const PW::MonsterBody& BodyNow(const RemoteView& remote, const K::EntityId monster, const PW::MonsterBody& shown) {
    const auto history = remote.monsters.find(monster);
    return history == remote.monsters.end() || history->second.samples.empty() ? shown : history->second.samples.back().body;
}

PW::ActMoment MomentTold(const RemoteView& remote, const ClientView& sim, const K::EntityId monster, const character::CharacterDefinition& kind,
                         const PW::MonsterAct& act, const PW::MonsterHealth& health) {
    const PW::ActMoment now = MomentNow(remote, sim, monster);
    if (PW::ActsInOwnStep(kind, now.act)) return now;
    return PW::MomentOf(act, health, static_cast<std::uint64_t>(PosedTick(remote, sim)), sim.stepNanoseconds);
}

PW::SeenMonster SeenAs(const RemoteView& remote, const ClientView& sim, const K::EntityId monster, const PW::MonsterBody& body,
                       const PW::MonsterAct& act, const PW::MonsterHealth& health) {
    return {.id = monster, .time = PosedTick(remote, sim), .body = body, .act = act, .hurtTick = health.hurtTick,
            .deathTick = health.Alive() ? 0 : health.deathTick, .now = MomentNow(remote, sim, monster)};
}

std::vector<AimShape> LivingMonsters::Shapes(const Math::Ray* const ray, const float range) {
    std::vector<AimShape> shapes;
    character::MonsterPoser poser;
    monsters.ForEach([&](const K::EntityId id, const PW::CharacterKindId& kindId, const PW::MonsterBody& body, const PW::MonsterAct& act, const PW::MonsterHealth& health) {
        const character::CharacterDefinition& kind = PW::KindOf(*rules, kindId);
        // One of a kind the content has no blocks for is not drawn (MonsterPartsNow).
        if (!health.Alive() || kind.blocks.empty()) return;
        const PW::SeenMonster seen = SeenAs(*remote, *sim, id, body, act, health);
        if (ray != nullptr && !PW::MetFrom(kind, seen, *ray, range)) return;
        for (const character::HitShape& shape : PW::StruckShapes(kind, seen, poser)) shapes.push_back(AimShape{shape, id});
    });
    return shapes;
}

std::vector<PW::PlacedPart> MonsterPartsNow(const character::CharacterDefinition& kind, const PW::MonsterBody& body, const PW::ActMoment& moment) {
    // A monster of the Client's own content is drawn as blocks; a Match of other content (told, and left, a little
    // later) can name a kind with a model, whose shapes hang on a pose no monster has.
    if (kind.blocks.empty()) return {};
    return PW::PlaceParts(kind, body.feet, body.yaw, moment);
}

namespace {
// A body fallen backwards: its up turned to its back and its front to up ...
Math::Quaternion OntoItsBack() { return Math::MakeQuaternionFromAxisAngle(Math::Vec3{1.0F, 0.0F, 0.0F}, -0.5F * std::numbers::pi_v<float>); }
// ... and raised, so that its back is on the floor.
Math::Vec3 RaisedOnItsBack(const character::CharacterDefinition& kind) { return {0.0F, kind.bodySize.radius, 0.0F}; }
} // namespace

std::vector<character::HitShape> FallenShapes(const character::CharacterDefinition& kind, const PW::Corpse& corpse) {
    if (kind.blocks.empty()) return {};
    const Math::Quaternion back = OntoItsBack();
    const Math::Vec3 raised = RaisedOnItsBack(kind);
    std::vector<character::HitShape> shapes = character::PlaceHitShapes(kind.hitShapes, nullptr, Math::Vec3{}, 0.0F);
    for (character::HitShape& shape : shapes) {
        GYO_ASSERT(shape.box && "a kind drawn as blocks has only boxes");
        const T::Transform lying = PW::CorpsePose(PW::CorpseShape{Math::Rotate(back, shape.a) + raised, shape.box->half}, corpse);
        shape.a = shape.b = lying.translation;
        shape.box->rotation = Math::Multiply(lying.rotation, Math::Multiply(back, shape.box->rotation));
    }
    return shapes;
}

namespace {

// Frame World: every monster's copy is its history at the timeline's tick.
K::SystemResult InterpolateMonsters(K::ResMut<RemoteView> remote, K::Query<K::Write<PW::MonsterBody>> bodies,
                                    K::Query<K::Write<PW::MonsterHealth>> healths, K::Query<K::Write<PW::MonsterAct>> acts,
                                    K::Query<K::Write<PW::MonsterMood>> moods,
                                    K::CommandsFor<K::Inserts<PW::MonsterBody, PW::MonsterHealth, PW::MonsterAct, PW::MonsterMood>, K::Removes<>> commands,
                                    K::Despawn despawn) {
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
        write(it->first, acts, shown.act);
        write(it->first, moods, shown.mood);
        ++it;
    }
    return {};
}

// One shape of a drawn monster or of its corpse (of; its index in the kind's shapes).
struct MonsterPart final {
    static constexpr bool kInSummary = false;
    K::EntityId of = 0;
    std::uint32_t shape = 0;
};

// What drawing the monsters keeps: how each shape is drawn in each look (every monster of a kind draws the same ones), and
// each monster's health as last shown, to see it fall. fallen: the monsters shown as their corpse, each until its own copy
// goes: the corpse may go first (at once, a monster when the timeline gets there), and it stands no more then either.
struct MonsterPictures final {
    static constexpr bool kInSummary = false;
    struct Look final {
        R::Mesh3d mesh;
        R::MeshMaterial3d material;
    };
    using Drawn = std::array<Look, present::kBlockLooks.size()>;
    std::map<std::pair<std::uint32_t, std::uint32_t>, Drawn> shapes;
    struct Seen final {
        std::uint32_t hp = 0;
        std::optional<double> hurtAt;
    };
    std::map<K::EntityId, Seen> seen;
    std::set<K::EntityId> fallen;
};

MonsterPictures::Drawn DrawnShape(const character::CharacterDefinition& kind, const std::size_t shape, present::BlockBodySettings settings,
                                  const SceneLight& light) {
    // What the arena's light does already: painted in too, a side would be shaded twice.
    if (!light.looks.empty()) settings.faces.reset();
    const character::HitShapeDefinition& definition = kind.hitShapes[shape];
    R::Mesh3d mesh;
    mesh.model = BoxModel(definition.half * 2.0F, Math::Vec3{0.5F, 0.5F, 0.5F});
    // Each face is one pixel of its picture.
    mesh.filter = R::TextureFilter::Nearest;
    const Math::Vec3 color = kind.blocks[sim::IndexOf(definition.part)];
    MonsterPictures::Drawn drawn;
    for (const present::BlockLook look : present::kBlockLooks) {
        mesh.image = PixelRow(present::BlockFaceColors(color, look, settings));
        drawn[static_cast<std::size_t>(look)] = MonsterPictures::Look{mesh, MaterialOf(light, mesh)};
    }
    return drawn;
}

// The look of one on a model, or of its corpse (dead). What a clip of its model tells its colours do not: a blow it is about to
// strike (windup: one with no clip), its fall.
present::BlockLook LookOnModel(const character::CharacterDefinition& kind, const bool dead, const bool windup, const std::optional<double> hurtAt, const double now,
                               const present::BlockBodySettings& settings) {
    const bool falls = kind.monster->model->fall.has_value();
    return present::BlockLookAt({.alive = !dead || falls, .windup = windup && !dead, .lastHurt = hurtAt}, now, settings);
}

// How a monster on a model is shown as its corpse. Of a model with a fall: it falls, from what it was in while the monster
// that died is still there (shown) to tell it, and its corpse lies as it fell. Of one without: as one of blocks, on its back
// and dark, whatever it was in.
MonsterFigure FigureOf(const character::CharacterDefinition& kind, const PW::Corpse& corpse, const PW::SeenMonster& shown, const std::optional<double> hurtAt,
                       const double now, const present::BlockBodySettings& settings) {
    const bool falls = kind.monster->model->fall.has_value();
    MonsterFigure figure{.kind = corpse.character, .seen = shown, .look = LookOnModel(kind, true, false, hurtAt, now, settings)};
    if (falls) {
        figure.seen.deathTick = corpse.tick;
        figure.at = FromSimilarity(character::BodyToWorld(corpse.at, corpse.yaw));
    } else {
        // Of the step it died in: it does not breathe on.
        figure.seen = {.id = corpse.of, .time = static_cast<double>(corpse.tick), .now = {.stepNanoseconds = shown.now.stepNanoseconds}};
        figure.at = PW::CorpsePose(PW::CorpseShape{RaisedOnItsBack(kind), {}}, corpse);
        figure.at.rotation = Math::Multiply(figure.at.rotation, OntoItsBack());
    }
    return figure;
}

// Frame World, Main/Update: every monster as the boxes a shot is judged by, one entity each, where it stands and in the
// colours of its look; a corpse of a kind drawn so, lying and dark from the frame its death is shown, in the monster's
// place. A box goes with what it is of. One on a model: a figure for ShowMonsterModels.
K::SystemResult ShowMonsters(K::Res<ClientScreen> screen, K::Res<PW::GameRules> rules, K::Res<WT::ActiveTime> time, K::Res<SceneLight> light,
                             K::Res<RemoteView> remote, K::Res<ClientView> sim,
                             K::Query<K::Read<PW::CharacterKindId>, K::Read<PW::MonsterBody>, K::Read<PW::MonsterHealth>, K::Read<PW::MonsterAct>> monsters,
                             K::Query<K::Read<PW::Corpse>> corpses, K::Query<K::Read<MonsterPart>, K::Write<T::Transform>, K::Write<R::Mesh3d>, K::Write<R::MeshMaterial3d>> parts,
                             K::ResMut<MonsterPictures> pictures, K::ResMut<MonsterFigures> figures,
                             K::Spawn<K::Bundle<R::Mesh3d, R::MeshMaterial3d, T::Transform, T::GlobalTransform, MonsterPart>> spawn, K::Despawn despawn) {
    MonsterPictures& kept = pictures.Get();
    const present::BlockBodySettings& settings = screen->presentation->blockBodies;
    const double now = static_cast<double>(time->elapsed) / 1e9;
    const double shownTick = ShownTick(*remote, *sim);
    struct Shown final {
        T::Transform at;
        const MonsterPictures::Look* look = nullptr;
    };
    std::map<std::pair<K::EntityId, std::uint32_t>, Shown> shown;
    const auto show = [&](const K::EntityId id, const std::uint32_t kindId, const character::CharacterDefinition& kind,
                          const std::uint32_t shape, const character::HitShape& placed, const present::BlockLook look) {
        auto drawn = kept.shapes.find({kindId, shape});
        if (drawn == kept.shapes.end()) drawn = kept.shapes.emplace(std::pair{kindId, shape}, DrawnShape(kind, shape, settings, *light)).first;
        GYO_ASSERT(placed.box && "a kind drawn as blocks has only boxes");
        shown[{id, shape}] = Shown{T::Transform{placed.a, placed.box->rotation}, &drawn->second[static_cast<std::size_t>(look)]};
    };
    std::map<K::EntityId, MonsterFigure>& onModels = figures.Get().figures;
    onModels.clear();
    monsters.ForEach([&](const K::EntityId id, const PW::CharacterKindId&, const PW::MonsterBody&, const PW::MonsterHealth& health, const PW::MonsterAct&) {
        MonsterPictures::Seen& seen = kept.seen.try_emplace(id, MonsterPictures::Seen{health.hp, std::nullopt}).first->second;
        if (health.hp < seen.hp) seen.hurtAt = now;
        seen.hp = health.hp;
    });
    corpses.ForEach([&](const K::EntityId id, const PW::Corpse& corpse) {
        // As a player's corpse (PoseCharacters): not before its death is shown, nor after, when the timeline jumps back
        // before it (present::Advance): the monster stands until then.
        if (shownTick < static_cast<double>(corpse.tick)) {
            kept.fallen.erase(corpse.of);
            return;
        }
        const character::CharacterDefinition& kind = PW::KindOf(*rules, corpse);
        const bool there = monsters.Contains(corpse.of);
        if (there) kept.fallen.insert(corpse.of);
        if (kind.monster) {
            const PW::SeenMonster seen = there ? SeenAs(*remote, *sim, corpse.of, *monsters.Get<PW::MonsterBody>(corpse.of), *monsters.Get<PW::MonsterAct>(corpse.of),
                                                        *monsters.Get<PW::MonsterHealth>(corpse.of))
                                               : PW::SeenMonster{.id = corpse.of, .time = PosedTick(*remote, *sim), .now = {.stepNanoseconds = sim->stepNanoseconds}};
            onModels.emplace(id, FigureOf(kind, corpse, seen, there ? kept.seen.at(corpse.of).hurtAt : std::nullopt, now, settings));
            return;
        }
        const std::vector<character::HitShape> lying = FallenShapes(kind, corpse);
        for (std::uint32_t shape = 0; shape < lying.size(); ++shape) show(id, corpse.character, kind, shape, lying[shape], present::BlockLook::Dead);
    });
    monsters.ForEach([&](const K::EntityId id, const PW::CharacterKindId& kindId, const PW::MonsterBody& body, const PW::MonsterHealth& health,
                         const PW::MonsterAct& act) {
        if (kept.fallen.contains(id)) return;
        const character::CharacterDefinition& kind = PW::KindOf(*rules, kindId);
        const std::optional<double> hurtAt = kept.seen.at(id).hurtAt;
        const PW::ActMoment told = MomentTold(*remote, *sim, id, kind, act, health);
        // One with landings is told on the ground (MarkGround).
        const bool windup = PW::PhaseOf(kind, told.act, told.tick, told.stepNanoseconds) == PW::AttackPhase::Windup && kind.attacks[told.act.attack].landings == 0;
        if (kind.monster) {
            const bool plays = told.act.attack < kind.monster->attacks.size() && kind.monster->attacks[told.act.attack].has_value();
            onModels.emplace(id, MonsterFigure{kindId.value, SeenAs(*remote, *sim, id, body, act, health), FromSimilarity(character::BodyToWorld(body.feet, body.yaw)),
                                               LookOnModel(kind, !health.Alive(), windup && !plays, hurtAt, now, settings)});
            return;
        }
        const std::vector<PW::PlacedPart> placed = MonsterPartsNow(kind, body, MomentNow(*remote, *sim, id));
        for (std::uint32_t shape = 0; shape < placed.size(); ++shape) {
            const present::BlockState state{.alive = !told.stopped.has_value(), .covered = placed[shape].covered, .windup = windup, .lastHurt = hurtAt};
            show(id, kindId.value, kind, shape, placed[shape].shape, present::BlockLookAt(state, now, settings));
        }
    });
    std::erase_if(kept.seen, [&](const auto& entry) { return !monsters.Contains(entry.first); });
    std::erase_if(kept.fallen, [&](const K::EntityId id) { return !monsters.Contains(id); });
    parts.ForEach([&](const K::EntityId part, const MonsterPart& which, K::Mut<T::Transform> transform, K::Mut<R::Mesh3d> mesh,
                      K::Mut<R::MeshMaterial3d> material) {
        const auto found = shown.find({which.of, which.shape});
        if (found == shown.end()) {
            despawn.Entity(part);
            return;
        }
        if (!(transform.Read() == found->second.at)) transform.Get() = found->second.at;
        // A lit box is drawn with its material's picture, not the mesh's: both go with the look.
        const MonsterPictures::Look& look = *found->second.look;
        if (mesh.Read().image != look.mesh.image) {
            mesh.Get() = look.mesh;
            material.Get() = look.material;
        }
        shown.erase(found);
    });
    // The rest has no box yet.
    for (const auto& [which, one] : shown) {
        auto made = spawn.New(one.look->mesh, one.look->material, one.at, T::GlobalTransform{T::ToMatrix(one.at)}, MonsterPart{which.first, which.second});
        if (!made) return Base::Err(std::move(made).error());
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
        const character::CharacterDefinition& kind = PW::KindOf(*rules, kindId);
        // None over what is not drawn (MonsterPartsNow), or whose health is on the screen (FillHud).
        if (!health.Alive() || kind.blocks.empty() || kind.healthBar == character::HealthBar::Screen) {
            if (now) commands.Remove<Overhead>(id);
            return;
        }
        const float top = std::max(kind.bodySize.height, kind.monster ? kind.monster->model->standsTo : 0.0F);
        Overhead label{body.feet + Math::Vec3{0.0F, top + settings->headClearanceMetres, 0.0F}, {},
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
    r.Component<PW::MonsterAct>({.name = "MonsterAct"});
    r.Component<PW::MonsterMood>({.name = "MonsterMood"});
    r.Component<MonsterPart>({.name = "object_fps_pvp.MonsterPart"});
    r.Resource<MonsterPictures>({.name = "object_fps_pvp.MonsterPictures"});
    RegisterMonsterModelTypes(setup);
}

void BuildMonsterView(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.AddSystem<&InterpolateMonsters>(
        InFrame("object_fps_pvp.InterpolateMonsters", O::DefaultSchedules::preUpdate, {InterpolateRemotesSystem{}}));
    r.AddSystem<&ShowMonsters>(InUpdate(std::string(ShowMonstersSystem::kName)));
    BuildMonsterModelView(setup);
    r.AddSystem<&TagMonsterOverheads>(InUpdate("object_fps_pvp.TagMonsterOverheads"));
    setup.Prepare([](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        world.SetResource(MonsterPictures{});
        return {};
    });
}

} // namespace object_fps_pvp::client
