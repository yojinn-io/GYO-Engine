#pragma once

// The controls as the game screen's Frame World keeps them (a Resource: ReadControls writes it each frame in
// Main/PreUpdate, the pages' Systems read what was pressed).

#include "object_fps_pvp/present/Controls.hpp"

#include "engine/kernel/Kernel.hpp"

#include <cstdint>

namespace object_fps_pvp::client {

struct ClientControls final {
    static constexpr bool kInSummary = false;
    present::Controls controls;
    present::InteractHold hold;  // E at a container on the ground: tapped or held
    // This frame asks for the pause: it gave the pointer back (Esc, the window's focus lost), or without the pointer Esc
    // was pressed or the window lost its focus.
    bool pauseAsked = false;
    // This frame's E while the game had the pointer (an interaction: the Match is sent it too; at a container on the ground
    // the tap, as the key is let go), its Esc, its Tab (the
    // inventory's: inventory-i4-ui declaration 4.1) and its X (the inventory's too: the item selected dropped).
    bool interactPressed = false;
    bool escapePressed = false;
    bool tabPressed = false;
    // This frame's press of the developer console's key (kConsoleKey, DeveloperConsole.hpp).
    bool consolePressed = false;
    bool discardPressed = false;
    // How often E was pressed at a way out (a gate, an extraction point: the picture's focus at the press), this one too.
    std::uint32_t exitsAsked = 0;
    // How often a search was to stop (StopUnseenSearch; StepInput::stopsAsked).
    std::uint32_t stopsAsked = 0;
    // How often E was pressed at something to search (Opened), this one too.
    std::uint32_t searchesAsked = 0;
    bool focused = true;  // the window had the focus last frame
    // The life the view was turned to (a new life faces its spawn's yaw).
    std::uint32_t facedLife = 0;
    GYO::Kernel::EntityId facedPlayer = 0;
    // The own player is seen this frame, alive, and the view is its life's. Else these controls are nobody's (none seen
    // yet, or the old life's while the authority may have begun the next): the steps are given none of them.
    bool ownLife = false;
};

} // namespace object_fps_pvp::client
