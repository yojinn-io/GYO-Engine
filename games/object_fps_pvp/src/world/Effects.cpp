#include "object_fps_pvp/world/Effects.hpp"

#include "world/ContentText.hpp"

#include "engine/base/Assert.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace object_fps_pvp::world {

namespace {

const sim::EffectDefinition& DefinitionOf(const std::span<const sim::EffectDefinition> effects, const BodyEffect& on) {
    GYO_ASSERT(on.effect < effects.size() && "both ends play the same effects (the rules digest)");
    return effects[on.effect];
}

// Whether an effect's interval is full at this tick.
bool BeatsAt(const BodyEffect& on, const sim::EffectBeat& beat, const std::uint64_t now, const std::uint64_t stepNanoseconds) {
    if (now <= on.startTick || (on.endTick != 0 && now > on.endTick)) return false;
    return (now - on.startTick) % sim::TicksFor(beat.seconds, stepNanoseconds) == 0;
}

// The later one goes last; one to be cured, after every tick there is.
std::uint64_t EndOf(const BodyEffect& on) { return on.endTick != 0 ? on.endTick : std::numeric_limits<std::uint64_t>::max(); }

} // namespace

std::optional<std::vector<sim::EffectDefinition>> LoadEffects(const std::string& root, std::string& error) {
    error.clear();
    GYO::Engine::IO::FS::NativeFileSystem fs;
    const std::string folder = root + "/effects/";
    const std::string listPath = folder + "effects.json";
    const auto listText = ReadContentText(fs, listPath, error);
    if (!listText) return std::nullopt;
    const auto files = sim::ParseEffectList(*listText, error);
    if (!files) {
        error = listPath + ": " + error;
        return std::nullopt;
    }
    if (files->size() > std::numeric_limits<decltype(BodyEffect::effect)>::max()) {
        error = listPath + ": too many effects";
        return std::nullopt;
    }
    std::vector<sim::EffectDefinition> effects;
    for (const std::string& name : *files) {
        const auto text = ReadContentText(fs, folder + name, error);
        if (!text) return std::nullopt;
        auto effect = sim::ParseEffect(*text, error);
        for (const sim::EffectDefinition& other : effects) {
            if (!effect) break;
            if (other.id == effect->id) error = "another effect has the id '" + effect->id + "'";
            if (other.name.line == effect->name.line && other.name.text != effect->name.text) {
                error = "the line '" + effect->name.line + "' has another text in another effect";
            }
        }
        if (!error.empty()) {
            error = folder + name + ": " + error;
            return std::nullopt;
        }
        effects.push_back(std::move(*effect));
    }
    return effects;
}

void GiveEffect(BodyEffects& body, const PlayerCombat& whose, const std::uint16_t effect, const std::uint64_t now, const std::uint64_t end) {
    if (whose.life != sim::LifeState::Alive) return;
    const BodyEffect given{effect, now, end};
    const auto had = std::find_if(body.list.begin(), body.list.end(), [&](const BodyEffect& on) { return on.effect == effect; });
    if (had != body.list.end()) {
        if (EndOf(given) > EndOf(*had)) had->endTick = end;
        return;
    }
    body.list.push_back(given);
    if (body.list.size() <= BodyEffects::kMost) return;
    body.list.erase(std::min_element(body.list.begin(), body.list.end(), [](const BodyEffect& a, const BodyEffect& b) { return EndOf(a) < EndOf(b); }));
}

std::uint32_t HpAfterBeats(const std::span<const sim::EffectDefinition> effects, const BodyEffects& body, const EffectsOnHp& on,
                           const std::uint64_t now, const std::uint64_t stepNanoseconds) {
    std::vector<std::uint16_t> beating;
    for (const BodyEffect& each : body.list) {
        const std::optional<sim::EffectBeat>& beat = DefinitionOf(effects, each).every;
        if (beat && BeatsAt(each, *beat, now, stepNanoseconds)) beating.push_back(each.effect);
    }
    std::sort(beating.begin(), beating.end());
    constexpr std::int64_t kMilli = 1000;
    std::int64_t hp = on.hp;
    for (const std::uint16_t effect : beating) {
        const std::int64_t points = effects[effect].every->hp;
        if (points > 0) hp = std::max(hp, std::min<std::int64_t>(hp + points * kMilli, on.maximumHp));
    }
    for (const std::uint16_t effect : beating) {
        const sim::EffectBeat& beat = *effects[effect].every;
        // One already below where it stops takes nothing.
        if (beat.hp < 0 && on.harms) hp = std::min(hp, std::max(hp + beat.hp * kMilli, std::int64_t{beat.stopsAt.value_or(0)} * kMilli));
    }
    return static_cast<std::uint32_t>(hp);
}

std::int64_t SumOfChange(const std::span<const sim::EffectDefinition> effects, const BodyEffects& body, std::int64_t sim::EffectChanges::* const change) {
    std::int64_t sum = 0;
    for (const BodyEffect& on : body.list) {
        if (const auto& changes = DefinitionOf(effects, on).changes) sum += (*changes).*change;
    }
    return sum;
}

} // namespace object_fps_pvp::world
