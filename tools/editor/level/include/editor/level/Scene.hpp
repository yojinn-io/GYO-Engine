#pragma once

#include "editor/foundation/Description.hpp"
#include "editor/foundation/Error.hpp"

#include "engine/json/Document.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// A scene file: what is placed in a map (games/object_fps_pvp/docs/scene-format.zh-Hant.md). The editor knows its outer
// form only; what a kind's data means is the game's description's. What it does not know it keeps as written.
namespace editor::level {

// One placed thing. It does not change: an edit makes another, so the steps of a history share what they did not touch.
class SceneObject final {
public:
    // The object's JSON text: id, set, data and whatever else is there. most: the largest id it can have.
    [[nodiscard]] static Result<std::shared_ptr<const SceneObject>> Read(std::string text, const std::string& where, std::uint64_t most = kMaxObjectId);

    [[nodiscard]] std::uint64_t Id() const noexcept { return id_; }
    [[nodiscard]] const std::string& Kind() const noexcept { return kind_; }
    // Compact JSON, numbers as written.
    [[nodiscard]] const std::string& Text() const noexcept { return text_; }
    [[nodiscard]] GYO::Engine::Json::Value Root() const { return document_.Root(); }
    [[nodiscard]] GYO::Engine::Json::ObjectView Data() const;

private:
    SceneObject(std::string text, GYO::Engine::Json::Document document)
        : text_(std::move(text)), document_(std::move(document)) {}

    std::string text_;
    GYO::Engine::Json::Document document_;
    std::uint64_t id_ = 0;
    std::string kind_;
};

struct Scene final {
    // In the file's order.
    std::vector<std::shared_ptr<const SceneObject>> objects;

    [[nodiscard]] std::shared_ptr<const SceneObject> Find(std::uint64_t id) const noexcept;
    // By what they say, not by which copy they are.
    friend bool operator==(const Scene& a, const Scene& b);
};

struct Difference final {
    enum class Is : std::uint8_t { OnlyMine = 1, OnlyTheirs, Other };
    std::shared_ptr<const SceneObject> thing; // theirs only when there is none of mine
    Is is;
};
// By their ids: in the order of mine, then those only they have.
[[nodiscard]] std::vector<Difference> DifferencesOf(const Scene& mine, const Scene& theirs);

// The largest id of each kind.
using Marks = std::map<std::string, std::uint64_t, std::less<>>;

// The file around the objects: its other members, and the ids the game's file has ever used, which are not used again.
class SceneFile final {
public:
    // InvalidFormat, naming the object, for a file the game would not read either.
    [[nodiscard]] static Result<SceneFile> Read(const std::string& text);

    // What the file held.
    [[nodiscard]] const Scene& Objects() const noexcept { return objects_; }

    // The id a new one of the kind gets: after every one the kind has used, and not one that is in the scene or is the
    // last another kind has used. None when there is no id left.
    [[nodiscard]] std::optional<std::uint64_t> NextId(const Description& description, const Scene& scene,
                                                      std::string_view kind) const;

    // The file with these objects: one object a line. The objects it held give the text it held, whatever its layout.
    // last_ids names a kind when its largest used id is no longer in the scene.
    [[nodiscard]] Result<std::string> Write(const Scene& scene) const;

    // The ids used in the game's file, when this one is a draft: its own were never the game's.
    void UseMarksOf(const SceneFile& game) { used_ = game.used_; }
    // Also those of another version of the game's file.
    void AddMarksOf(const SceneFile& game);
    // The game's file now holds these objects, as this text.
    void Saved(const Scene& scene, std::string text);

private:
    SceneFile() = default;

    std::string text_;
    Scene objects_;
    Marks used_;
};

} // namespace editor::level
