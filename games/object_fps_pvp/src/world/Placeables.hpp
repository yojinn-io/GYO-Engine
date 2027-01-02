#pragma once

// The scene kinds as the level editor is told of them (tools-level-objects declaration 3.3): what each is called, how it is
// drawn and placed, and its fields. Told apart from SceneKind, which is what the game does with an object; GameKinds has
// both of every kind.

#include "world/SceneFields.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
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

// A way through places that an object of the kind takes from where it is, for the editor to draw. Each is the way to a
// field, as a When's.
struct PlaceableRoute final {
    // The list of its places: of each, its position field.
    std::string points;
    // The choice that says what it does at the last, and the value for back to where it is and round again.
    std::string loop;
    std::string loopValue;
    // The boolean that is turned on as one begins to draw it: without it the way is not taken.
    std::string on;
    // Without a way: how far from where it is it goes about.
    std::string radius;
};

struct Placeable final {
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
    std::optional<PlaceableRoute> route{};
    // Number fields, each how far from where it is something of it reaches: the editor draws a ring as wide.
    std::vector<std::string> rings{};
};

// Each is where its kind's fields are (Doors.cpp, Targets.cpp, Pickups.cpp, Fixtures.cpp, Monsters.cpp,
// PortalScene.cpp, Areas.cpp, PlacedSounds.cpp, Props.cpp).
[[nodiscard]] Placeable PlaceableDoor();
[[nodiscard]] Placeable PlaceableTarget();
[[nodiscard]] Placeable PlaceablePickup();
[[nodiscard]] Placeable PlaceableMerchant();
[[nodiscard]] Placeable PlaceableStash();
[[nodiscard]] Placeable PlaceableDeploy();
[[nodiscard]] Placeable PlaceableExtract();
[[nodiscard]] Placeable PlaceableChest();
[[nodiscard]] Placeable PlaceableMonster();
[[nodiscard]] Placeable PlaceablePortalShell();
[[nodiscard]] Placeable PlaceablePortalRoom();
[[nodiscard]] Placeable PlaceableSwitch();
[[nodiscard]] Placeable PlaceableArea();
[[nodiscard]] Placeable PlaceableSound();
[[nodiscard]] Placeable PlaceableSoundArea();
[[nodiscard]] Placeable PlaceableProp();

// One of the game's own kinds. Both must be said, so a kind is not left out of the editor unseen; nullopt: the editor is
// not told of it, shows its objects as they are and places none.
struct GameKind final {
    GameKind(SceneKind kind, std::optional<Placeable> placeable) : scene(std::move(kind)), editor(std::move(placeable)) {}

    SceneKind scene;
    std::optional<Placeable> editor;
};

// In registration order (SceneKinds.cpp); SceneKinds is their scene part.
[[nodiscard]] const std::vector<GameKind>& GameKinds();

} // namespace object_fps_pvp::world
