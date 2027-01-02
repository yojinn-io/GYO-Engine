#pragma once

#include "editor/foundation/Error.hpp"
#include "editor/foundation/Words.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// What a game says can be put in its maps and what data it has: gyo.game_description, written by the game's program
// (tools/editor/docs/game-contract.zh-Hant.md, section 2, and data-contract.zh-Hant.md). The editor knows no kind of any
// game: what it can place, what it shows and what it checks all come from here.
namespace editor {

enum class FieldType : std::uint8_t {
    Number = 1,
    Integer,
    Angle,
    Boolean,
    Text,
    Id,
    Choice,
    Position,
    Size,
    Color,
    Reference,
    Group,
    List,
    OneOf, // the shared fields and those of exactly one case, in one object
    Span,  // [least, most], whole numbers
    Line,  // {"line", "text"}: a line said to the player, and its id
    Mark,  // only true
    Raw,   // shown as written; a type this editor does not know is one
};

struct Choice final {
    std::string value;
    LocalText label;
};

struct Case;

// A step of the way a Field::when or a route's member goes: a member, and where the record is that its value names.
struct Step final {
    std::string member;
    std::string list; // empty: the value is an object, or the last step
    bool byFile = false;
    bool operator==(const Step&) const = default;
};

struct Field final {
    std::string name;
    FieldType type = FieldType::Raw;
    LocalText label;
    LocalText help;
    std::string unit;
    bool optional = false;
    // Boolean, an optional one: what the game takes where it is not written. None: it is not said.
    std::optional<bool> unwritten;
    // The value a new one starts with, as JSON text.
    std::optional<std::string> initial;
    // Number, Integer, Angle, both of a Span; of a List how many. above itself is not taken.
    std::optional<double> min;
    std::optional<double> max;
    std::optional<double> above;
    bool nonzero = false;
    // Number, Angle: it is changed by buttons, from one multiple of this to the next, and not typed but in a table. An
    // Angle's divides a turn.
    std::optional<double> step;
    // Number: how many decimals the value may have, however it is written.
    std::optional<std::uint64_t> decimals;
    // Text, Id, a Line's text.
    std::optional<std::uint64_t> minBytes;
    std::optional<std::uint64_t> maxBytes;
    std::vector<Choice> choices;
    // Reference: the list its id is in, or whose index has the file it names.
    std::string list;
    bool byFile = false;
    // Reference to a sound: the fields beside it that say how loud it is played, and of which of the SoundGroups it is.
    struct Listen final {
        std::string volume;
        std::string group;
    };
    std::optional<Listen> listen;
    // Group; OneOf: the shared ones; List: one alone, without a name, that says what each of it is.
    std::vector<Field> fields;
    // List of a Group: the field no two may have the same. List of a Group or OneOf: the field that is a weight.
    std::string unique;
    std::string chances;
    // OneOf.
    std::vector<Case> cases;
    // Line: how the id of a new one is written, "item.{id}.name".
    std::string line;
    std::optional<std::uint64_t> lineMaxBytes;
    // The field is there only if this way, from the object it is in, leads to something. Empty: always.
    std::vector<Step> when;
};

// What a OneOf can be: it is this one when the field by is there.
struct Case final {
    std::string by;
    LocalText label;
    std::vector<Field> fields;
};

using Three = std::array<double, 3>;

// The box a thing is shown as. Its size: one size field, three number fields (width, height, depth) or fixed. Where the
// position is in it: 0 to 1 along each side. Its color: a field, or fixed.
struct Box final {
    std::variant<std::string, std::array<std::string, 3>, Three> size;
    Three pivot{};
    std::variant<std::string, Three> color;
};

// The largest id a scene's object can have (the scene format, section 2).
inline constexpr std::uint64_t kMaxObjectId = 99'999;

// What happens to a kind's things, and what they can be asked to do: a scene's object names both.
struct KindEvent final {
    std::string name;
    LocalText label;
};
struct KindAction final {
    std::string name;
    LocalText label;
    bool usedOnly = false; // someone has to use the thing: it follows from kUsedEvent only, one of them from one
};
inline constexpr std::string_view kUsedEvent = "used";
// Of a kind that is on or off the first actions are these: turn over, turn on, turn off.
inline constexpr std::size_t kOnOffActions = 3;

// The points a kind's things go to from where they stand, which are drawn on the map. Its members are ways as a Field::when
// is; but for the radius they stay in the thing's own data.
struct RouteFields final {
    std::string points; // a List of a Group, whose first Position is where the point is
    std::string at;     // that Position
    std::optional<std::size_t> most;
    std::string loop;   // a Choice: with this value the last point leads to the start, with any other one goes back
    std::string loopValue;
    std::string on;           // a Boolean: whether it is gone at all
    std::vector<Step> radius; // a number: how far about the start one goes that has no points
};

struct Kind final {
    std::string kind; // the scene file's "set"
    LocalText label;
    std::string icon; // a name of the editor's icons; none, or one it does not have, is drawn as "unknown"
    std::uint64_t firstId = 0;
    std::string at;
    std::string yaw;
    Box box;
    bool againstWall = false;
    std::vector<Field> fields;
    std::vector<KindEvent> events;
    // The first is what a used thing does when the scene says nothing else.
    std::vector<KindAction> actions;
    // Its things are on or off, and two of such can always be the same.
    bool onOff = false;
    // The yes or no a thing of it starts with; where it is not written it starts as the one whose state it has, or off.
    // Empty: the game does not say which field that is.
    std::string starts;
    std::optional<RouteFields> route;

    // '.' goes into a group.
    [[nodiscard]] const Field* FindField(std::string_view path) const noexcept;
};

// Where the ids a reference can name come from: the files an index lists, or the catalog's entries of a type, all or those
// that are assets of some kinds.
struct ListSource final {
    std::string name;
    LocalText label;
    std::string index;
    std::string member;
    std::string catalogType; // empty: the index
    std::vector<std::string> assetKinds; // of catalogType, by their names; empty: all of it
};

// A kind of the game's data other than its maps: one record a file, the files an index lists; or the one file there is.
struct RecordKind final {
    struct TitleOf final {
        std::string record;
        std::string field;
    };

    std::string name; // what a Reference's list says
    LocalText label;
    std::string file; // the one there is, a content path: none can be added, and nothing refers to it; empty: an index
    std::string index;
    std::string member;
    std::string newFile;             // where a new one goes, "loot/{id}.json"; empty: none can be added
    std::string id;                  // the field; empty: known by its file alone
    std::string title;               // the field with its name for people; empty: none
    std::optional<TitleOf> titleOf;  // it is called what the record is that refers to it
    std::string registerType;        // how a new one is registered in the catalog; empty as newFile is
    std::string registerId;
    bool referencedFirst = false;    // the index has one before those that refer to it
    bool hasPage = true;             // else it is read, for what refers to it and for a when, and never shown
    std::vector<Field> fields;

    [[nodiscard]] bool IsOneFile() const noexcept { return !file.empty(); }
    // The file that is looked at for all of it: the one there is, or the index.
    [[nodiscard]] const std::string& Page() const noexcept { return IsOneFile() ? file : index; }
};

// Where the size of each group of sounds is: numbers by the groups' names, in the one file of a kind.
struct SoundGroups final {
    std::string record;
    std::string field;
};

// Raw material of the game's content: files that say nothing of what uses them.
enum class AssetHolds : std::uint8_t {
    Model = 1,
    Clips, // of a skeleton: played on a model of another kind
    Sound,
};
// The type a catalog registers a file of it as.
[[nodiscard]] std::string_view CatalogTypeOf(AssetHolds holds) noexcept;

// Where a file is, from the content's root, and what it is registered as. {owner} is the folder that a set of files
// shares, the same wherever it is written; {file} is a file's name, {name} what tells its id from the others'.
struct AssetPlace final {
    std::string path;
    std::string id;
};

// A moment the game does something at.
struct AssetEvent final {
    std::string event;
    LocalText label;
    LocalText help;
    bool once = false; // no clip has it twice
    // Of a moment that is of no clip: it is shown with the clips a file of the game names under this member; empty: with all.
    std::string at;
};

// The moments of a set's clips: gyo.anim_events.
struct AssetMarkers final {
    AssetPlace place;
    std::vector<AssetEvent> events;
};

// What sounds at them: gyo.event_sounds.
struct AssetSounds final {
    AssetPlace place;
    std::vector<std::string> groups;
    // Moments that are of no clip.
    std::vector<AssetEvent> events;
    // The game finds both files by the ids that two members of this one have.
    std::string from;
    std::string markersMember;
    std::string soundsMember;
};

// What a game asks of a model of a kind.
struct ModelRules final {
    struct Node final {
        std::string name;
        LocalText without; // what comes of it when there is none
    };

    bool isUnscaled = false; // every node is as large as it is made
    bool hasBones = false;
    bool hasFront = false; // it faces somewhere
    std::optional<double> ground; // its lowest point is this near to 0; none: it can be anywhere
    std::vector<Node> nodes; // it should have
};

struct AssetKind final {
    std::string name;
    LocalText label;
    LocalText help; // said of each of the kind; may be empty
    AssetHolds holds = AssetHolds::Model;
    LocalText owner; // what a set is called; empty: the kind has no sets
    AssetPlace place;
    bool canAdd = true;
    bool isPrivate = false; // its files are kept out of the public repository
    std::optional<AssetPlace> pictures;
    ModelRules rules; // of a Model
    std::vector<std::string> moves; // Clips: the kinds they are played on, all at once
    std::optional<AssetMarkers> markers;
    std::optional<AssetSounds> sounds;
};

// The owner in a path that is written this way, empty when the way has none; nullopt: it is not written this way.
[[nodiscard]] std::optional<std::string> OwnerIn(std::string_view way, std::string_view path);

// The owner of a file that is at a place and registered as one there is.
[[nodiscard]] std::optional<std::string> OwnerIn(const AssetPlace& place, std::string_view path, std::string_view id);
// Where a new one goes, and what it is registered as.
[[nodiscard]] AssetPlace PlaceOf(const AssetPlace& place, std::string_view owner, std::string_view file, std::string_view name);

// The three files that go together for a set's clips to sound, and the ids the first two are registered as.
struct SoundingFiles final {
    AssetPlace markers;
    AssetPlace sounds;
    std::string from;
    const AssetSounds* kind = nullptr;

    [[nodiscard]] bool Has(std::string_view path) const { return path == markers.path || path == sounds.path || path == from; }
};

// What the game reads of a map, for one that is opened new. The paths and the ids are written with {id}, the texts with
// {id} and {name} too. A value that is "{width}", "{depth}" or "{spawns}" alone stands for the two sizes in metres and for
// the places to start at, each {"position": [x, y, z], "yaw"}.
struct NewMap final {
    struct File final {
        std::string path;
        std::string registerType;
        std::string registerId;
        std::string index; // the list its name goes to the end of, and the member there; empty: none
        std::string member;
        std::string content; // JSON
    };
    struct Terrain final {
        std::string map;    // what the baked map is registered as
        std::string region; // and a part of it: {file} is its file's name without the end
        std::string folder; // of the baked map
        std::string source; // of what it is baked from
        double cell = 0;    // in metres
    };
    // In the order they are written in: each after those it names.
    std::vector<File> files;
    Terrain terrain;
};

struct PlayerSource final {
    std::string file;
    std::string height; // '.' walks into an object
    std::string radius;
};

struct Description final {
    std::string product;
    std::string title;
    std::string content; // relative to the project's folder
    std::string maps;
    PlayerSource player;
    std::vector<ListSource> lists;
    std::vector<Kind> kinds;
    // One written in a way this editor does not know is not here, and what refers to it is Raw.
    std::vector<RecordKind> records;
    // One that holds what this editor does not know is not here. Empty also for a game from before them.
    std::vector<AssetKind> assets;
    std::optional<SoundGroups> soundGroups; // none: every sound is as loud as it says itself
    std::optional<NewMap> newMap; // none: no map can be opened new
    // Where a text is in one language only: it is shown in that one.
    std::vector<std::string> untranslated;

    [[nodiscard]] const Kind* FindKind(std::string_view kind) const noexcept;
    [[nodiscard]] const RecordKind* FindRecord(std::string_view name) const noexcept;
    // A file of a kind of assets, or one of those that go with it.
    [[nodiscard]] bool IsAssetFile(std::string_view path) const;
    // Those the path is one of.
    [[nodiscard]] std::optional<SoundingFiles> SoundingWith(std::string_view path) const;
};

// InvalidFormat, naming the member, for what the format does not allow. Members it does not know are skipped.
[[nodiscard]] Result<Description> ParseDescription(std::string_view text);

} // namespace editor
