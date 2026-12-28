#include "client/HudView.hpp"

#include "client/ClientExchange.hpp"
#include "client/ClientScreen.hpp"
#include "client/DepartureView.hpp"
#include "client/FrameEntities.hpp"
#include "client/GameEnd.hpp"
#include "client/GameReadiness.hpp"
#include "client/InventoryScreen.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/client/Departure.hpp"
#include "object_fps_pvp/present/Hud.hpp"
#include "object_fps_pvp/present/Overhead.hpp"
#include "object_fps_pvp/present/RoundTexts.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"

#include "engine/render/Drawables.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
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
    case GamePage::Settings: return {};
    }
    if (moment.cutscene) return HudShown{.skip = moment.skipOffered};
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
            shown.health = shown.weapons = shown.hurt = shown.names = true;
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

// How much of its reload a held weapon has done at tick, in [0, 1] (none: it does not reload).
std::optional<double> ReloadDone(const HeldView& held, const ClientView& sim) {
    if (held.reloadEndTick == 0 || !held.magazine || sim.stepNanoseconds == 0) return std::nullopt;
    const auto steps = static_cast<double>(sim::TicksFor(held.magazine->reloadSeconds, sim.stepNanoseconds));
    const double left = held.reloadEndTick > sim.tick ? static_cast<double>(held.reloadEndTick - sim.tick) : 0.0;
    return steps > 0.0 ? std::clamp(1.0 - left / steps, 0.0, 1.0) : 1.0;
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

// Every binding of the document, nothing shown.
Ui::UiBindings EmptyHud() {
    Ui::UiBindings bindings;
    for (const char* id : {"show_time", "time_short", "show_health", "health_low", "show_weapons", "show_crosshair", "show_status", "show_dead", "show_skip"}) {
        bindings.Set(id, false);
    }
    for (const char* id : {"time", "health", "mismatch"}) bindings.Set(id, std::string());
    for (const char* id : {"health_share", "health_lost", "weapons_top", "ammo_share"}) bindings.Set(id, 0.0);
    bindings.Set("ammo", NameOf(present::Ammo::Enough));
    bindings.Set("weapons", Ui::UiList{});
    bindings.Set("status", NameOf(HudStatus::None));
    bindings.Set("skip_key", std::string(kCutsceneSkipKey.name));
    return bindings;
}

// ---- Systems.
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
                        K::Res<WT::ActiveTime> time, K::Query<K::Read<PW::PlayerCombat>, K::Read<PW::CharacterKindId>> players, K::Query<K::Read<HeldView>> helds,
                        K::Local<present::HealthLoss> loss, K::Query<K::Write<Ui::UiBindings>> roots) {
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
    if (show.status == HudStatus::Mismatch) bindings.Set("mismatch", MismatchText(sim->mismatch));
    if (const auto left = TimeLeft(*sim); left && show.time) {
        bindings.Set("show_time", true);
        bindings.Set("time", present::ClockText(*left));
        bindings.Set("time_short", settings.time && std::chrono::duration<double>(*left).count() <= settings.time->shortSeconds);
    }
    const PW::PlayerCombat* own = players.Get<PW::PlayerCombat>(sim->ownPlayer);
    const PW::CharacterKindId* kind = players.Get<PW::CharacterKindId>(sim->ownPlayer);
    if (own != nullptr) loss->Observe(own->lives, own->hp, static_cast<double>(time->elapsed) / 1e9, settings.health ? settings.health->lostSeconds : 0.0);
    if (show.health && own != nullptr && kind != nullptr) {
        const std::uint32_t whole = PW::KindOf(*rules, *kind).stats.maximumHp;
        bindings.Set("show_health", true);
        bindings.Set("health", std::to_string(sim::DisplayPoints(own->hp)));
        bindings.Set("health_share", static_cast<double>(present::HealthFraction(own->hp, whole)));
        if (settings.health) {
            bindings.Set("health_low", static_cast<double>(own->hp) <= static_cast<double>(whole) * settings.health->lowShare);
            if (loss->Before()) bindings.Set("health_lost", static_cast<double>(present::HealthFraction(*loss->Before(), whole)));
        }
    }
    if (show.weapons && settings.weapons) SetWeapons(bindings, inventory->inventory, helds.Get<HeldView>(sim->ownPlayer), *sim, *rules, *settings.weapons);
    if (!(root.Read().values == bindings.values)) root.Get() = std::move(bindings);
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
    r.AddSystem<&FillHud>(InUpdate("object_fps_pvp.FillHud", {DecideHudSystem{}}));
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
