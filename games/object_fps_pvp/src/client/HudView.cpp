#include "client/HudView.hpp"

#include "client/BadEffect.hpp"
#include "client/ClientExchange.hpp"
#include "client/ClientScreen.hpp"
#include "client/DepartureView.hpp"
#include "client/FocusCardView.hpp"
#include "client/FrameEntities.hpp"
#include "client/GameEnd.hpp"
#include "client/GameReadiness.hpp"
#include "client/HudShapes.hpp"
#include "client/InventoryScreen.hpp"
#include "client/RemoteView.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/client/Departure.hpp"
#include "object_fps_pvp/present/FocusCard.hpp"
#include "object_fps_pvp/present/Hud.hpp"
#include "object_fps_pvp/present/Overhead.hpp"
#include "object_fps_pvp/present/RoundTexts.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"

#include "engine/camera/Camera.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace C = GYO::Engine::Camera;
namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace PW = object_fps_pvp::world;
namespace R = GYO::Engine::Render;
namespace Ui = GYO::Engine::Ui;
namespace WA = GYO::Engine::WorldAsset;
namespace WT = GYO::Engine::WorldTime;

HudShown DecideHud(const HudMoment& moment) noexcept {
    if (!moment.covered || moment.ended) return {};
    // What a page leaves of the HUD: all of it, all but what goes with the aim, or none (an opaque page, or one that says
    // all there is to say).
    bool aiming = true;
    switch (moment.page) {
    case GamePage::Loading:
    case GamePage::Playing:
    case GamePage::Console: break;
    case GamePage::Paused:
    case GamePage::Leaving:
    case GamePage::Talk:
    case GamePage::Shop: aiming = false; break;
    case GamePage::Stash:
    case GamePage::Inventory:
    case GamePage::Round:
    case GamePage::Waiting:
    case GamePage::WaitingLeave:
    case GamePage::Settings:
    case GamePage::TimeUp: return {};
    }
    if (moment.cutscene) return HudShown{.skip = moment.skipOffered && aiming};
    HudShown shown{.shapes = true};
    if (moment.mismatch) {
        shown.status = HudStatus::Mismatch;
    } else if (!moment.connected) {
        shown.status = HudStatus::Connecting;
    } else if (!moment.there) {
        if (!moment.settled) shown.status = HudStatus::Joining;
    } else {
        // (the pause says the time itself)
        shown.time = moment.timed && moment.page != GamePage::Paused;
        if (moment.alive) {
            shown.health = shown.effects = shown.quick = shown.weapons = shown.hurt = shown.names = true;
            shown.crosshair = shown.hitMarker = shown.card = aiming;
        } else {
            shown.status = moment.respawns ? HudStatus::Respawn : HudStatus::Over;
        }
    }
    return shown;
}

std::optional<std::chrono::nanoseconds> TimeLeft(const ClientView& sim) {
    if (!sim.limitTick || sim.ownPlayer == 0 || sim.stepNanoseconds == 0) return std::nullopt;
    const std::uint64_t steps = *sim.limitTick > sim.tick ? *sim.limitTick - sim.tick : 0;
    return std::chrono::nanoseconds(steps * sim.stepNanoseconds);
}

namespace {

// ---- The document's names (pvp_hud.json has the words and the colours of each).
std::string NameOf(const HudStatus status) {
    switch (status) {
    case HudStatus::None: return "none";
    case HudStatus::Mismatch: return "mismatch";
    case HudStatus::Connecting: return "connecting";
    case HudStatus::Joining: return "joining";
    case HudStatus::Respawn: return "respawn";
    case HudStatus::Over: return "over";
    }
    return "none";
}
std::string NameOf(const present::Ammo ammo) {
    switch (ammo) {
    case present::Ammo::Enough: return "enough";
    case present::Ammo::Low: return "low";
    case present::Ammo::Empty: return "empty";
    case present::Ammo::Reloading: return "reloading";
    }
    return "enough";
}
std::string NameOf(const present::QuickLook look) {
    switch (look) {
    case present::QuickLook::Idle: return "idle";
    case present::QuickLook::Useful: return "useful";
    case present::QuickLook::Needed: return "needed";
    }
    return "idle";
}

// How much of its reload a held weapon has done at tick, in [0, 1] (none: it does not reload).
std::optional<double> ReloadDone(const HeldView& held, const ClientView& sim) {
    if (held.reloadEndTick == 0 || !held.magazine || sim.stepNanoseconds == 0) return std::nullopt;
    const auto steps = static_cast<double>(sim::TicksFor(held.magazine->reloadSeconds, sim.stepNanoseconds));
    const double left = held.reloadEndTick > sim.tick ? static_cast<double>(held.reloadEndTick - sim.tick) : 0.0;
    return steps > 0.0 ? std::clamp(1.0 - left / steps, 0.0, 1.0) : 1.0;
}

// How much of its time an item in use has had at tick, in [0, 1].
double UseDone(const PW::ItemUse& use, const std::uint64_t tick) {
    if (tick >= use.endTick) return 1.0;
    return tick > use.startTick ? static_cast<double>(tick - use.startTick) / static_cast<double>(use.endTick - use.startTick) : 0.0;
}

// The effects on the own player's body, a row each, the topmost first: how many more there are, the good ones, the bad
// ones. Each place is a share of the corner, which the document makes as high as all the rows there can be.
void SetEffects(Ui::UiBindings& bindings, const PW::BodyEffects& body, const ClientView& sim, const PW::GameRules& rules, const present::HudSettings::Effects& settings) {
    std::vector<PW::BodyEffect> known;
    std::vector<bool> good;
    for (const PW::BodyEffect& on : body.list) {
        if (on.effect >= rules.effects.size()) continue;
        known.push_back(on);
        good.push_back(rules.effects[on.effect].good);
    }
    const present::EffectRows rows = present::EffectRowsOf(good, settings.mostRows);
    if (rows.shown.empty()) return;
    const std::size_t count = rows.shown.size() + (rows.more != 0 ? 1 : 0);
    const double high = 1.0 / (settings.mostRows + 1.0);
    Ui::UiList list;
    for (std::size_t up = count; up-- > 0;) {
        Ui::UiListItem row;
        row.fields["from"] = 1.0 - static_cast<double>(up + 1) * high;
        row.fields["to"] = 1.0 - static_cast<double>(up) * high;
        row.fields["divided"] = up + 1 < count;
        const bool more = up == rows.shown.size();
        row.fields["more"] = more;
        row.fields["one"] = !more;
        row.fields["good"] = false;
        row.fields["timed"] = false;
        row.fields["words"] = std::to_string(rows.more);
        row.fields["seconds"] = std::string();
        if (!more) {
            const PW::BodyEffect& on = known[rows.shown[up]];
            const sim::EffectDefinition& effect = rules.effects[on.effect];
            row.fields["good"] = effect.good;
            row.fields["timed"] = on.endTick != 0;
            row.fields["words"] = effect.name.text;
            row.fields["seconds"] = std::to_string(present::WholeSeconds(on.endTick > sim.tick ? on.endTick - sim.tick : 0, sim.stepNanoseconds));
        }
        list.items.push_back(std::move(row));
    }
    bindings.Set("show_effects", true);
    bindings.Set("effects_top", 1.0 - static_cast<double>(count) * high);
    bindings.Set("effects", std::move(list));
}

// What Q uses: its picture (none: a square in the item's colour), how many are left, and the key where it may be used.
void SetQuick(Ui::UiBindings& bindings, const QuickView& quick, const PW::GameRules& rules, const std::vector<sim::ItemLook>& looks, const bool low) {
    if (quick.definition >= rules.items.size()) return;
    const auto found = std::ranges::find(looks, rules.items[quick.definition].id, &sim::ItemLook::id);
    const sim::ItemLook look = found != looks.end() ? *found : sim::ItemLook{};
    const present::QuickLook reads = present::QuickLookOf(quick.may && quick.does.Any(), quick.does.heals, low);
    // As faint as the document's colour of a picture that does nothing now.
    constexpr float kFaint = 0.4F;
    bindings.Set("show_quick", true);
    bindings.Set("quick_keyed", quick.may);
    bindings.Set("quick_look", NameOf(reads));
    bindings.Set("quick_picture", look.icon);
    bindings.Set("quick_plain", look.icon.empty());
    bindings.Set("quick_color", Ui::UiColor{look.color.x, look.color.y, look.color.z, reads == present::QuickLook::Idle ? kFaint : 1.0F});
    bindings.Set("quick_count", std::to_string(quick.count));
}

// The own player's weapons, a row each in their slots' order from the corner's bottom up: the held one's higher. The
// place of each is a share of the corner, whose height is the document's.
void SetWeapons(Ui::UiBindings& bindings, const InventorySnapshot& inventory, const HeldView* held, const ClientView& sim, const PW::GameRules& rules,
                const present::HudSettings::Weapons& settings) {
    Ui::UiList rows;
    if (inventory.own) {
        for (const InventorySlotSnapshot& slot : inventory.own->slots) {
            if (!slot.item || !slot.takes || !slot.takes->wield) continue;
            const bool inHand = held != nullptr && held->slot == slot.slot;
            const std::optional<std::uint32_t> item = PW::FindItem(rules, slot.item->item);
            const sim::WeaponRules* weapon = item ? PW::BaseWeaponRules(rules, PW::Item{*item}) : nullptr;
            Ui::UiListItem row;
            row.fields["held"] = inHand;
            row.fields["other"] = !inHand;
            row.fields["divided"] = !rows.items.empty();
            const bool counted = weapon != nullptr && weapon->magazine.has_value();
            const std::uint32_t reserve = inHand ? held->carried.value_or(0) : 0;
            row.fields["counted"] = counted;
            row.fields["reserve_counted"] = counted && reserve <= settings.mostReserve;
            row.fields["reserve_past"] = counted && reserve > settings.mostReserve;
            row.fields["key"] = std::to_string(slot.slot);
            row.fields["name"] = slot.item->name;
            row.fields["rounds"] = std::to_string(inHand ? held->rounds.value_or(0) : slot.item->rounds);
            row.fields["reserve"] = std::to_string(reserve);
            rows.items.push_back(std::move(row));
        }
    }
    const double whole = static_cast<double>(settings.heldRow) + settings.otherRow;
    double at = 1.0;
    for (auto row = rows.items.rbegin(); row != rows.items.rend(); ++row) {
        row->fields["to"] = at;
        at -= (std::get<bool>(row->fields["held"]) ? settings.heldRow : settings.otherRow) / whole;
        row->fields["from"] = at;
    }
    bindings.Set("show_weapons", !rows.items.empty());
    bindings.Set("weapons_top", at);
    bindings.Set("weapons", std::move(rows));
    if (held == nullptr || !held->magazine) return;
    const std::uint32_t rounds = held->rounds.value_or(0);
    const std::optional<double> reloaded = ReloadDone(*held, sim);
    bindings.Set("ammo", NameOf(present::AmmoOf(rounds, held->magazine->capacity, reloaded.has_value(), settings.lowShare)));
    bindings.Set("ammo_share", reloaded ? *reloaded : static_cast<double>(rounds) / std::max(held->magazine->capacity, 1U));
}

// The health of the monsters the own player is in the area of, of the kinds whose bar is the screen's (character::HealthBar),
// one over another by their ids.
using LivingMonsters = K::Query<K::Read<PW::CharacterKindId>, K::Read<PW::MonsterHealth>>;
Ui::UiList MonsterBars(const RemoteView& remote, const LivingMonsters& monsters, const PW::GameRules& rules) {
    Ui::UiList rows;
    for (const K::EntityId id : remote.here) {
        const PW::MonsterHealth* health = monsters.Get<PW::MonsterHealth>(id);
        if (health == nullptr || !health->Alive()) continue;
        const character::CharacterDefinition& kind = PW::KindOf(rules, *monsters.Get<PW::CharacterKindId>(id));
        if (kind.healthBar != character::HealthBar::Screen) continue;
        Ui::UiListItem row;
        row.fields["name"] = kind.shownName ? kind.shownName->text : std::string();
        row.fields["share"] = static_cast<double>(present::HealthFraction(health->hp, kind.stats.maximumHp));
        rows.items.push_back(std::move(row));
    }
    return rows;
}

// The one thing the card under the crosshair says now, and how it is laid out: a name over a row, over two, or a row alone.
// effect: the bad effect got a moment ago (empty: none).
void SetCard(Ui::UiBindings& bindings, const FocusCard& card, const HeldView* held, const PW::PlayerCombat& own, const ClientView& sim,
             const present::UiLines& lines, const std::optional<present::HudSettings::Weapons>& settings, const std::string& effect) {
    present::CardMoment moment{.thing = !card.said.rows.empty(), .notice = !card.notice.empty(), .failed = card.failed, .effect = !effect.empty()};
    if (held != nullptr && held->rounds && held->carried) {
        moment.magazine = true;
        moment.rounds = *held->rounds;
        moment.carried = *held->carried;
        moment.reloading = held->reloadEndTick != 0;
        moment.dry = settings && own.lastDryTick != 0 && sim.stepNanoseconds != 0 && sim.tick < own.lastDryTick + sim::TicksFor(settings->drySeconds, sim.stepNanoseconds);
        moment.mayFire = held->mayFire;
        moment.mayReload = held->mayReload;
    }
    FocusCard::Said said;
    std::string key;
    std::string tone = "white";
    bool marked = false;  // the words behind a bad effect's mark, as over the HP
    const auto alone = [&](std::string words) { said.rows = {{std::move(words), false}}; };
    switch (present::CardSaysOf(moment)) {
    case present::CardSays::Nothing: break;
    case present::CardSays::Thing:
        said = card.said;
        if (said.rows.back().keyWorks) key = kInteractKey.name;
        else tone = "red";
        break;
    case present::CardSays::Notice: alone(card.notice); break;
    case present::CardSays::Effect:
        alone(effect);
        marked = true;
        break;
    case present::CardSays::NoRounds:
        alone(present::Say(lines, present::UiLine::NoRounds, {}).value_or(std::string()));
        tone = "red";
        break;
    case present::CardSays::Reload:
        alone(present::Say(lines, present::UiLine::Reload, {}).value_or(std::string()));
        key = kReloadKey.name;
        tone = "orange";
        break;
    }
    if (said.rows.empty() || said.rows.back().words.empty()) return;
    const bool two = said.rows.size() > 1;
    bindings.Set("show_card", true);
    bindings.Set("card_bare", !two && said.name.empty());
    bindings.Set("card_one", !two && !said.name.empty());
    bindings.Set("card_two", two);
    bindings.Set("card_two_plain", two && !said.holds);
    bindings.Set("card_two_holds", two && said.holds);
    bindings.Set("card_keyed", !key.empty());
    bindings.Set("card_keyless", key.empty() && !marked);
    bindings.Set("card_marked", marked);
    bindings.Set("card_name", said.name);
    if (two) bindings.Set("card_first", said.rows.front().words);
    bindings.Set("card_words", said.rows.back().words);
    bindings.Set("card_key", key);
    bindings.Set("card_tone", tone);
}

// Every binding of the document, nothing shown.
Ui::UiBindings EmptyHud() {
    Ui::UiBindings bindings;
    for (const char* id : {"show_time", "time_short", "show_health", "health_low", "show_weapons", "show_crosshair", "show_status", "show_dead", "show_skip",
                           "show_effects", "show_quick", "quick_keyed", "quick_plain", "show_card", "card_bare", "card_one", "card_two", "card_two_plain", "card_two_holds", "card_keyed", "card_keyless", "card_marked"}) {
        bindings.Set(id, false);
    }
    for (const char* id : {"time", "health", "mismatch", "card_name", "card_first", "card_words", "card_key", "quick_picture", "quick_count"}) bindings.Set(id, std::string());
    for (const char* id : {"health_share", "health_lost", "weapons_top", "ammo_share", "effects_top"}) bindings.Set(id, 0.0);
    bindings.Set("ammo", NameOf(present::Ammo::Enough));
    bindings.Set("weapons", Ui::UiList{});
    bindings.Set("effects", Ui::UiList{});
    bindings.Set("quick_look", NameOf(present::QuickLook::Idle));
    bindings.Set("quick_color", Ui::UiColor{});
    bindings.Set("quick_key", std::string(kQuickUseKey.name));
    bindings.Set("monsters", Ui::UiList{});
    bindings.Set("status", NameOf(HudStatus::None));
    bindings.Set("skip_key", std::string(kCutsceneSkipKey.name));
    bindings.Set("card_interact_key", std::string(kInteractKey.name));
    bindings.Set("card_tone", std::string("white"));
    return bindings;
}

// ---- Systems.
// The own player's, beside its HP, that the HUD shows.
struct OwnRecords final {
    using ParamFields = K::TypeList<K::Query<K::Read<HeldView>>, K::Query<K::Read<PW::BodyEffects>>, K::Query<K::Read<QuickView>>, K::Res<BadEffect>>;
    K::Query<K::Read<HeldView>> helds;
    K::Query<K::Read<PW::BodyEffects>> effects;
    K::Query<K::Read<QuickView>> quicks;
    K::Res<BadEffect> bad;
};

K::SystemResult DecideHudNow(K::Res<ClientView> sim, K::Res<GamePageState> page, K::Res<GameReadiness> readiness, K::Res<DeparturePhase> departure,
                             K::Res<CutsceneSkip> skip, K::Res<PW::GameRules> rules, K::Query<K::Read<PW::PlayerCombat>> players, K::ResMut<HudShown> shown) {
    const PW::PlayerCombat* own = sim->ownPlayer != 0 ? players.Get<PW::PlayerCombat>(sim->ownPlayer) : nullptr;
    const HudShown now = DecideHud(HudMoment{.covered = readiness->covered,
                                             .page = page->Current().value_or(GamePage::Loading),
                                             .cutscene = departure->cutsceneShows,
                                             .skipOffered = skip->offered,
                                             .mismatch = sim->mismatch.kind != PW::MismatchKind::None,
                                             .connected = sim->connected,
                                             .ended = sim->ended,
                                             .settled = sim->outcome.has_value(),
                                             .there = own != nullptr,
                                             .alive = own != nullptr && own->life == sim::LifeState::Alive,
                                             .respawns = rules->tables.death.after == sim::AfterDeath::Respawn,
                                             .timed = TimeLeft(*sim).has_value()});
    if (!(shown.Read() == now)) shown.Get() = now;
    return {};
}

// The document's bindings, from the last picture of the Sim World (a connection that lags leaves them as they were).
K::SystemResult FillHud(K::Res<HudShown> shown, K::Res<ClientView> sim, K::Res<ClientScreen> screen, K::Res<PW::GameRules> rules, K::Res<ShownInventory> inventory,
                        K::Res<FocusCard> card, K::Res<InterfaceLines> lines, K::Res<WT::ActiveTime> time, K::Query<K::Read<PW::PlayerCombat>, K::Read<PW::CharacterKindId>> players, OwnRecords records,
                        K::Res<RemoteView> remote, LivingMonsters monsters, K::Local<present::HealthLoss> loss, K::Query<K::Write<Ui::UiBindings>> roots) {
    auto root = roots.GetMut<Ui::UiBindings>(kHud);
    if (!root) return {};
    const present::HudSettings& settings = screen->presentation->hud;
    const HudShown& show = *shown;
    Ui::UiBindings bindings = EmptyHud();
    bindings.Set("show_crosshair", show.crosshair);
    bindings.Set("show_skip", show.skip);
    const bool dead = show.status == HudStatus::Respawn || show.status == HudStatus::Over;
    bindings.Set("status", NameOf(show.status));
    bindings.Set("show_status", show.status != HudStatus::None && !dead);
    bindings.Set("show_dead", dead);
    if (show.status == HudStatus::Mismatch) bindings.Set("mismatch", MismatchText(lines->lines, sim->mismatch));
    if (const auto left = TimeLeft(*sim); left && show.time) {
        bindings.Set("show_time", true);
        bindings.Set("time", present::ClockText(*left));
        bindings.Set("time_short", settings.time && std::chrono::duration<double>(*left).count() <= settings.time->shortSeconds);
    }
    const PW::PlayerCombat* own = players.Get<PW::PlayerCombat>(sim->ownPlayer);
    const PW::CharacterKindId* kind = players.Get<PW::CharacterKindId>(sim->ownPlayer);
    if (own != nullptr) loss->Observe(own->lives, own->hp, static_cast<double>(time->elapsed) / 1e9, settings.health ? settings.health->lostSeconds : 0.0);
    const std::uint32_t whole = kind != nullptr ? PW::KindOf(*rules, *kind).stats.maximumHp : 0;
    const bool low = settings.health && own != nullptr && kind != nullptr && present::IsLow(*settings.health, own->hp, whole);
    if (show.health && own != nullptr && kind != nullptr) {
        bindings.Set("show_health", true);
        bindings.Set("health", std::to_string(sim::DisplayPoints(own->hp)));
        bindings.Set("health_share", static_cast<double>(present::HealthFraction(own->hp, whole)));
        bindings.Set("health_low", low);
        if (settings.health && loss->Before()) bindings.Set("health_lost", static_cast<double>(present::HealthFraction(*loss->Before(), whole)));
    }
    if (const PW::BodyEffects* body = records.effects.Get<PW::BodyEffects>(sim->ownPlayer); body != nullptr && show.effects && settings.effects) {
        SetEffects(bindings, *body, *sim, *rules, *settings.effects);
    }
    if (const QuickView* quick = records.quicks.Get<QuickView>(sim->ownPlayer); quick != nullptr && show.quick) {
        SetQuick(bindings, *quick, *rules, screen->presentation->itemLooks, low);
    }
    const HeldView* held = records.helds.Get<HeldView>(sim->ownPlayer);
    if (show.card && own != nullptr) {
        const std::optional<BadEffect::Got>& got = records.bad->last;
        const bool told = got && settings.effects && static_cast<double>(time->elapsed - got->at) / 1e9 < settings.effects->toldSeconds;
        SetCard(bindings, *card, held, *own, *sim, lines->lines, settings.weapons, told ? rules->effects[got->effect].name.text : std::string());
    }
    if (show.weapons && settings.weapons) SetWeapons(bindings, inventory->inventory, held, *sim, *rules, *settings.weapons);
    if (show.names) bindings.Set("monsters", MonsterBars(*remote, monsters, *rules));
    if (!(root.Read().values == bindings.values)) root.Get() = std::move(bindings);
    return {};
}

// The ring around the crosshair: the interaction key's hold as far as it has come, else the item used, else the held
// weapon's reload.
struct ShownRing final {
    enum class Of : std::uint8_t { Reload, Use, Hold };
    Of of = Of::Reload;
    std::optional<double> done;
    friend bool operator==(const ShownRing&, const ShownRing&) = default;
};
K::SystemResult ShowRing(K::Res<HudShown> shown, K::Res<FocusCard> card, K::Res<ClientView> sim, K::Res<ClientScreen> screen, K::Query<K::Read<HeldView>> helds,
                         K::Query<K::Read<PW::ItemUse>> uses, K::Local<ShownRing> last, K::Query<K::Write<R::Shape2d>> shapes) {
    const std::optional<present::FocusCardSettings::Ring>& look = screen->presentation->focusCard.ring;
    ShownRing now;
    if (shown->card && look) {
        const HeldView* held = helds.Get<HeldView>(sim->ownPlayer);
        const PW::ItemUse* use = uses.Get<PW::ItemUse>(sim->ownPlayer);
        if (card->hold) {
            now = {ShownRing::Of::Hold, *card->hold};
        } else if (use != nullptr && use->Using()) {
            now = {ShownRing::Of::Use, UseDone(*use, sim->tick)};
        } else if (held != nullptr) {
            now.done = ReloadDone(*held, *sim);
        }
    }
    if (now == *last) return {};
    if (auto shape = shapes.GetMut<R::Shape2d>(kHoldRing)) {
        const auto color = [&]() -> const std::array<float, 3>& {
            switch (now.of) {
            case ShownRing::Of::Hold: return look->holdColor;
            case ShownRing::Of::Use: return look->useColor;
            case ShownRing::Of::Reload: break;
            }
            return look->reloadColor;
        };
        shape.Get() = now.done ? ProgressRing(*look, color(), static_cast<float>(*now.done)) : R::Shape2d{};
    }
    *last = now;
    return {};
}

// The HUD camera sees the document's canvas as its layout fits it in this window, so that a shape is a circle and as large
// beside the document's blocks in every window.
K::SystemResult FitHudCamera(K::Query<K::Read<Ui::UiRootState>> roots, K::Query<K::Write<C::Projection>> projections) {
    const auto* root = roots.Get<Ui::UiRootState>(kHud);
    if (root == nullptr) return {};
    const auto canvas = Ui::CanvasFitOf(*root);
    auto projection = projections.GetMut<C::Projection>(kHudCamera);
    if (!canvas || !projection) return {};
    const auto& seen = std::get<C::ScalingFixed>(std::get<C::OrthographicProjection>(projection.Read()).scalingMode);
    if (seen.width == canvas->size.x && seen.height == canvas->size.y) return {};
    std::get<C::OrthographicProjection>(projection.Get()).scalingMode = C::ScalingFixed{canvas->size.x, canvas->size.y};
    return {};
}

// The HUD camera draws the shapes and the labels over the heads while they show; the documents it draws whatever it sees.
K::SystemResult CoverHud(K::Res<HudShown> shown, K::Query<K::Write<R::RenderLayers>> cameras) {
    const std::uint32_t mask = (shown->shapes ? 1U << kHudLayer : 0U) | (shown->names ? 1U << kNameLayer : 0U);
    auto layers = cameras.GetMut<R::RenderLayers>(kHudCamera);
    if (layers && layers.Read().mask != mask) layers->mask = mask;
    return {};
}

} // namespace

void BuildHudView(O::WorldSetup& setup, K::OrderTarget tracked) {
    K::Registrar& r = setup.Registrar();
    r.Resource<HudShown>({.name = "object_fps_pvp.HudShown"});
    r.Resource<HudDocument>({.name = "object_fps_pvp.HudDocument"});
    r.AddSystem<&DecideHudNow>(InUpdate(std::string(DecideHudSystem::kName), {RunCutsceneSystem{}, std::move(tracked)}));
    r.AddSystem<&FillHud>(InUpdate("object_fps_pvp.FillHud", {DecideHudSystem{}, PromptFocusSystem{}, FollowBadEffectSystem{}}));
    r.AddSystem<&ShowRing>(InUpdate("object_fps_pvp.ShowRing", {DecideHudSystem{}}));
    r.AddSystem<&FitHudCamera>(InUpdate("object_fps_pvp.FitHudCamera"));
    r.AddSystem<&CoverHud>(InUpdate("object_fps_pvp.CoverHud", {DecideHudSystem{}}));
}

void PrepareHudView(K::World& world) {
    world.SetResource(HudShown{});
    HudDocument hud{world.ResourceMut<WA::AssetRequests>()->Load<Ui::UiAsset>(A::AssetId("object_fps_pvp.ui.hud"))};
    Ui::UiRoot root;
    root.document = hud.document;
    root.canvas = "hud";
    root.camera = kHudCamera;
    root.order = -1;  // under the pages (kOverlay's is 0)
    root.acceptsInput = false;
    world.Insert(kHud, std::move(root));
    world.Insert(kHud, Ui::UiRootState{});
    world.Insert(kHud, EmptyHud());
    world.SetResource(std::move(hud));
}

} // namespace object_fps_pvp::client
