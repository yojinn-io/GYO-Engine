#pragma once

#include "item_editor/Error.hpp"
#include "item_editor/ItemRecord.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// gyo.item_db, the item editor's own document: one item database, its records in the author's order. The editor owns
// the format; AssetBuilder reads it and writes what a game reads (for object_fps_pvp: items/items.json and one
// items/<id>/item.json each). Nothing here knows the game or a catalog.
//
//   {
//     "schema": "gyo.item_db",
//     "version": 1,
//     "items": [
//       {
//         "id": "nail_ammo",
//         "name": "釘",
//         "slots": [
//           "pocket",
//           "pack"
//         ],
//         "stack": 60,
//         ...
//       }
//     ]
//   }
namespace item_editor {

inline constexpr std::string_view kFormat = "gyo.item_db";
inline constexpr std::uint64_t kVersion = 1;

// The rules a document keeps on its own (no file is opened): every id not empty and one record each, every value of
// its field's form (SetField). InvalidDocument naming the first value that breaks one, as items[2].color. A weapon's
// reference is the database's to resolve: it means a file only against the document's content path (ItemDatabase).
[[nodiscard]] Result<void> CheckItemDocument(std::span<const ItemFields> items);

// The text of version 1: Json::Writer's two-space indentation, a record's members in the order of Fields() after its
// id, a missing optional field left out, numbers in the shortest form that reads back as the same double.
// InvalidDocument for records CheckItemDocument refuses, or a text that is not UTF-8.
[[nodiscard]] Result<std::string> ItemDocumentText(std::span<const ItemFields> items);

// InvalidDocument for text that is not version 1 with exactly its members, or breaks CheckItemDocument.
[[nodiscard]] Result<std::vector<ItemFields>> ParseItemDocument(std::string_view text);

} // namespace item_editor
