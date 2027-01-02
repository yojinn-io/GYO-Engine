#pragma once

// The raw material of the game's content as the editor is told of it (tools-assets declaration 6.2): of each kind where its
// files are, what they are registered as, and what goes with them.

#include "object_fps_pvp/data/Words.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

// {owner}: the folder a set shares; {file}: a file's name; {name}: what tells its id from the others'.
struct AssetPlace final {
    std::string path;
    std::string id;
};

struct AssetEvent final {
    std::string event;
    data::Words label;
    std::optional<data::Words> help;
    bool once = false;
    std::string at{}; // of one that is of no clip: the row of the clip set it is shown with
};

// What a model of a kind has to be (the game refuses it otherwise), and what it should have.
struct ModelRules final {
    struct Node final {
        std::string name;
        data::Words without;
    };

    bool unscaled = true;
    bool bones = false;
    bool front = false; // it faces +Z
    std::optional<double> groundMetres{}; // how near to 0 its lowest point is
    std::vector<Node> nodes{};
};

// Those that name an asset a check reads, in the order they are read.
enum class CheckedWith : std::uint8_t { Characters, Scenes };

struct AssetKind final {
    // Where the clips' moments are, and which there are.
    struct Markers final {
        AssetPlace place;
        std::vector<AssetEvent> events;
    };
    struct Sounds final {
        AssetPlace place;
        std::vector<std::string> groups;
        // Those no clip has: the game says when.
        std::vector<AssetEvent> events;
        // The file whose members name the markers and the sounds.
        std::string from;
        std::string markersMember;
        std::string soundsMember;
    };

    std::string name;
    data::Words label;
    std::optional<data::Words> help{}; // said of each of the kind
    std::string holds; // "model", "clips", "sound"
    std::optional<data::Words> owner{};
    AssetPlace place;
    bool canAdd = true;
    // What LoadGameContent reads it with, and so a check; nullopt: nothing there does. The editor is not told.
    std::optional<CheckedWith> checkedWith{};
    std::optional<AssetPlace> pictures{};
    std::optional<ModelRules> rules{};
    // The kinds its clips are played on, all at once.
    std::vector<std::string> moves{};
    std::optional<Markers> markers{};
    std::optional<Sounds> sounds{};
};

// The kind of the models a scene's props are drawn as.
inline constexpr std::string_view kPropModel = "prop";

[[nodiscard]] const std::vector<AssetKind>& AssetKinds();
// Whether an asset is written as one of a kind without an owner is, its id and its path both.
[[nodiscard]] bool IsOfKind(std::string_view kind, std::string_view id, std::string_view path);
// A file that is written as one of a kind is, or one of those that go with it.
[[nodiscard]] bool IsAssetFile(std::string_view path);
// What a check reads it with where something uses it (AssetKind::checkedWith).
[[nodiscard]] std::optional<CheckedWith> CheckedWithOf(std::string_view path);

} // namespace object_fps_pvp::world
