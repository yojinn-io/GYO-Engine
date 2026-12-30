#pragma once

// Frame World: the game screen's HUD (assets/object_fps_pvp/ui/pvp_hud.json, on kHud under the pages) and the one place
// that decides which of its blocks show now, for the document and for the blocks drawn as shapes alike.

#include "client/Pages.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"

#include "engine/asset/Handle.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/ui/UiAsset.hpp"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

namespace object_fps_pvp::client {

// What the HUD says in the middle of the screen: why the game is not played now (Respawn, Over: the own player is dead).
enum class HudStatus : std::uint8_t { None, Mismatch, Connecting, Joining, Respawn, Over };

// What decides which blocks show.
struct HudMoment final {
    bool covered = false;      // the loading screen has been shown over the game (before: nothing)
    GamePage page = GamePage::Playing;
    bool cutscene = false;     // the departure's cutscene shows
    bool skipOffered = false;
    bool mismatch = false;     // the content is not the Match's
    bool connected = false;
    bool ended = false;        // the connection ended (its reason is told on the screen the game goes back to)
    bool settled = false;      // the player's round is settled (the Waiting page says what it waits for)
    bool there = false;        // the own player is
    bool alive = false;
    bool respawns = false;     // by the death rules, once dead
    bool timed = false;        // the leg has a limit
};

// Which blocks show (a Resource). shapes: the HUD camera draws its layer (its blocks that are no document's: these
// below, the developer console's outlines); names: the labels over the heads, on a layer of their own.
struct HudShown final {
    static constexpr bool kInSummary = false;
    HudStatus status = HudStatus::None;
    bool time = false;
    bool health = false;
    bool effects = false;      // on the body
    bool quick = false;        // the quick slot's item
    bool weapons = false;
    bool crosshair = false;
    bool skip = false;
    bool shapes = false;
    bool hitMarker = false;
    bool hurt = false;         // the hit's direction and flash
    bool card = false;         // under the crosshair, and the ring around it
    bool names = false;
    friend bool operator==(const HudShown&, const HudShown&) = default;
};
[[nodiscard]] HudShown DecideHud(const HudMoment& moment) noexcept;

// The time left before the leg's limit (none: no limit, or no own player).
[[nodiscard]] std::optional<std::chrono::nanoseconds> TimeLeft(const ClientView& sim);

// The HUD's document (a Resource), waited for with the game's assets.
struct HudDocument final {
    static constexpr bool kInSummary = false;
    GYO::Engine::Asset::Handle<GYO::Engine::Ui::UiAsset> document;
};

// DecideHud as an order target: what reads HudShown runs after it. It runs after the readiness of the frame (tracked).
struct DecideHudSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.DecideHud";
};
void BuildHudView(GYO::Engine::Orchestration::WorldSetup& setup, GYO::Kernel::OrderTarget tracked);
void PrepareHudView(GYO::Kernel::World& world);

} // namespace object_fps_pvp::client
