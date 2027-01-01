#pragma once

#include "editor/foundation/History.hpp"
#include "editor/foundation/Project.hpp"
#include "editor/foundation/Saving.hpp"
#include "editor/level/Links.hpp"
#include "editor/level/Placing.hpp"
#include "editor/level/Routes.hpp"
#include "editor/level/Scene.hpp"

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace editor::level {

// The editor's words: the foundation's and those of words.json here.
[[nodiscard]] const Words& AllWords();

using editor::KeptIn;

// A map open for placing things: its scene file, its solid boxes, the steps back. Every change is one step, or part of
// an open drag; one that cannot be made is an error and changes nothing.
class Level final : public Savable {
public:
    // The draft when there is one. Unknown for a map the game does not have, or one without a scene file.
    // walls: SolidOf the map's shape.
    [[nodiscard]] static Result<Level> Open(std::shared_ptr<const Project> project, Workspace workspace, std::string_view map,
                                            Solid walls);
    [[nodiscard]] static Result<Level> Open(std::shared_ptr<const Project> project, Workspace workspace, std::string_view map);

    [[nodiscard]] const Project& Game() const noexcept { return *project_; }
    [[nodiscard]] std::shared_ptr<const Project> Shared() const noexcept { return project_; }
    [[nodiscard]] const MapEntry& Map() const noexcept { return map_; }
    [[nodiscard]] const Scene& Objects() const noexcept { return history_.Current(); }
    [[nodiscard]] const Solid& Walls() const noexcept { return solid_; }
    // What its file says of its size, its kill height and where players start, by now. canMove: whoever has that file takes
    // changes of them; those places are things then.
    void UseMap(MapEntry map, bool canMove);
    // Where players start, as things one can choose and hold. They are not the scene's, and nothing here changes them.
    // Their ids follow the largest an object can have, in the order of the map's file.
    [[nodiscard]] const std::vector<std::shared_ptr<const SceneObject>>& Starts() const noexcept { return starts_; }
    [[nodiscard]] static std::optional<std::size_t> StartOf(const std::uint64_t id) noexcept {
        return id > kMaxObjectId ? std::optional(static_cast<std::size_t>(id - kMaxObjectId - 1)) : std::nullopt;
    }
    [[nodiscard]] static std::uint64_t IdOfStart(const std::size_t index) noexcept { return kMaxObjectId + 1 + index; }
    [[nodiscard]] const Kind& KindOfStarts() const noexcept { return startKind_; }
    // An object of the scene or a place to start at; none for an id nothing here has.
    [[nodiscard]] std::shared_ptr<const SceneObject> Thing(std::uint64_t id) const;
    // Both, the scene's first.
    [[nodiscard]] std::vector<std::shared_ptr<const SceneObject>> Things() const;
    // None for one the description does not have.
    [[nodiscard]] const Kind* KindOf(const SceneObject& thing) const;
    // None also for a thing of a kind the description does not have.
    [[nodiscard]] std::optional<ObjectBox> BoxOf(const SceneObject& object) const;
    // Where a person can stand that is nearest to a point: on the ground under it, or under one up to 2 m to its side; in
    // the map, in no wall and in no thing. None where there is no such place.
    [[nodiscard]] std::optional<GYO::Engine::Math::Vec3> StandingBy(GYO::Engine::Math::Vec3 point) const;
    // Where what is here now is kept.
    [[nodiscard]] KeptIn WhereKept() const;
    [[nodiscard]] std::string DraftPath() const { return workspace_.PathOf(KeptKind::Draft, *map_.scene); }

    [[nodiscard]] bool CanUndo() const noexcept { return history_.CanUndo(); }
    [[nodiscard]] bool CanRedo() const noexcept { return history_.CanRedo(); }
    bool Undo() { return history_.Undo(); }
    bool Redo() { return history_.Redo(); }
    // The changes from here to EndDrag are one step, or none after CancelDrag.
    void BeginDrag() { history_.BeginTransaction(); }
    void EndDrag() { history_.EndTransaction(); }
    void CancelDrag() { history_.CancelTransaction(); }
    // The number of the last step, a drag left out: an answer about another one is out of date.
    [[nodiscard]] std::uint64_t StepNumber() const noexcept { return history_.Last().number; }
    // Of the one Redo brings again; 0: there is none.
    [[nodiscard]] std::uint64_t NextStepNumber() const noexcept { return history_.NextNumber(); }

    // A thing as it would be, which changes nothing: a new one, a copy, or one put somewhere else. An error is not about
    // walls; Fits is.
    [[nodiscard]] Result<std::shared_ptr<const SceneObject>> NewOne(std::string_view kind, const Placement& place) const;
    // Each with an id of its own, in the order of the originals.
    [[nodiscard]] Result<std::vector<std::shared_ptr<const SceneObject>>> CopiesOf(std::span<const std::uint64_t> ids) const;
    // Its route goes along. turn: how far it turned about a point with others, which its route then does as well; one that is
    // only turned where it stands leaves its route as it is.
    [[nodiscard]] Result<std::shared_ptr<const SceneObject>> PutAt(const SceneObject& object, const Placement& place, double turn = 0) const;
    [[nodiscard]] bool Fits(const SceneObject& object) const;
    // The things as the file had them when it was opened or last saved.
    [[nodiscard]] const Scene& AsSaved() const noexcept { return file_.Objects(); }

    // CannotPlace when it would be in a wall or in the ground, for these three. The id of the new one.
    [[nodiscard]] Result<std::uint64_t> Add(std::string_view kind, const Placement& place);
    // With its own links; those to others are LinkCopies'.
    [[nodiscard]] Result<std::uint64_t> Copy(std::uint64_t id, const Placement& place, double turn = 0);
    // Without a yaw it keeps its own.
    [[nodiscard]] Result<void> Move(std::uint64_t id, const Placement& place, double turn = 0);
    // field: '.' into a group; value: JSON, null to take the member out. Any value is taken, and Check says what is
    // wrong with it: what an author types is not lost. CannotPlace when its route would go along farther than any map is.
    // Unknown for a field the editor only shows as written.
    [[nodiscard]] Result<void> Set(std::uint64_t id, std::string_view field, std::string_view value);
    [[nodiscard]] Result<void> ChangeRoute(std::uint64_t id, const RouteEdit& edit);
    // Also a thing of a kind the description does not have. The links of it go too.
    [[nodiscard]] Result<LinkNote> Remove(std::uint64_t id);
    // act: none for the same state (Links.hpp: Connected, Disconnected).
    [[nodiscard]] Result<LinkNote> Connect(std::uint64_t from, std::uint64_t to, const std::optional<LinkAct>& act, const Link* instead = nullptr);
    [[nodiscard]] Result<LinkNote> Disconnect(std::uint64_t from, std::string_view at);
    // Of things copied together (original, copy): the copies are connected as the originals are to each other.
    void LinkCopies(std::span<const std::pair<std::uint64_t, std::uint64_t>> copies);

    // What the editor itself finds: values the description does not allow (errors), things and points of routes in
    // walls, over nothing or off the map, and places to start at which nobody can stand (warnings).
    [[nodiscard]] Problems Check() const { return Check(Objects()); }

    // The last step as it would be written, an open drag left out.
    [[nodiscard]] Result<Candidate> Written() const;
    // The last step, leaving an open drag out. ChangedOutside when the draft there is another's, as the command line
    // leaves one: it stays as it is. What the game's file already says is not asked about for itself, and its draft goes.
    [[nodiscard]] Result<std::vector<SaveRequest>> BeginSave() override;
    void EndSave(const PendingSave::Outcomes* outcomes) override;
    [[nodiscard]] bool Saving() const noexcept { return saving_.has_value(); }
    // How a save it was part of ended for this map.
    [[nodiscard]] Result<SaveOutcome> OutcomeIn(const PendingSave::Outcomes& outcomes) const;

    // Whether the game's file is another than the one this was made from.
    [[nodiscard]] bool ChangedOutside() const;
    struct Theirs final {
        bool isDraft = false; // another's draft; the game's file otherwise
        Scene things;
    };
    // Another's version there is by now, their draft before the file; none when there is none. An error when it cannot be
    // read, or the file is gone. A draft from here that is not on the disk any more keeps nothing; the file that says what
    // is here is where it is kept.
    [[nodiscard]] Result<std::optional<Theirs>> LookOutside();
    // The map as it is on the disk now, with no steps back: for one with nothing here that is kept nowhere else.
    [[nodiscard]] Result<Level> Reread() {
        DropBackup(); // it would be taken for one that was left
        return Open(project_, workspace_, map_.id, solid_);
    }
    // The same game read again: the lists and the kinds are its by now, the things and the steps back stay.
    void Use(std::shared_ptr<const Project> project) { project_ = std::move(project); }
    // After a save that found another's version, a draft or the file. The one not chosen is set aside, at AsidePath.
    // The next save goes over theirs.
    [[nodiscard]] Result<void> KeepMine();
    // The map as they have it, with no steps back.
    [[nodiscard]] Result<Level> TakeTheirs() const;
    // Empty before there was one.
    [[nodiscard]] const std::string& AsidePath() const noexcept { return aside_; }

    // To be called again and again. What is kept nowhere is written beside the drafts once it has been so for
    // kBackupEvery, and again as often while it changes; what is kept needs none, and it goes. Another window's backup of
    // the same map is a file of its own.
    static constexpr std::chrono::minutes kBackupEvery{2};
    [[nodiscard]] Result<void> BackUp(PendingSave::Clock::time_point now);
    // Whenever the last one was.
    [[nodiscard]] Result<void> BackUpNow();
    // Nothing here is without one.
    [[nodiscard]] bool IsBackedUp() const { return WhereKept() != KeptIn::Nowhere || backedUp_ == StepNumber(); }
    // What is not saved has been given up.
    void DropBackup();
    // Backups that were there when the map was opened, with something else than what is open: an editor did not end as it
    // should, or another window has the map open. They are answered one after the other.
    [[nodiscard]] bool HasLeft() const noexcept { return !left_.empty(); }
    // The paths of those that cannot be read, which stay as they are.
    [[nodiscard]] const std::vector<std::string>& UnreadBackups() const noexcept { return unread_; }
    // Goes on from it, with no steps back; what was here is set aside, at AsidePath, when the game's file does not have
    // it. The next save finds a file or a draft that has changed since. Busy while a save goes on.
    [[nodiscard]] Result<void> TakeUpLeft();
    // It is at AsidePath then.
    [[nodiscard]] Result<void> SetLeftAside();

private:
    // The step the draft on the disk is of, and that draft.
    struct Drafted final {
        std::uint64_t step;
        FileVersion version;
    };
    struct Taken final {
        History<Scene>::Step step;
        std::string text;
        bool isInFile; // nothing of the map to write
        std::optional<Drafted> draft; // before it
    };

    Level(std::shared_ptr<const Project> project, Workspace workspace, MapEntry map, Solid solid, SceneFile file,
          FileVersion base, FileVersion draft);

    [[nodiscard]] Problems Check(const Scene& scene) const;
    [[nodiscard]] bool IsOnMap(GYO::Engine::Math::Vec3 point) const;
    [[nodiscard]] Result<std::shared_ptr<const SceneObject>> Find(std::uint64_t id) const;
    // PutAt, when it fits there.
    [[nodiscard]] Result<std::shared_ptr<const SceneObject>> Placed(const SceneObject& object, const Placement& place, double turn = 0) const;
    [[nodiscard]] Result<std::shared_ptr<const SceneObject>> Made(std::string_view kind, std::string_view data, Scene all) const;
    [[nodiscard]] Result<std::uint64_t> Append(const Result<std::shared_ptr<const SceneObject>>& made, const Placement& place);
    // Beside those set aside before; where it is.
    [[nodiscard]] Result<std::string> SetAside(const Kept& kept) const;
    [[nodiscard]] Result<void> KeepBackup(const Kept& kept);
    // The first of them, as it is now.
    [[nodiscard]] Result<Kept> ReadLeft() const;
    // The first of them, which is somewhere else by now: one that stays is only asked about again.
    void DropLeft();
    // Another's draft where this map's would go.
    [[nodiscard]] std::optional<Kept> TheirDraft() const;
    void Replace(std::uint64_t id, std::shared_ptr<const SceneObject> object);
    LinkNote Take(Linked linked);

    std::shared_ptr<const Project> project_;
    Workspace workspace_;
    MapEntry map_;
    Kind startKind_;
    std::vector<std::shared_ptr<const SceneObject>> starts_;
    Solid solid_;
    SceneFile file_;
    FileVersion base_;
    History<Scene> history_;
    void SavedAs(const History<Scene>::Step& step, std::string text, FileVersion base);

    std::optional<Drafted> draft_;
    std::string aside_;
    std::optional<Taken> saving_;
    struct Left final {
        std::string name; // Workspace::AllOf
        Kept kept;
    };
    std::vector<Left> left_;
    std::vector<std::string> unread_;
    std::string backup_;                    // the name of this one's own
    std::optional<std::uint64_t> backedUp_; // the step it is of
    std::optional<PendingSave::Clock::time_point> unkeptSince_; // or since the last look
};

} // namespace editor::level
