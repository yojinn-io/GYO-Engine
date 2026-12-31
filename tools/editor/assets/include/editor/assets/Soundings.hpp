#pragma once

#include "editor/assets/Assets.hpp"
#include "editor/assets/Motion.hpp"
#include "editor/foundation/History.hpp"
#include "editor/foundation/Saving.hpp"

#include "engine/asset/Catalog.hpp"

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// What sounds at the clips of the game: changing it, and the way of the changes into the game's files. The three files of
// a set change together: a step of one of them alone would be heard as nothing, or refused.
namespace editor::assets {

// The most that gyo.event_sounds has a gain be.
inline constexpr double kMostGain = 4;

// Of which clip, and in which files it is said.
struct ClipPlace final {
    const AssetKind* kind; // the project's, with sounds
    SoundingFiles files;
    std::string model; // the id of the file it is in
    std::string clip;
};

// Changes of the texts of a set. What is needed for a sound and is not there yet is made: a file, and its name in the one
// that names both.
class SoundingEdit final {
public:
    SoundingEdit(const ClipPlace& of, SoundingTexts texts) : of_(of), texts_(std::move(texts)) {}

    // At a moment of its own, whose name nobody has to know.
    SoundingEdit& AddSound(double seconds, const SoundAt& sound);
    // At one that is there; in the place of what sounds at it.
    SoundingEdit& SetSound(std::string_view event, const SoundAt& sound);
    SoundingEdit& AddMarker(double seconds, std::string_view event);
    SoundingEdit& MoveTo(const Moment& moment, double seconds);
    SoundingEdit& Rename(const Moment& moment, std::string_view event);
    // The sound alone where the moment is one the game knows, and with a moment of its own.
    SoundingEdit& TakeSound(const Moment& moment);
    SoundingEdit& TakeMarker(const Moment& moment);

    // InvalidFormat for files that are not as they should be: nothing is changed then.
    [[nodiscard]] Result<SoundingTexts> Done() &&;

private:
    void Set(std::string& text, const std::string& place, std::optional<std::string_view> value);
    void NeedMarkers();
    void AddEvent(double seconds, std::string_view event);

    const ClipPlace& of_;
    SoundingTexts texts_;
    std::optional<Error> error_;
};

// The files of the set a clip is in; none: nothing can sound at it.
[[nodiscard]] std::optional<SoundingFiles> SoundingOf(const Project& project, const Asset& clip);
// How many markers of the set have that name: they all have one sound.
[[nodiscard]] std::size_t MarkersOf(const SoundingTexts& texts, std::string_view event);

// Everything the game would refuse in what sounds at a set's clips, or play as nothing: a clip that is not there, a moment
// beyond it, a sound that is none, how loud it is. Of the files as they are with the candidates in their places.
[[nodiscard]] Problems CheckSounding(const Project& project, const GYO::Engine::Asset::Content& content, const SoundingFiles& files,
                                     const std::vector<Candidate>& candidates, ClipLengths& lengths);
// The game's answer with that added to it: it says nothing itself of what it reads only when it plays.
[[nodiscard]] PendingSave::Ask Checking(std::shared_ptr<const Project> project, PendingSave::Ask ask);

// What is open of it, each set with its steps. It is saved with everything else.
class Soundings final : public Savable {
public:
    Soundings(std::shared_ptr<const Project> project, Workspace workspace) : workspace_(std::move(workspace)) { Follow(std::move(project)); }
    // What others changed is read again where nothing was changed here, and every draft is taken up.
    void Follow(std::shared_ptr<const Project> project);

    // The set's texts as they are now: a draft of them is taken up again.
    [[nodiscard]] Result<SoundingTexts> Read(const SoundingFiles& files);
    // The next step of a set that was read; in a drag, its new state.
    void Change(const SoundingFiles& files, SoundingTexts texts);
    void BeginDrag(const SoundingFiles& files) { sets_.at(files.from).history.BeginTransaction(); }
    void EndDrag(const SoundingFiles& files) { sets_.at(files.from).history.EndTransaction(); }

    [[nodiscard]] bool CanUndo(const std::string& from) const;
    [[nodiscard]] bool CanRedo(const std::string& from) const;
    void Undo(const std::string& from) { sets_.at(from).history.Undo(); }
    void Redo(const std::string& from) { sets_.at(from).history.Redo(); }

    [[nodiscard]] KeptIn WhereKept() const;
    // The files that are not in the game as they are here, without those that are to go.
    [[nodiscard]] std::vector<Candidate> Changed() const;
    // Why a file is a draft, as the last save has it.
    [[nodiscard]] const Problems& Wrong() const noexcept { return wrong_; }

    [[nodiscard]] Result<std::vector<SaveRequest>> BeginSave() override;
    void EndSave(const PendingSave::Outcomes* outcomes) override;

private:
    struct Set final {
        SoundingFiles files;
        SoundingTexts disk;
        std::map<std::string, FileVersion> bases;
        History<SoundingTexts> history;
        SoundingTexts saving{}; // what BeginSave gave away
        std::optional<std::uint64_t> kept{}; // the step the drafts are of; 0: of none there is
    };
    // What a save of it does to the game's files.
    [[nodiscard]] static std::vector<SavePlan::Write> Differences(const Set& set);
    [[nodiscard]] Result<SoundingTexts> OnDisk(const SoundingFiles& files, std::map<std::string, FileVersion>& bases) const;
    [[nodiscard]] static bool IsKept(const Set& set) { return Differences(set).empty() || (set.kept && set.history.IsAt(*set.kept)); }

    std::shared_ptr<const Project> project_;
    Workspace workspace_;
    std::map<std::string, Set, std::less<>> sets_; // by the file that names the two others
    Problems wrong_;
};

} // namespace editor::assets
