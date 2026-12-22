#include "client/RoundPage.hpp"

#include "client/ControlsState.hpp"
#include "client/Overlay.hpp"
#include "client/Pages.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/present/UiLines.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

namespace K = GYO::Kernel;
namespace SM = GYO::Engine::StateMachine;
namespace Ui = GYO::Engine::Ui;

namespace {

// The rows of the page's list ("round_items": its max_items); more items than that end in a row that counts the rest.
constexpr std::size_t kRoundRows = 14;

// Each item as a line, what is inside it below it, set in.
void AddLines(const std::span<const world::CarriedItem> items, const std::vector<sim::ItemDefinition>& definitions, const present::UiLines& lines,
              const std::string& indent, std::vector<std::string>& into) {
    for (const world::CarriedItem& item : items) {
        into.push_back(indent + present::ItemLabel(lines, present::ItemName(definitions, item.item), item.rounds, item.count));
        AddLines(item.contents, definitions, lines, indent + "　", into);
    }
}

Ui::UiList ItemRows(const RoundSummary& round, const std::vector<sim::ItemDefinition>& definitions, const present::UiLines& lines) {
    std::vector<std::string> texts;
    AddLines(round.items, definitions, lines, {}, texts);
    if (texts.empty()) texts.emplace_back("持ち帰った物はありません");
    if (texts.size() > kRoundRows) {
        const std::size_t rest = texts.size() - (kRoundRows - 1);
        texts.resize(kRoundRows - 1);
        texts.push_back("ほか " + std::to_string(rest) + " 点");
    }
    Ui::UiList rows;
    for (std::string& text : texts) {
        Ui::UiListItem row;
        row.fields["line"] = std::move(text);
        rows.items.push_back(std::move(row));
    }
    return rows;
}

// GamePage.Enter.Round: the box, once (the round is taken).
K::SystemResult EnterRound(K::Res<OverlayDocument> overlay, K::Res<world::GameRules> rules, K::Res<InterfaceLines> lines,
                           K::ResMut<ReturnedRound> returned, OverlayRoots roots) {
    if (!returned.Read().round) return {};
    const RoundSummary round = *std::exchange(returned->round, std::nullopt);
    Ui::UiBindings bindings;
    bindings.Set("title", round.title);
    bindings.Set("round_items", ItemRows(round, rules->items, lines->lines));
    bindings.Set("result", "死亡 " + std::to_string(round.deaths) + " 回。" + round.record);
    PutOverlay(roots, *overlay, "round", std::move(bindings));
    return {};
}

K::SystemResult CloseRound(K::MessageReader<Ui::UiAction> actions, K::Res<ClientControls> controls, K::ResMut<GamePageRequest> page) {
    bool close = controls->escapePressed;
    for (const Ui::UiAction* action : actions.Read()) close = close || action->action == "pvp.round_close";
    if (close) page->Request(GamePage::Playing);
    return {};
}

} // namespace

void BuildRoundPage(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Resource<ReturnedRound>({.name = "object_fps_pvp.ReturnedRound"});
    r.AddSystem<&EnterRound>(OnState("object_fps_pvp.EnterRound", SM::EnterScheduleName(GamePage::Round)));
    r.AddSystem<&TakeOverlay>(OnState("object_fps_pvp.ExitRound", SM::ExitScheduleName(GamePage::Round)));
    r.AddSystem<&CloseRound>(InUpdate("object_fps_pvp.CloseRound", {}, {SM::InState<GamePage, GamePage::Round>()}));
}

} // namespace object_fps_pvp::client
