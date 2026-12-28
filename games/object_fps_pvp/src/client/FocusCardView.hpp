#pragma once

// The focus card's content and the interaction key's answer at the Client (action-face declaration 2.3). Both read the
// ActionFace the picture carries of the thing looked at, never what kind of thing it is.
//
// Frame:
//   Main/Update   PromptFocus  the focus card: the face's line and its info line (before ShowFocusCard)
//                 UseFocus     E pressed at it: the page it opens, a way out used, a search asked

#include "client/ClientExchange.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <optional>
#include <string_view>

namespace object_fps_pvp::client {

// Frame World: what the focus (FocusCard::target) says of itself, as of the last picture; none: nothing to do there.
struct FocusFace final {
    static constexpr bool kInSummary = false;
    std::optional<ActionFace> face;
};

// Frame World: the types (in every screen, with the other Frame types; the interface's texts too), the prompt's System, and
// the key's (the game screen).
void RegisterFocusCardTypes(O::WorldSetup& setup);
void BuildFocusPrompt(O::WorldSetup& setup);
// Apart, for its place among the Systems that ask for a page: of two in one frame the one registered later has it (kernel
// DI-KS 5). After those that pause the game; before the inventory's.
void BuildFocusUse(O::WorldSetup& setup);

// Frame World, the exchange in: a picture's focus and its face.
void ApplyFocus(K::World& world, const WorldSnapshot& snapshot);

// The two as order targets.
struct PromptFocusSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.PromptFocus";
};
struct UseFocusSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.UseFocus";
};

} // namespace object_fps_pvp::client
