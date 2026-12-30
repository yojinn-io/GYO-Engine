#include "object_fps_pvp/world/Effects.hpp"

#include "sim/Records.hpp"
#include "world/ContentReading.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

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

// The effects' list, no longer than BodyEffect::effect can number.
std::optional<std::vector<std::string>> ParseNumbered(const std::string_view text, std::string& error) {
    auto files = sim::ParseEffectList(text, error);
    if (!files || files->size() <= std::numeric_limits<decltype(BodyEffect::effect)>::max()) return files;
    error = "too many effects";
    return std::nullopt;
}

} // namespace

bool ReadEffects(ContentReading& reading, std::vector<sim::EffectDefinition>& effects, sim::LineTexts& lines) {
    const auto files = reading.List(sim::EffectFiles(), ParseNumbered);
    if (reading.Wrong()) return reading.Stop();
    const auto stop = [&](const ContentReading::File& file, data::Refusal refusal) {
        reading.Refuse(file.path, std::move(refusal));
        return reading.Stop();
    };
    for (const ContentReading::File& file : *files) {
        data::Refusal refusal;
        auto effect = sim::ParseEffect(*file.text, refusal);
        if (!effect) return stop(file, std::move(refusal));
        if (std::ranges::find(effects, effect->id, &sim::EffectDefinition::id) != effects.end()) {
            return stop(file, {.member = "id",
                               .message = data::Words{"同じIDの効果があります", "Another effect has this id"},
                               .detail = "another effect has the id '" + effect->id + "'"});
        }
        if (auto wrong = lines.Add(effect->name.line, effect->name.text, "name")) return stop(file, std::move(*wrong));
        effects.push_back(std::move(*effect));
    }
    for (const ContentReading::File& file : *files) reading.Read(file.path);
    return true;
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

void GiveEffects(K::Mut<BodyEffects>& body, const PlayerCombat& whose, const std::span<const sim::GivenEffect> given, const std::uint64_t now,
                 const std::uint64_t stepNanoseconds) {
    BodyEffects after = body.Read();
    for (const sim::GivenEffect& each : given) {
        GYO_ASSERT(each.effect.effect && "LoadGameContent found every effect that is given");
        GiveEffect(after, whose, *each.effect.effect, now, each.seconds ? now + sim::TicksFor(*each.seconds, stepNanoseconds) : 0);
    }
    if (after != body.Read()) body.Get() = std::move(after);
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
