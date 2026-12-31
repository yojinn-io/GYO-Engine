#pragma once

// What the two halves of the quests' page have alike (client/QuestView.hpp, client/BasketView.hpp): their sentence, what is
// said of a quest's items, its reward, and the player's slots.

#include "object_fps_pvp/client/InventoryView.hpp"
#include "object_fps_pvp/present/UiLines.hpp"
#include "object_fps_pvp/world/ItemTables.hpp"
#include "object_fps_pvp/world/Quests.hpp"

#include "engine/ui/UiRoot.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::client {

// The sentence over the button, and how it is meant.
enum class Tone : std::uint8_t { Plain, Quiet, Good, Bad };
struct Sentence final {
    std::string text;
    Tone tone = Tone::Plain;
};
// Its value in the pages' bindings.
[[nodiscard]] std::string ToneName(Tone tone);
void SetSaid(GYO::Engine::Ui::UiBindings& bindings, const Sentence& sentence);

// An item's name by its id; an id not in the table, the id itself (as present::ItemName).
[[nodiscard]] std::string NameOfItem(const world::ItemTables& tables, std::string_view item);
// How many are missing, by the objectives' order: of one of them in that item's own counter, of more their sum (empty: none is).
[[nodiscard]] std::string ShortText(const present::UiLines& lines, const world::ItemTables& tables, const world::Quest& quest,
                                    std::span<const std::uint32_t> missing);

// What a quest gives, a line each; what does not fit in the lines there are is counted in the last.
inline constexpr std::size_t kQuestRewardRows = 3;
[[nodiscard]] std::vector<std::string> RewardTexts(const present::UiLines& lines, const world::ItemTables& tables, const world::Quest& quest);

// "page / pages" (<name>_page), shown where there is more than one (<name>_paged).
void SetPages(GYO::Engine::Ui::UiBindings& bindings, const std::string& name, std::size_t page, std::size_t pages);
// The lists of the player's slots, the worn containers' pages, and whether none is worn.
void SetOwnSlots(GYO::Engine::Ui::UiBindings& bindings, const InventoryCells& cells, bool wears);

} // namespace object_fps_pvp::client
