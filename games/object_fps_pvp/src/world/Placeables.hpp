#pragma once

// The scene kinds an author places in the level editor (tools-level-objects declaration 3.3), as it is told of them: what
// each is called, how it is drawn and placed, and its fields. Told apart from SceneKind, which is what the game does with
// an object. For now a kind without these is read and played, and the editor does not know it: nothing says so until every
// kind has its table (declaration 3.2, G2).

#include "world/FieldTable.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace object_fps_pvp::world {

// The box an object is drawn as.
struct PlaceableBox final {
    // A size field, three number fields (width, height, depth), or metres.
    std::variant<std::string, std::array<std::string, 3>, std::array<double, 3>> size;
    // Where in the box the object's position is, each from 0 to 1.
    std::array<double, 3> pivot{};
    // A color field, or a color.
    std::variant<std::string, std::array<double, 3>> color;
};

struct Placeable final {
    // The scene kind's name (SceneKind::name).
    std::string kind;
    Words label;
    // Its picture in the editor, by its name there (tools/editor/docs/game-contract.zh-Hant.md 2.2).
    std::string icon;
    // A new object's id is the first free one from here (world/Scene.hpp: 1 to kMaxSceneObjectId).
    std::uint32_t firstId = 1;
    // The fields that say where it is and which way it faces.
    std::string at;
    std::string yaw;
    PlaceableBox box;
    // Near a wall it turns its back (-Z) to it.
    bool againstWall = false;
    std::vector<FieldNote> fields;
};

// Each is where its kind's fields are (Doors.cpp, Targets.cpp, Pickups.cpp, PortalScene.cpp).
[[nodiscard]] Placeable PlaceableDoor();
[[nodiscard]] Placeable PlaceableTarget();
[[nodiscard]] Placeable PlaceablePickup();
[[nodiscard]] Placeable PlaceablePortalShell();
[[nodiscard]] Placeable PlaceablePortalRoom();

} // namespace object_fps_pvp::world
