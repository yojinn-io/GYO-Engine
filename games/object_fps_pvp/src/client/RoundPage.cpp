#include "client/RoundPage.hpp"

#include "client/ControlsState.hpp"
#include "client/DepartureView.hpp"
#include "client/Overlay.hpp"
#include "client/Pages.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/present/UiLines.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"

#include "engine/ui/UiAsset.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

namespace K = GYO::Kernel;
namespace SM = GYO::Engine::StateMachine;
namespace Ui = GYO::Engine::Ui;
namespace WA = GYO::Engine::WorldAsset;

namespace {

constexpr std::string_view kCanvas = "round";
constexpr std::string_view kList = "round_items";

// The rows the page's list shows, as its document says (max_items; 1: the document has no such list).
std::size_t PageRows(const Ui::UiAsset* asset) {
    const Ui::UiCanvas* canvas = asset != nullptr ? Ui::FindCanvas(*asset->document, kCanvas) : nullptr;
    if (canvas == nullptr) return 1;
    for (const Ui::UiElement& element : canvas->children) {
        if (element.id == kList) return std::max<std::size_t>(element.maxItems, 1);
    }
    return 1;
}

// Each item as a line, what is inside it below it, set in.
void AddLines(const std::span<const world::CarriedItem> items, const std::vector<sim::ItemDefinition>& definitions, const present::UiLines& lines,
              const std::string& indent, std::vector<std::string>& into) {
    for (const world::CarriedItem& item : items) {
        into.push_back(indent + present::ItemLabel(lines, present::ItemName(definitions, item.item), item.rounds, item.count));
        AddLines(item.contents, definitions, lines, indent + "　", into);
    }
}

std::size_t PagesOf(const ReturnedRound& shown) { return (shown.lines.size() + shown.pageRows - 1) / shown.pageRows; }

// The list's page, and the pager where there is more than one.
void SetPage(Ui::UiBindings& bindings, const ReturnedRound& shown) {
    Ui::UiList rows;
    const std::size_t first = shown.page * shown.pageRows;
    for (std::size_t i = first; i < std::min(first + shown.pageRows, shown.lines.size()); ++i) {
        Ui::UiListItem row;
        row.fields["line"] = shown.lines[i];
        rows.items.push_back(std::move(row));
    }
    bindings.Set(std::string(kList), std::move(rows));
    bindings.Set("round_paged", PagesOf(shown) > 1);
    bindings.Set("round_page", std::to_string(shown.page + 1) + " / " + std::to_string(PagesOf(shown)));
}

// GamePage.Enter.Round: the box, once (the round is taken).
K::SystemResult EnterRound(K::Res<OverlayDocument> overlay, K::Res<WA::AssetView> assets, K::Res<world::GameRules> rules, K::Res<InterfaceLines> lines,
                           K::ResMut<ReturnedRound> returned, OverlayRoots roots) {
    if (!returned.Read().round) return {};
    ReturnedRound& shown = returned.Get();
    shown.pageRows = PageRows(assets->Get(overlay->document));
    const RoundSummary round = *std::exchange(shown.round, std::nullopt);
    AddLines(round.items, rules->items, lines->lines, {}, shown.lines);
    if (shown.lines.empty()) shown.lines.emplace_back("持ち帰った物はありません");
    Ui::UiBindings bindings;
    bindings.Set("title", round.title);
    SetPage(bindings, shown);
    bindings.Set("result", "死亡 " + std::to_string(round.deaths) + " 回。" + round.record);
    PutOverlay(roots, *overlay, std::string(kCanvas), std::move(bindings));
    return {};
}

// 閉じる and Esc: the game. ▲ / ▼: the page before or after, round from the last to the first.
K::SystemResult RoundActions(K::MessageReader<Ui::UiAction> actions, K::Res<ClientControls> controls, K::ResMut<ReturnedRound> returned,
                             K::ResMut<GamePageRequest> page, K::Query<K::Write<Ui::UiBindings>> roots) {
    if (controls->escapePressed) {
        page->Request(GamePage::Playing);
        return {};
    }
    for (const Ui::UiAction* action : actions.Read()) {
        if (action->action == "pvp.round_close") {
            page->Request(GamePage::Playing);
            continue;
        }
        const bool next = action->action == "pvp.round_next";
        if (!next && action->action != "pvp.round_prev") continue;
        ReturnedRound& shown = returned.Get();
        const std::size_t pages = PagesOf(shown);
        if (pages == 0) continue;
        shown.page = (shown.page + (next ? 1 : pages - 1)) % pages;
        if (auto bindings = roots.GetMut<Ui::UiBindings>(kOverlay)) SetPage(bindings.Get(), shown);
    }
    return {};
}

K::SystemResult OpenRound(K::Res<ReturnedRound> returned, K::ResMut<GamePageRequest> page) {
    if (returned->round) page->Request(GamePage::Round);
    return {};
}

} // namespace

void BuildRoundPage(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Resource<ReturnedRound>({.name = "object_fps_pvp.ReturnedRound"});
    r.AddSystem<&EnterRound>(OnState("object_fps_pvp.EnterRound", SM::EnterScheduleName(GamePage::Round)));
    r.AddSystem<&TakeOverlay>(OnState("object_fps_pvp.ExitRound", SM::ExitScheduleName(GamePage::Round)));
    r.AddSystem<&OpenRound>(InUpdate("object_fps_pvp.OpenRound", {}, {SM::InState<GamePage, GamePage::Playing>(), DepartureStaying()}));
    r.AddSystem<&RoundActions>(InUpdate("object_fps_pvp.RoundActions", {}, {SM::InState<GamePage, GamePage::Round>()}));
}

} // namespace object_fps_pvp::client
