#pragma once

#include "editor/foundation/Play.hpp"
#include "editor/foundation/Settings.hpp"
#include "editor/foundation/Watch.hpp"
#include "editor/foundation/gui/Fields.hpp"
#include "editor/foundation/gui/Look.hpp"
#include "editor/level/Operations.hpp"
#include "editor/level/gui/Hand.hpp"
#include "editor/level/gui/LinkPanels.hpp"
#include "editor/level/gui/MapFile.hpp"
#include "editor/level/gui/MapView.hpp"
#include "editor/level/gui/Mouse.hpp"
#include "editor/level/gui/Picture.hpp"
#include "editor/level/gui/Route.hpp"
#include "editor/level/gui/Wires.hpp"

#include "engine/json/Writer.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// The maps' workspace: one map, the things in it, those that are chosen and those the mouse holds. Every change goes
// through the workspace's operations or the level's functions these call, where more is asked or answered than by an
// operation: what else a link's change did, how things were turned together. The editor's window gives each part its place.
namespace editor::level::gui {

// The line around what is being chosen.
inline constexpr ImU32 kFrameColor = IM_COL32(255, 138, 30, 255);

class LevelWindow final {
public:
    [[nodiscard]] static Result<LevelWindow> Open(std::shared_ptr<const Project> project, Workspace workspace, const std::string& map);

    // From where it was looked at last; one of another map is not used.
    void LookFrom(const LastView& last);
    // Fills in where it is looked at from; false, and nothing is, before it was.
    [[nodiscard]] bool WriteView(LastView& last) const;

    // Once a frame, before what is drawn: what follows from the last changes.
    void Update(Session::Clock::time_point now);
    // The same game read again.
    void Follow(std::shared_ptr<const Project> project);
    // The way to the map's own file. While nobody has that, the map's size is what the game was read with, and where
    // players start is not shown.
    void Use(std::unique_ptr<MapFile> file);
    // What the map is by itself has changed since it was opened, and nothing here would be lost by opening it again.
    [[nodiscard]] bool IsToReopen() const { return mapChanged_ && !notReopened_ && !IsBusy() && Document().WhereKept() != KeptIn::Nowhere; }
    // Something is held, typed or saved: not to be changed under the hand.
    [[nodiscard]] bool IsBusy() const { return mouse_.Held() || wires_.Pulled() || route_.Pulled() || asked_ || editing_ || Saving(); }
    // The game is to be asked again: another program answers.
    void AskAgain() { session_.checked = session_.saving = 0; } // nor is what a save hears now the newest
    // Nothing changed for a while, and the game was not asked about this since.
    [[nodiscard]] bool WantsCheck() const;
    // It is being asked: about the map as it is now, or, when it is not to be, without it.
    [[nodiscard]] std::optional<Candidate> Asked();
    void Hear(const Result<CheckAnswer>& answer);

    // The window saves everything that is open together: a request, then its beginning, then its end or why it did not begin.
    [[nodiscard]] bool TakeSaveRequest() { return std::exchange(wantsSave_, false); }
    [[nodiscard]] Savable& SaveBegins();
    [[nodiscard]] Savable& Part() noexcept { return session_.level; }
    void NotSaved(const Error& error);
    void Saved(const PendingSave::Outcomes& outcomes);
    // Another workspace is shown.
    void LookAway() {
        EndEdit();
        wires_.LetGoUnheld(); // nothing there would end it
        route_.Stop();
    }
    // It could not be: what is here stays, until something changes again.
    void NotReopened(std::string why) { notReopened_ = std::move(why); }
    // What can be placed, and the things there are.
    void DrawList(const editor::gui::Speech& speech);
    void DrawView(const editor::gui::Speech& speech, Picture& picture);
    void DrawProperties(const editor::gui::Speech& speech, const editor::gui::Referred& referred = {});
    // The one the author clicked; none otherwise. Good until the next change.
    [[nodiscard]] const Problem* DrawProblems(const editor::gui::Speech& speech);
    // Chooses the thing it is about and shows the field. False, and nothing is done, when it is about none here.
    bool GoTo(const Problem& problem);
    // What the mouse and the keys do now.
    [[nodiscard]] std::vector<editor::gui::Hint> Hints(const editor::gui::Speech& speech) const;
    // The most lines they take, whatever is chosen: the view does not change its size when something is.
    [[nodiscard]] static std::size_t HintLines(const editor::gui::Speech& speech, float width);

    // Each step of the things and of the map's file, the last first.
    void Undo();
    void Redo();
    void Save();
    // Of the things and of the map's file, in the order they were made in.
    [[nodiscard]] bool CanUndo() const;
    [[nodiscard]] bool CanRedo() const;
    // Until the game has answered.
    [[nodiscard]] bool Saving() const noexcept { return wantsSave_ || session_.level.Saving(); }

    [[nodiscard]] const Level& Document() const noexcept { return session_.level; }
    // The editor's and the game's.
    [[nodiscard]] const Problems& Wrong() const noexcept { return problems_; }

    // In the order they were chosen in.
    [[nodiscard]] const std::vector<std::uint64_t>& Chosen() const noexcept { return chosen_; }
    // Those that are there, and no others; no link.
    void Choose(std::vector<std::uint64_t> ids);
    [[nodiscard]] const RouteLines& Routes() const noexcept { return route_; }
    [[nodiscard]] const std::optional<Link>& ChosenLink() const noexcept { return wires_.Chosen(); }
    // The one place to start at that is chosen, by where it is in the map's file.
    [[nodiscard]] std::optional<std::size_t> ChosenStart() const { return chosen_.size() == 1 ? Level::StartOf(chosen_.front()) : std::nullopt; }
    // Whether it is about a place to start at in this map.
    [[nodiscard]] bool IsOfStart(const Problem& problem) const { return StartOf(problem).has_value(); }
    // And no thing.
    void ChooseLink(const Link& link);
    // The window closes, or another map opens: what is not saved was given up.
    void GiveUp() { session_.level.DropBackup(); }
    [[nodiscard]] Result<void> BackUpNow() { return session_.level.BackUpNow(); }
    // From the ground in the middle of the view, or beside it, the way one looks. None where nobody can stand there.
    [[nodiscard]] std::optional<PlayRequest> PlayFrom() const;
    // Brings the chosen things to the middle of the view.
    void AimAtChosen();
    void CutAt(const float height) { view_.CutAt(height); }
    // Where the view is on the screen, once it was drawn.
    [[nodiscard]] ImVec2 MiddleOfView() const noexcept { return view_.Middle(); }
    [[nodiscard]] const editor::gui::FlyView& View() const noexcept { return view_.Eye(); }

private:
    // Said over the view until the next change.
    struct Notice final {
        Phrase words;
        std::string detail;
        bool isGood = false;
    };
    // Two that the mouse connected: in which way is asked beside them.
    struct Question final {
        Connect link;
        LinkOffer offer;
        ImVec2 at;
        LinkNote note{}; // what that would do
        bool isNew = true;
    };

    LevelWindow(Session session, MapView view);

    // What there is to say of a map that was just read.
    void Opened();
    // What others made of the map's file and its draft.
    void LookOutside(Session::Clock::time_point now);
    void LookOutside();
    void TakeOutside();
    // The game is asked about the things as they are now: what it warned of when they were others is not said again.
    void WarnsOfNow();
    // Asks for one of the two versions.
    void AskWhich(Level::Theirs theirs);
    // Follows the document, the cut and the hand.
    void Refresh();
    void ShowThings(Picture& picture);

    // Calls an operation; what it cannot do is said. The id of what it made or changed.
    std::optional<std::uint64_t> Do(std::string_view operation, const std::function<void(GYO::Engine::Json::Writer&)>& arguments = {});
    bool SetField(std::uint64_t id, const std::string& member, const std::string& value);
    void Refused(const Error& error);
    void Unsay();
    // What was said about the document before is not said on.
    void Changed();
    // It is another document: what the game said is not about it.
    void Another();
    void Remove();
    // The note of a change to the links; what it cannot do is said.
    std::optional<LinkNote> Relinked(Result<LinkNote> done);
    void Fulfil(const LinkWish& wish);
    void Make(const Connect& link);
    [[nodiscard]] Result<Linked> Tried(const Connect& link) const;
    void LetGoOfLink();
    void FollowRoutes();
    void ChangeRoute(const RouteEdit& edit);
    // Each click in the view is one more of its points, until that is stopped.
    void AddPoints();
    void LetGoOfRoute();
    // By the button; another change waits until it is let go.
    [[nodiscard]] bool HoldsSomething() const { return mouse_.Held() || wires_.Pulled() || (route_.Pulled() && route_.Pulled()->isHeld); }
    // One in the place of another is made at once when nothing else changes.
    void MakeOrAsk(Connect link, LinkOffer offer);
    // What the map's file says by now.
    void FollowFile();
    [[nodiscard]] Steps StepsOfThings() const;
    [[nodiscard]] Steps StepsOfFile() const { return file_ ? file_->StepsNow() : Steps{}; }
    void SeeSteps() {
        if (!editing_ && !(file_ && file_->IsEdited())) order_.See(StepsOfThings(), StepsOfFile()); // until then it is no step
    }
    // Of those that were made in the two, which are taken back or brought again.
    void Went(bool inScene, bool inFile);
    // Whether it could be.
    bool ChangeStarts(const std::vector<StartEdit>& edits);
    // One step, or none when a change cannot be made.
    void AsOne(const std::function<bool()>& changes);
    void UseKeys();
    void UseMouse(const MapView::Seen& seen);
    [[nodiscard]] Mouse::Pressed PressedOn(const MapView::Seen& seen, const GYO::Engine::Math::Ray& ray, std::vector<std::uint64_t> things) const;
    void TakeHold();
    // Where it was let go.
    void PutDown(const Hand& hand);
    // Chooses it as well, or no more.
    void ChooseMore(std::uint64_t id);
    // A value that is dragged or typed is one step: it ends when no field goes on being used.
    void EndEdit();
    void EndEditOfThing(); // not one of the map's file, which has fields beside those
    void ChooseVersion(bool mine);
    void AnswerLeft(bool takes);

    void DrawTray(const editor::gui::Speech& speech);
    void DrawThings(const editor::gui::Speech& speech, const MapView::Seen& seen);
    void DrawFrame(const MapView::Seen& seen, const ObjectBox& box, ImU32 color) const;
    void DrawHeld(const editor::gui::Speech& speech, const MapView::Seen& seen) const;
    void DrawHandles(const MapView::Seen& seen) const;
    void DrawAsked(const editor::gui::Speech& speech);
    void DrawLinks(const editor::gui::Speech& speech, const SceneObject& object, const Problems& problems);
    void DrawStart(const editor::gui::Speech& speech, const SceneObject& object, const Problems& problems, const std::string& reveal, const editor::gui::Referred& referred);
    void DrawChosenLink(const editor::gui::Speech& speech);
    void DrawNotice(const editor::gui::Speech& speech, const MapView::Seen& seen, float under);
    void DrawDifferences(const editor::gui::Speech& speech) const;

    // Whether it is about a thing in this map: the game may name one of another map's.
    [[nodiscard]] bool IsHere(const Problem& problem) const;
    [[nodiscard]] std::optional<std::uint64_t> StartOf(const Problem& problem) const;
    // The thing it is about; none when there is none here.
    [[nodiscard]] std::shared_ptr<const SceneObject> ThingOf(const Problem& problem) const;
    [[nodiscard]] const editor::Kind* KindOf(const SceneObject& object) const;
    [[nodiscard]] std::string NameOf(const editor::gui::Speech& speech, const SceneObject& object) const;
    // The link a problem is about; none for one that is about an event, or about no link.
    [[nodiscard]] const Link* LinkOf(const Problem& problem) const;
    // In either language, or by its number.
    [[nodiscard]] bool IsFound(const editor::gui::Speech& speech, const SceneObject& object) const;
    [[nodiscard]] bool IsChosen(std::uint64_t id) const;
    // Around all that are chosen, or the two of the chosen link.
    [[nodiscard]] std::optional<ObjectBox> ChosenBox() const;
    // In the middle of what is chosen, or held.
    [[nodiscard]] std::optional<Three> HandlesAt() const;
    [[nodiscard]] std::optional<editor::gui::Handles> HandlesIn(const MapView::Seen& seen) const;
    [[nodiscard]] const Hand::Thing* HeldAs(const SceneObject& shown) const;
    // The things as the view shows them, the held ones where they are held.
    [[nodiscard]] std::vector<std::shared_ptr<const SceneObject>> InView() const;

    Session session_;
    Watch watch_; // the map's file and its draft
    MapView view_;
    MapEntry listed_; // as the game was read
    std::unique_ptr<MapFile> file_;
    StepOrder order_;
    std::vector<std::optional<Problem>> whyNoNew_; // of each kind the description has
    bool trayPressed_ = false;

    // The things as they were last looked at.
    bool checked_ = false;
    std::vector<std::shared_ptr<const SceneObject>> followed_;
    Problems own_;
    Problems problems_;
    // What the game was last heard to say about the map, and why it said nothing.
    Problems games_;
    // What it only warned of, and the things as they were when it was asked: of this map it is said while they are so.
    Problems warnings_;
    std::vector<std::shared_ptr<const SceneObject>> warnedOf_;
    std::optional<Phrase> unheard_;
    float still_ = 0; // seconds since the last change
    bool thingsChanged_ = true;
    float shownCut_ = kNoCut;

    std::vector<std::uint64_t> chosen_;
    bool reveal_ = false; // the last of them, in the list
    std::string revealField_;
    std::string filter_;
    Mouse mouse_;
    Wires wires_;
    RouteLines route_;
    std::optional<Question> asked_;
    bool revealLinks_ = false; // in the properties
    bool editing_ = false;

    std::optional<Notice> notice_;
    LinksSaid linksSaid_; // as long
    PendingSave::Outcomes others_; // the files the last save left out of the game; said as long
    std::optional<Phrase> aside_; // where the version not chosen is; said until the next change
    std::string unread_;          // backups that cannot be read, as long
    std::optional<std::string> noBackup_; // why
    std::optional<Phrase> twoVersions_; // another's was found: said until one is chosen
    std::optional<Scene> theirs_;       // the other of the two, as long as it can be read
    std::optional<Notice> outside_;     // why what is outside is not here, as long as it is so
    bool lookOutside_ = true;           // at first too: it may have changed since it was read
    bool mapChanged_ = false;
    std::optional<std::string> notReopened_; // why
    bool wantsSave_ = false;
    bool hears_ = false; // what the game is asked is about this
};

} // namespace editor::level::gui
