#pragma once

#include "editor/foundation/History.hpp"
#include "editor/foundation/Project.hpp"
#include "editor/foundation/Saving.hpp"
#include "editor/level/Placing.hpp"
#include "editor/level/Scene.hpp"

#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace editor::level {

// The editor's words: the foundation's and those of words.json here.
[[nodiscard]] const Words& AllWords();

// A map open for placing things: its scene file, its solid boxes, the steps back. Every change is one step, or part of
// an open drag; one that cannot be made is an error and changes nothing.
class Level final {
public:
    // The draft when there is one. Unknown for a map the game does not have, or one without a scene file.
    [[nodiscard]] static Result<Level> Open(std::shared_ptr<const Project> project, Workspace workspace, std::string_view map);

    [[nodiscard]] const Project& Game() const noexcept { return *project_; }
    [[nodiscard]] const MapEntry& Map() const noexcept { return map_; }
    [[nodiscard]] const Scene& Objects() const noexcept { return history_.Current(); }
    [[nodiscard]] const Solid& Walls() const noexcept { return solid_; }
    [[nodiscard]] bool FromDraft() const noexcept { return fromDraft_; }
    // Undo, redo, and a drag or a change of several things as one step.
    [[nodiscard]] History<Scene>& Steps() noexcept { return history_; }

    // CannotPlace when it would be in a wall or in the ground, for these three. The id of the new one.
    [[nodiscard]] Result<std::uint64_t> Add(std::string_view kind, const Placement& place);
    [[nodiscard]] Result<std::uint64_t> Copy(std::uint64_t id, const Placement& place);
    // Without a yaw it keeps its own.
    [[nodiscard]] Result<void> Move(std::uint64_t id, const Placement& place);
    // field: '.' into a group; value: JSON, null to take the member out. Any value is taken, and Check says what is
    // wrong with it: what an author types is not lost.
    [[nodiscard]] Result<void> Set(std::uint64_t id, std::string_view field, std::string_view value);
    // Also a thing of a kind the description does not have.
    [[nodiscard]] Result<void> Remove(std::uint64_t id);

    // What the editor itself finds: values the description does not allow (errors), things in walls (warnings).
    [[nodiscard]] Problems Check() const { return Check(Objects()); }

    // The scene as it would be written.
    [[nodiscard]] Result<Candidate> Written() const;
    // Begins to save the last step, leaving an open drag out. Busy while the save before it goes on.
    [[nodiscard]] Result<void> Save(PendingSave::Ask ask, PendingSave::Clock::time_point now);
    [[nodiscard]] bool Saving() const noexcept { return saving_.has_value(); }
    // How it ended, once.
    [[nodiscard]] std::optional<Result<SaveOutcome>> PollSave(PendingSave::Clock::time_point now);

private:
    struct Taken final {
        PendingSave save;
        History<Scene>::Step step;
        std::string text;
    };

    Level(std::shared_ptr<const Project> project, Workspace workspace, MapEntry map, Solid solid, SceneFile file,
          FileVersion base, bool fromDraft);

    [[nodiscard]] Problems Check(const Scene& scene) const;
    [[nodiscard]] Result<std::shared_ptr<const SceneObject>> Find(std::uint64_t id) const;
    // The object with its place written, when it fits there.
    [[nodiscard]] Result<std::shared_ptr<const SceneObject>> Placed(const SceneObject& object, const Placement& place) const;
    [[nodiscard]] Result<std::uint64_t> Append(std::string_view kind, std::string_view data, const Placement& place);
    void Replace(std::uint64_t id, std::shared_ptr<const SceneObject> object);

    std::shared_ptr<const Project> project_;
    Workspace workspace_;
    MapEntry map_;
    Solid solid_;
    SceneFile file_;
    FileVersion base_;
    bool fromDraft_;
    History<Scene> history_;
    std::optional<Taken> saving_;
};

} // namespace editor::level
