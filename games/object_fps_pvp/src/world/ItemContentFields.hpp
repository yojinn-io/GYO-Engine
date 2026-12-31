#pragma once

// How the game's content names an item: its id, and the state it must name with it: a weapon with a magazine its rounds
// (an empty one too) and an item that stacks its count; neither names the other's, not even as 0. A pickup point's and a
// merchant's item (PickupContent) has one number of each, a loot table's entry (LootItem) a span.

#include "data/FieldTable.hpp"
#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/ItemTables.hpp"
#include "object_fps_pvp/world/LootTables.hpp"
#include "sim/Records.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>

namespace object_fps_pvp::world {

// An item by its id, as a field of any content names one: the item table's index. Tables has the item tables as items.
template <typename Tables>
[[nodiscard]] auto ItemNamed() {
    return [](const std::string& id, const std::string& at, const Tables& tables) {
        const std::optional<std::uint32_t> definition = FindItem(tables.items, id);
        if (!definition) throw std::runtime_error(at + " '" + id + "' is no item's id");
        return *definition;
    };
}

// Tables has the item tables as items.
template <typename Content, typename Tables>
[[nodiscard]] data::FieldTable<Content, Tables> ItemContentFields() {
    constexpr bool spans = std::is_same_v<decltype(Content::rounds), LootRange>;
    const auto magazine = [](const Content& read, const Tables& tables) {
        const sim::WeaponRules* weapon = BaseWeaponRules(tables.items, Item{read.definition});
        return weapon != nullptr && weapon->magazine.has_value();
    };
    const auto stacks = [](const Content& read, const Tables& tables) { return tables.items.items[read.definition].stack.has_value(); };
    // What an item takes has no gaps, so a span whose two ends it takes is taken whole.
    const auto refused = [](const Content& read, const Tables& tables) -> std::optional<std::string> {
        std::string reason;
        const auto takes = [&](const std::uint32_t rounds, const std::uint32_t count) {
            return PlanInstance(tables.items, read.definition, rounds, count, reason).has_value();
        };
        if constexpr (spans) {
            if (takes(read.rounds.least, read.count.least) && takes(read.rounds.most, read.count.most)) return std::nullopt;
        } else {
            if (takes(read.rounds, read.count)) return std::nullopt;
        }
        return reason;
    };

    data::FieldTable<Content, Tables> fields;
    fields.Reference("item", &Content::definition, {"アイテム", "Item"}, sim::ItemFiles(), ItemNamed<Tables>())
        .Help({"どのアイテムか", "Which item"});
    const auto number = [&](const char* name, auto member, data::Words label, data::Words help, const std::int64_t least, const std::string& refusal) {
        const data::FieldRange range{.min = static_cast<double>(least), .max = data::kMostUnsigned32};
        if constexpr (spans) {
            fields.Span(name, member, std::move(label), {.range = range, .initial = {least, least}, .refusal = refusal});
        } else {
            fields.Integer(name, member, std::move(label), least, range, refusal);
        }
        fields.Help(std::move(help));
    };
    number("rounds", &Content::rounds, {"弾", "Rounds"},
           spans ? data::Words{"弾倉に入っている弾の数。2 つの数が違えば、その間のどれかになります", "The rounds in its magazine: with two numbers, any from the one to the other"}
                 : data::Words{"弾倉に入っている弾の数。0 なら空です", "The rounds in its magazine. 0: it is empty"},
           0, "is not a whole number of 32 bits");
    fields.When("item.weapon.rules.magazine", magazine, "rounds for an item without a magazine");
    number("count", &Content::count, {"個数", "Count"},
           spans ? data::Words{"一度に出る数。2 つの数が違えば、その間のどれかになります。アイテムの「重ねられる数」まで", "How many come out at once: with two numbers, any from the one to the other. At most the item's Stack"}
                 : data::Words{"いくつか。アイテムの「重ねられる数」まで", "How many, up to the item's Stack"},
           1, "is not from 1 to the item's stack");
    fields.When("item.stack", stacks, "count for an item that does not stack");
    fields.Rule("rounds", {"弾倉に入る数を超えています", "More rounds than the magazine holds"}, [=](const Content& read, const Tables& tables) {
        return magazine(read, tables) ? refused(read, tables) : std::nullopt;
    });
    fields.Rule("count", {"重ねられる数を超えています", "More than the item stacks"}, [=](const Content& read, const Tables& tables) {
        return stacks(read, tables) ? refused(read, tables) : std::nullopt;
    });
    return fields;
}

} // namespace object_fps_pvp::world
