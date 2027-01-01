#include "client/FocusCardView.hpp"

#include "client/ControlsState.hpp"
#include "client/DepartureView.hpp"
#include "client/InventoryScreen.hpp"
#include "client/MerchantVisit.hpp"
#include "client/Pages.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "world/Overloaded.hpp"

#include "engine/state_machine/StateMachine.hpp"

#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace object_fps_pvp::client {

namespace SM = GYO::Engine::StateMachine;

namespace {

// Frame World, Main/Update: the card says what the focus's face does. Without its action's line it says nothing, the name
// neither (focus-card declaration 3.3: a line not written does not show).
K::SystemResult PromptFocus(K::Res<FocusFace> focus, K::Res<InterfaceLines> lines, K::ResMut<FocusCard> card) {
    FocusCard::Said said;
    const auto row = [&](const present::UiLine line, const bool keyWorks, const std::vector<present::Filled>& values) {
        if (std::optional<std::string> words = present::Say(lines->lines, line, values)) said.rows.push_back({std::move(*words), keyWorks});
    };
    if (const std::optional<ActionFace>& face = focus->face; face && face->line) row(*face->line, face->keyWorks, face->values);
    if (!said.rows.empty()) {
        const ActionFace& face = *focus->face;
        if (face.hold) row(face.hold->fits ? present::UiLine::PickupHold : present::UiLine::PickupFull, face.hold->fits, {});
        if (face.about) {
            said.name = present::ItemLabel(lines->lines, face.about->name, 0, face.about->count.value_or(0));
            said.holds = face.about->holds;
        }
    }
    if (!(card.Read().said == said)) card->said = std::move(said);
    return {};
}

// Playing, the own player not set off: E pressed at the focus (at a container on the ground the key let go before its hold:
// ClientControls::interactPressed). The Match judges the press on its own; here is only what this Client does of it.
// A way out: the inventory and going out exclude each other (the user's rule), so OpenInventory opens none until the
// authority has answered; nor is an E at something to search kept that was not answered before it: a press at the way out
// that came to nothing would open the page over a player who is trying to leave.
K::SystemResult UseFocus(K::ResMut<ClientControls> controls, K::Res<FocusCard> card, K::Res<FocusFace> focus, K::ResMut<Opened> opened,
                         K::ResMut<MerchantVisit> visit, K::ResMut<GamePageRequest> page) {
    if (!controls.Read().interactPressed || !card->target || !focus->face) return {};
    std::visit(PW::Overloaded{[](const OpensNothing&) {},
                              [&](const OpensContainer& searched) {
                                  ++controls->searchesAsked;
                                  opened->things = {searched.container};
                              },
                              [&](const OpensTalk& talk) {
                                  visit.Get() = MerchantVisit{talk.merchant, 0, std::nullopt, {}};
                                  page->Request(GamePage::Talk);
                              },
                              [&](const OpensStash&) { page->Request(GamePage::Stash); },
                              [&](const OpensQuests&) { page->Request(GamePage::Quests); },
                              [&](const OpensWayOut&) {
                                  ++controls->exitsAsked;
                                  opened->things.clear();
                              }},
               focus->face->opens);
    return {};
}

} // namespace

void RegisterFocusCardTypes(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Resource<FocusCard>({.name = "object_fps_pvp.FocusCard"});
    r.Resource<FocusFace>({.name = "object_fps_pvp.FocusFace"});
    r.Resource<InterfaceLines>({.name = "object_fps_pvp.InterfaceLines"});
}

void BuildFocusPrompt(O::WorldSetup& setup) { setup.Registrar().AddSystem<&PromptFocus>(InUpdate(std::string(PromptFocusSystem::kName))); }

void BuildFocusUse(O::WorldSetup& setup) {
    setup.Registrar().AddSystem<&UseFocus>(
        InUpdate(std::string(UseFocusSystem::kName), {ForgetOpenedSystem{}}, {SM::InState<GamePage, GamePage::Playing>(), DepartureStaying()}));
}

void ApplyFocus(K::World& world, const WorldSnapshot& snapshot) {
    FocusCard& card = *world.ResourceMut<FocusCard>();
    if (card.target != snapshot.focus) card.target = snapshot.focus;
    world.SetResource(FocusFace{snapshot.face});
}

} // namespace object_fps_pvp::client
