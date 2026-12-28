#include "object_fps_pvp/world/Effects.hpp"

#include "world/ContentText.hpp"

#include "engine/io/fs/NativeFileSystem.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace object_fps_pvp::world {

namespace {

// nullptr: none this end knows. A Match with other content may send one, until its rules digest is compared and the
// Client leaves: until then it does nothing.
const sim::EffectDefinition* DefinitionOf(const std::span<const sim::EffectDefinition> effects, const BodyEffect& on) {
    return on.effect < effects.size() ? &effects[on.effect] : nullptr;
}

// Whether an effect's interval is full at this tick.
bool BeatsAt(const BodyEffect& on, const sim::EffectBeat& beat, const std::uint64_t now, const std::uint64_t stepNanoseconds) {
    if (now <= on.startTick || now > on.Until()) return false;
    return (now - on.startTick) % sim::TicksFor(beat.seconds, stepNanoseconds) == 0;
}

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
        const auto refused = [&](const std::string& why) {
            error = folder + name + ": " + why;
            return std::nullopt;
        };
        if (!effect) return refused(error);
        for (const sim::EffectDefinition& other : effects) {
            if (other.id == effect->id) return refused("another effect has the id '" + effect->id + "'");
            if (other.name.line == effect->name.line && other.name.text != effect->name.text) {
                return refused("the line '" + effect->name.line + "' has another text in another effect");
            }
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
        if (given.Until() > had->Until()) had->endTick = end;
        return;
    }
    body.list.push_back(given);
    if (body.list.size() <= BodyEffects::kMost) return;
    body.list.erase(std::min_element(body.list.begin(), body.list.end(), [](const BodyEffect& a, const BodyEffect& b) { return a.Until() < b.Until(); }));
}

std::uint32_t HpAfterBeats(const std::span<const sim::EffectDefinition> effects, const BodyEffects& body, const EffectsOnHp& on,
                           const std::uint64_t now, const std::uint64_t stepNanoseconds) {
    std::vector<std::uint16_t> beating;
    for (const BodyEffect& each : body.list) {
        const sim::EffectDefinition* definition = DefinitionOf(effects, each);
        if (definition != nullptr && definition->every && BeatsAt(each, *definition->every, now, stepNanoseconds)) beating.push_back(each.effect);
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
        const sim::EffectDefinition* definition = DefinitionOf(effects, on);
        if (definition != nullptr && definition->changes) sum += (*definition->changes).*change;
    }
    return sum;
}

} // namespace object_fps_pvp::world
