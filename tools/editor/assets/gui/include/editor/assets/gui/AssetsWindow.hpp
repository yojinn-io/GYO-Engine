#pragma once

#include "editor/assets/Assets.hpp"
#include "editor/assets/Soundings.hpp"
#include "editor/assets/gui/Preview.hpp"
#include "editor/assets/gui/Timeline.hpp"
#include "editor/foundation/Background.hpp"
#include "editor/foundation/gui/Look.hpp"

#include <imgui.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// The assets' workspace: the raw material of the game by its kinds, the one that is looked at, bringing in new ones and
// exchanging one for another after a look at both. The editor's window gives each part its place, asks for the files it
// wants, and has what is open elsewhere.
namespace editor::assets::gui {

class AssetsWindow final {
public:
    struct Elsewhere final {
        // What is open there, as it is there: an asset may be in use only there yet.
        std::function<std::vector<Candidate>()> open;
        // What people call a place; empty for one nobody there knows.
        std::function<std::string(const editor::gui::Speech& speech, const Use& use)> nameOf;
        // How loud a group of sounds is; none: the game has none of that name.
        std::function<std::optional<double>(const std::string& group)> volumeOf;
    };
    // author: who brought something in last.
    [[nodiscard]] static Result<AssetsWindow> Open(std::shared_ptr<const Project> project, Workspace workspace, Elsewhere elsewhere, std::string author);

    // The project was opened again. With an error all of it is as it was.
    [[nodiscard]] Result<void> Follow(std::shared_ptr<const Project> project);
    // It is shown again: what uses an asset may have changed meanwhile.
    void LookAgain();

    // A file it wants: one to bring in of a kind, or all of a folder, or in place of an asset, or where a copy of one goes.
    struct Wish final {
        // A sound that is brought in for a clip: at which moment; empty: a new one where the time is.
        struct Onto final {
            std::string clip;
            std::string event;
        };
        enum class To : std::uint8_t { Import = 1, ImportFolder, Replace, Export } to;
        std::string of; // the kind or the asset
        std::string extension;
        std::string name; // what a copy is called at first
        std::optional<Onto> onto{};
    };
    [[nodiscard]] std::optional<Wish> TakeWish() { return std::exchange(wish_, std::nullopt); }
    void Give(const Wish& wish, const std::string& file);

    void DrawList(const editor::gui::Speech& speech);
    void DrawView(const editor::gui::Speech& speech, Tools& tools);
    void DrawProperties(const editor::gui::Speech& speech, Pictures& pictures);
    // Below all three, as wide as the window: a clip over its time. 0: there is none to be seen.
    [[nodiscard]] float TimelineHeight() const { return preview_.Now().clips ? Timeline::kHeight : 0; }
    void DrawTimeline(const editor::gui::Speech& speech);
    // Once a frame: what is not looked at is not heard.
    void Update(audio_preview::PreviewPlayer& preview, bool isShown);
    // The one the author clicked; none otherwise. Good until the next change.
    [[nodiscard]] const Problem* DrawProblems(const editor::gui::Speech& speech) const;
    [[nodiscard]] std::vector<editor::gui::Hint> Hints(const editor::gui::Speech& speech) const;
    // While nothing is held: they have as many lines then, or all above would move.
    [[nodiscard]] std::vector<editor::gui::Hint> HintsAtRest(const editor::gui::Speech& speech) const;
    // Where the author clicked to go: not this workspace's to show.
    [[nodiscard]] std::optional<Use> TakeUse() { return std::exchange(use_, std::nullopt); }

    // By its id, or by the path of its file; one that is not registered is offered to be. False, and nothing is done, for
    // what is no asset. member: of a file of what sounds at clips; to the clip it is about.
    bool GoTo(std::string_view idOrPath, std::string_view member = {});
    // The one that is looked at, for GoTo; empty: none.
    [[nodiscard]] const std::string& Place() const noexcept { return shown_; }

    // While a clip with sounds is looked at, of what sounds at its set's clips; else of the assets.
    void Undo();
    void Redo();
    // Not while one is asked about another file.
    [[nodiscard]] bool CanUndo() const { return !replacing_ && !importing_ && (place_ ? soundings_.CanUndo(place_->files.from) : assets_.CanUndo()); }
    [[nodiscard]] bool CanRedo() const { return !replacing_ && !importing_ && (place_ ? soundings_.CanRedo(place_->files.from) : assets_.CanRedo()); }

    // What sounds at the clips is saved with everything else.
    [[nodiscard]] Savable& Part() { return soundings_; }
    // What is typed so far is saved as well; what the mouse holds is not before it is let go of.
    [[nodiscard]] Savable& SaveBegins();
    // It is in the document by now, held or not.
    void PutDown();
    // The game is not read again meanwhile.
    [[nodiscard]] bool IsBusy() const { return timeline_.IsHeld(); }
    void Saved();
    [[nodiscard]] KeptIn WhereKept() const { return timeline_.IsChanging() ? KeptIn::Nowhere : soundings_.WhereKept(); }
    [[nodiscard]] std::vector<Candidate> Changed() const { return soundings_.Changed(); }

    [[nodiscard]] const Problems& Wrong() const noexcept { return problems_; }
    [[nodiscard]] const Timeline& Time() const noexcept { return timeline_; }
    [[nodiscard]] const std::string& Author() const noexcept { return author_; }

private:
    enum class Holds : std::uint8_t { Model = 1, Clips, Picture, Sound };
    // Who made it, as it is filled in.
    struct Maker final {
        enum class Who : std::uint8_t { AsBefore, Mine, Another } who = Who::Mine;
        std::string mine;
        Credit another{};
        // None: it is not whole.
        [[nodiscard]] std::optional<Credit> Written() const;
    };
    struct Replacing final {
        std::shared_ptr<const Project> project; // the assets are of
        Asset asset;
        std::string file;
        Incoming incoming;
        std::vector<Asset> same;
        bool alsoSame = true;
        Maker maker;
        std::map<std::string, std::string> others{}; // by a picture's path, the other models that are seen with it
        // Of a model: the game's answer, which there has to be one of. It comes after what is wrong with the file itself.
        enum class Asks : std::uint8_t { Nothing = 1, Waits, Goes } asks = Asks::Nothing;
        std::size_t own = 0;
        std::string noAnswer{};
    };
    struct Row final {
        std::string file;
        std::string name;
        Incoming incoming;
    };
    struct Importing final {
        std::string kind;
        std::vector<Row> rows;
        std::size_t shown = 0;
        Maker maker;
        std::optional<Wish::Onto> onto{};
    };

    AssetsWindow(Assets assets, std::shared_ptr<const Project> project, const Workspace& workspace, Elsewhere elsewhere, std::string author);

    // What a clip can be played on, of one of the kinds it moves.
    struct On final {
        std::vector<std::string> models; // their ids
        std::string shown;               // empty: it fits none
    };

    [[nodiscard]] static Holds HeldBy(const Asset& asset);
    [[nodiscard]] Subject Read(const Asset& asset);
    [[nodiscard]] Subject ReadClip(const Asset& asset);
    void Look(const std::string& id);
    // What happens at the moments of the clip, as the files have it.
    void HearMoments();
    [[nodiscard]] const GYO::Engine::Model::AnimationClip& Clip() const { return preview_.Now().clips->clips[preview_.Now().clip]; }
    void DrawClip(const editor::gui::Speech& speech);
    // Changes the texts from: of the moment they are of.
    void Edit(SoundingTexts from, const std::function<void(SoundingEdit&)>& change);
    // One that was changed by the mouse is changed in the file.
    void Put(const Timeline::Hand& hand);
    // In the place of what sounds at that moment; empty: at a new one where the time is.
    void Attach(const std::string& sound, const std::string& event);
    void TakeOut();
    void DrawChosen(const editor::gui::Speech& speech, const Strip& strip);
    // The sounds there are and one from outside, in a popup of that name; the one that is clicked is attached.
    void DrawSounds(const editor::gui::Speech& speech, const char* popup, const std::string& event);
    // Of a new one where the time is, or what the chosen one is to be instead.
    void DrawMarkerChoice(const editor::gui::Speech& speech, bool isRenamed);
    void UseClipKeys();
    void DrawClipSounds(const editor::gui::Speech& speech);
    // Another clip of the set is of that moment too.
    [[nodiscard]] bool IsNamedTwice(const Moment& moment) const;
    void FindUses(); // of the one that is looked at
    // What is open and saved nowhere, here and elsewhere.
    [[nodiscard]] std::vector<Candidate> OpenNow() const;
    void FindProblems();
    // What there is may be another by now.
    void ReadAgain();
    // After a step back or on again.
    void Stepped();
    void Step(Result<void> (Assets::*step)(std::span<const Candidate>));
    // Says why it was not done; whether it was.
    bool Done(const Result<void>& result);

    // name: as LookAt's.
    void Add(const std::string& kind, const std::string& file, const std::optional<Wish::Onto>& onto = std::nullopt, std::optional<std::string> name = std::nullopt);
    bool AddRow(const std::string& kind, const std::string& file, const std::optional<Wish::Onto>& onto, std::optional<std::string> name);
    void AddAll(const std::string& kind, const std::string& folder);
    // Its name or the kind is another.
    void LookAgainAt(Row& row);
    void ShowRow();
    // What is wrong with a row, with its name beside the others'.
    [[nodiscard]] Problems WrongWith(const Importing& importing, std::size_t row) const;
    void BeginReplace(const Asset& asset, std::string file); // of its own: it may be the one of before
    void ShowReplaced();
    // Anew: what it reads may be another by now.
    void AskTheGame();
    void HearTheGame();
    // A model that is not in yet, with the pictures it would have.
    [[nodiscard]] Subject ModelIn(const Incoming& incoming, const ModelRules& rules);
    void DrawNewPictures(const editor::gui::Speech& speech);

    void DrawImported(const editor::gui::Speech& speech);
    void DrawRow(const editor::gui::Speech& speech);
    void DrawKinds(const editor::gui::Speech& speech);
    void DrawAsset(const editor::gui::Speech& speech, const Asset& asset, Pictures& pictures);
    void DrawPictures(const editor::gui::Speech& speech, Pictures& pictures);
    void DrawUses(const editor::gui::Speech& speech, const Asset& asset);
    void DrawRemove(const editor::gui::Speech& speech, const Asset& asset);
    // Over the foot of the view.
    void DrawReplacing(const editor::gui::Speech& speech, ImVec2 low, ImVec2 high);
    void DrawMaker(const editor::gui::Speech& speech, Maker& maker, bool canStay) const;
    void DrawNotDone(const editor::gui::Speech& speech) const;

    Assets assets_;
    std::shared_ptr<const Project> project_;
    Workspace workspace_;
    Elsewhere elsewhere_;
    std::string author_;
    Problems problems_;

    Holds holds_ = Holds::Model;
    std::string filter_;
    std::string shown_; // the id
    bool reveal_ = false;
    std::vector<Use> uses_;
    std::vector<Asset> models_; // that have the picture which is shown
    Preview preview_;
    Timeline timeline_;
    std::uint32_t clip_ = 0;                  // of the file's
    std::vector<On> on_;                      // of each kind the clip moves
    std::map<std::string, std::string> onto_; // the model that was chosen, by its kind and set
    std::string wanted_;                      // to be looked at with the next frame
    std::map<std::string, Subject> read_;     // models and sounds, by their ids, until something changes
    Soundings soundings_;
    std::optional<ClipPlace> place_; // of the clip that is looked at, when sounds can be at it
    SoundingTexts texts_;            // of its set
    std::string soundFilter_;

    std::optional<Replacing> replacing_;
    std::optional<Background<Problems>> game_; // also of one that is not waited for any more: it cannot be stopped
    Background<Problems>::Clock::time_point gameUntil_{};
    float replacingHeight_ = 0; // of the question about it
    std::optional<Importing> importing_;
    std::optional<Wish> wish_;
    std::optional<Use> use_;
    std::string notDone_; // why, until the next change
    std::string noneIn_;  // the extension a folder had no file of
};

} // namespace editor::assets::gui
