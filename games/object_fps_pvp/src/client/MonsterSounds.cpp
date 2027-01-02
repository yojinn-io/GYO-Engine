#include "client/MonsterSounds.hpp"

#include "client/ClientScreen.hpp"
#include "client/MonsterView.hpp"
#include "client/RemoteView.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/present/MonsterVoice.hpp"
#include "object_fps_pvp/sim/MeleeAttack.hpp"
#include "object_fps_pvp/sim/Moods.hpp"
#include "object_fps_pvp/world/MonsterMind.hpp"

#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <map>
#include <span>
#include <utility>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;
namespace Math = GYO::Engine::Math;
namespace WT = GYO::Engine::WorldTime;

std::vector<MonsterMoment> MonsterSoundWatch::Observe(const character::CharacterDefinition& kind, const PW::ActMoment& moment) {
    const PW::MonsterAct& act = moment.act;
    const bool dead = moment.stopped.has_value();
    if (!told_) {
        told_ = moment.tick;
        since_ = act.since;
        fallen_ = dead;
        return {};
    }
    if (act.since != since_) {
        since_ = act.since;
        if (since_ != 0) told_ = std::min(*told_, since_ - 1);
    }
    std::vector<MonsterMoment> moments;
    if (since_ != 0 && act.attack < kind.attacks.size()) {
        const sim::MeleeAttack& attack = kind.attacks[act.attack];
        const auto tell = [&](const std::uint64_t at, const MonsterMoment what) {
            // (The step it died in is not its any more: StrikePlayers.)
            if (at > *told_ && at <= moment.tick && !moment.CutShortBy(at)) moments.push_back(what);
        };
        const sim::AttackSteps steps = sim::StepsOf(attack, moment.stepNanoseconds);
        tell(since_, MonsterMoment::Begins);
        tell(since_ + steps.strike, MonsterMoment::Strikes);
        if (attack.exposes) tell(since_ + steps.covers, MonsterMoment::Covers);
    }
    told_ = std::max(*told_, moment.tick);
    if (dead && !fallen_) moments.push_back(MonsterMoment::Falls);
    fallen_ = dead;
    return moments;
}

namespace {

const std::optional<present::SoundSettings::Cue>* CueOf(const present::MonsterCues& sounds, const std::string& attackName, const MonsterMoment moment) {
    if (moment == MonsterMoment::Falls) return &sounds.falls;
    const auto attack = sounds.attacks.find(attackName);
    if (attack == sounds.attacks.end()) return nullptr;
    switch (moment) {
    case MonsterMoment::Begins: return &attack->second.begins;
    case MonsterMoment::Strikes: return &attack->second.strikes;
    case MonsterMoment::Covers: return &attack->second.covers;
    case MonsterMoment::Falls: break;
    }
    return nullptr;
}

// Where an attack strikes: the middle of each ground it covers (none: it goes out from the body).
std::vector<Math::Vec3> StruckPlaces(const sim::MeleeAttack& attack, const Math::Vec3& feet, const std::span<const Math::Vec3> landings) {
    std::vector<Math::Vec3> places;
    for (const Math::Vec3& landing : landings) {
        if (const auto ground = sim::GroundCovered(attack, feet, landing)) places.push_back(ground->from + ground->way * (0.5F * ground->length));
    }
    return places;
}

struct MonsterEars final {
    struct Watch final {
        MonsterSoundWatch attacks;
        present::MonsterVoiceWatch voice;
    };
    std::map<K::EntityId, Watch> watches;
};

K::SystemResult HearMonsters(K::Res<ClientScreen> screen, K::Res<PW::GameRules> rules, K::Res<RemoteView> remote, K::Res<ClientView> sim,
                             K::Res<WT::ActiveTime> time,
                             K::Query<K::Read<PW::CharacterKindId>, K::Read<PW::MonsterBody>, K::Read<PW::MonsterHealth>, K::Read<PW::MonsterAct>,
                                      K::Read<PW::MonsterMood>> monsters,
                             K::Local<MonsterEars> ears, K::ResMut<MonsterSounds> sounds) {
    const auto& cues = screen->presentation->monsterCues;
    const double seconds = static_cast<double>(time->elapsed) / 1e9;
    // Beyond what a player does not walk either (none: the content has no footsteps, nor a monster's).
    const auto& steps = screen->presentation->sound.footsteps;
    const std::optional<float> farthestStep = steps ? std::optional(steps->teleportDistance) : std::nullopt;
    std::vector<MonsterCueAt> now;
    monsters.ForEach([&](const K::EntityId id, const PW::CharacterKindId& kindId, const PW::MonsterBody& body, const PW::MonsterHealth& health,
                         const PW::MonsterAct& act, const PW::MonsterMood& mood) {
        const character::CharacterDefinition& kind = PW::KindOf(*rules, kindId);
        const PW::ActMoment moment = MomentTold(*remote, *sim, id, kind, act, health);
        MonsterEars::Watch& watch = ears->watches.try_emplace(id, MonsterEars::Watch{{}, present::MonsterVoiceWatch(id)}).first->second;
        const std::vector<MonsterMoment> moments = watch.attacks.Observe(kind, moment);
        const auto written = cues.find(kind.name);
        if (written == cues.end()) return;
        const Math::Vec3 middle = body.feet + Math::Vec3{0.0F, 0.5F * kind.bodySize.height, 0.0F};
        for (const MonsterMoment what : moments) {
            // (Only a fall is told of a monster without an attack of its kind's.)
            const sim::MeleeAttack* attack = moment.act.attack < kind.attacks.size() ? &kind.attacks[moment.act.attack] : nullptr;
            const auto* cue = CueOf(written->second, attack != nullptr ? attack->name : std::string(), what);
            if (cue == nullptr || !*cue) continue;
            const std::vector<Math::Vec3> struck = what == MonsterMoment::Strikes ? StruckPlaces(*attack, BodyNow(*remote, id, body).feet, moment.act.Landings()) : std::vector<Math::Vec3>{};
            if (struck.empty()) now.push_back({**cue, middle});
            for (const Math::Vec3& at : struck) now.push_back({**cue, at});
        }
        // (Dead from the step its fall is told: one breath after it would be one too many.)
        const present::MonsterLook look{.mood = sim::MoodName(kind.moods, mood.mood), .alive = !moment.stopped, .feet = body.feet};
        for (const present::SoundSettings::Cue* cue : watch.voice.Observe(written->second, look, seconds, farthestStep)) now.push_back({*cue, middle});
    });
    std::erase_if(ears->watches, [&](const auto& entry) { return !monsters.Contains(entry.first); });
    if (!now.empty() || !sounds.Read().now.empty()) sounds->now = std::move(now);
    return {};
}

} // namespace

void RegisterMonsterSoundTypes(O::WorldSetup& setup) { setup.Registrar().Resource<MonsterSounds>({.name = "object_fps_pvp.MonsterSounds"}); }

void BuildMonsterSounds(O::WorldSetup& setup) {
    setup.Registrar().AddSystem<&HearMonsters>(InUpdate(std::string(HearMonstersSystem::kName)));
    setup.Prepare([](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        world.SetResource(MonsterSounds{});
        return {};
    });
}

} // namespace object_fps_pvp::client
