#pragma once

#include "editor/assets/Checks.hpp"
#include "editor/assets/Credits.hpp"
#include "editor/assets/Motion.hpp"
#include "editor/foundation/GameProgram.hpp"
#include "editor/foundation/Project.hpp"
#include "editor/foundation/Saving.hpp"

#include "engine/asset/Catalog.hpp"

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// The raw material of a game's content: what there is of it, what uses it, and bringing it in, exchanging it and taking
// it out. An asset says nothing of who uses it; whoever does names it by its id.
namespace editor::assets {

struct Asset final {
    const AssetKind* kind; // the project's
    bool isPicture = false; // one of a model of that kind
    std::string owner;      // the set it is in; empty: the kind has none
    std::string id;
    std::string path; // a content path
};

struct Use final {
    std::string path;
    std::string member;
    [[nodiscard]] friend bool operator==(const Use&, const Use&) = default;
};

// A file from outside, looked at and not brought in yet. What goes in is what was looked at, whatever becomes of the file.
struct Incoming final {
    std::string id;
    std::string path; // where it goes
    Checked checked;  // with what is wrong with its place, and a model's with what is wrong with its pictures
    std::string source{}; // the file it is from
    std::string owner{};  // the set it goes into
    // Of a model: every picture it is seen with.
    std::vector<Incoming> pictures{};
    // Of a picture: there is another of its name, which stays unless goesIn. One that is there already does not go in.
    bool isOther = false;
    bool goesIn = true;
};

// What is written, one after the other: wherever it stops, the game finds every file a catalog has. No text: the file goes.
[[nodiscard]] std::vector<SavePlan::Write> InOrder(const std::vector<SavePlan::Write>& files, const std::vector<SavePlan::Write>& registrations);

// Each change is written at once, and is one step to go back: it can be megabytes, which no draft holds, and nothing uses
// a new one yet. Going back touches only the files and registrations of that step.
class Assets final {
public:
    [[nodiscard]] static Result<Assets> Open(std::shared_ptr<const Project> project, Workspace workspace);

    // The project was opened again, or other files of it were saved: what there is and what uses it are read again. The steps
    // back stay. With an error all of it is as it was.
    [[nodiscard]] Result<void> Follow(std::shared_ptr<const Project> project);

    // In the order of the catalogs.
    [[nodiscard]] const std::vector<Asset>& All() const noexcept { return all_; }
    // Unknown when there is none.
    [[nodiscard]] Result<Asset> Find(std::string_view id) const;
    [[nodiscard]] Result<std::string> BytesOf(const Asset& asset) const { return ReadText(project_->PathOf(asset.path), kMostSourceBytes); }
    // Who made it; none: nobody wrote it down.
    [[nodiscard]] std::optional<Credit> CreditOf(std::string_view id) const;
    // Every place that names it: in the game's files, in the drafts, and in what is open and saved nowhere. A name in a
    // text that cannot be read counts, without a member.
    [[nodiscard]] std::vector<Use> UsesOf(std::string_view id, std::span<const Candidate> open = {}) const;
    // The others with the same content, as a picture in two sets.
    [[nodiscard]] Result<std::vector<Asset>> SameAs(const Asset& asset) const;

    // The models that are seen with the picture at a content path.
    [[nodiscard]] std::vector<Asset> ModelsWith(std::string_view picture) const;

    // Where the one that is there was brought in from on this computer; none: it is not known, or not there any more.
    [[nodiscard]] std::optional<std::string> SourceOf(std::string_view id) const;

    // What is wrong with what is there: a file that is gone, also a model's picture, one that is not registered.
    [[nodiscard]] Problems Check() const;
    // What is wrong with what sounds at the clips, with the candidates in their files' places.
    [[nodiscard]] Problems CheckSoundings(const std::vector<Candidate>& candidates) const;
    // Everything about each file of the content; not of one that the content in the folder base has as it is.
    [[nodiscard]] Problems CheckAll(const std::string& base) const;

    // name: instead of the file's; of a kind whose assets are in sets, the set's. An error is one of reading; what is wrong
    // with the file is in the answer.
    [[nodiscard]] Result<Incoming> LookAt(std::string_view kind, const std::string& file, std::optional<std::string> name = {}) const;
    // Of a model also what it would no longer do that it does now.
    [[nodiscard]] Result<Incoming> LookAt(const Asset& instead, const std::string& file) const;

    // CannotPlace for one with an error, for two that go to one place, and for a credit that does not say enough.
    [[nodiscard]] Result<void> Import(std::string_view kind, std::vector<Incoming> incoming, const Credit& credit);
    // also: others that SameAs has, which are to stay the same; none of a model. No credit: who made it stays as it is. The
    // pictures a model is not seen with any more go, when nothing else has them.
    [[nodiscard]] Result<void> Replace(const Asset& asset, const Incoming& incoming, const std::vector<Asset>& also = {}, const std::optional<Credit>& credit = {},
                                       std::span<const Candidate> open = {});
    // A copy to a file outside of the game's folders. isOver: in place of one that is there.
    [[nodiscard]] Result<void> Export(const Asset& asset, const std::string& file, bool isOver = false) const;
    // Of a kind that takes new ones, and nothing uses it. A model's pictures go with it, as with Replace.
    [[nodiscard]] Result<void> Remove(const Asset& asset, std::span<const Candidate> open = {});

    [[nodiscard]] bool CanUndo() const noexcept { return done_ > 0; }
    [[nodiscard]] bool CanRedo() const noexcept { return done_ < steps_.size(); }
    // CannotPlace when that takes out what is in use by now.
    [[nodiscard]] Result<void> Undo(std::span<const Candidate> open = {});
    [[nodiscard]] Result<void> Redo(std::span<const Candidate> open = {});

private:
    // A source can be larger than what becomes of it: more bits, more samples a second.
    static constexpr std::size_t kMostSourceBytes = std::size_t{512} * 1024U * 1024U;

    template <class T>
    struct Turn final {
        std::optional<T> before;
        std::optional<T> after;
    };
    struct Registration final {
        std::string catalog; // empty: the first one
        std::string type;
        std::string path;
        std::optional<std::string> settings;
    };
    struct Step final {
        std::map<std::string, Turn<std::string>> files; // by content path
        std::map<std::string, Turn<Registration>> registrations; // by id
        std::map<std::string, Turn<Credit>> credits; // by id
    };

    Assets(std::shared_ptr<const Project> project, Workspace workspace) : project_(std::move(project)), workspace_(std::move(workspace)) {}
    [[nodiscard]] Result<void> ReadAgain();
    [[nodiscard]] Result<std::optional<std::string>> FileAt(const std::string& path) const { return ReadTextIfPresent(project_->PathOf(path), kMostSourceBytes); }
    [[nodiscard]] Problems PlaceProblems(const Incoming& incoming) const;
    [[nodiscard]] Result<Incoming> LookAtModel(const AssetKind& kind, Incoming at, bool isNew) const;
    [[nodiscard]] Incoming LookAtPicture(const AssetKind& kind, const Incoming& model, const NamedPicture& picture, bool isNew) const;
    [[nodiscard]] Problems MovesProblems(const Asset& model, std::string_view after) const;
    // The content paths of the pictures a model has; none: it cannot be read.
    [[nodiscard]] const std::optional<std::vector<std::string>>& PicturesOf(const Asset& model) const;
    // To step: the asset goes, and what its registration says with it.
    [[nodiscard]] Result<void> TakeOut(const std::string& id, Step& step) const;
    // As well: those pictures of the model that only it has, but the ones that stay.
    [[nodiscard]] Result<void> TakeOutPictures(const Asset& model, const std::vector<Incoming>& staying, Step& step, std::span<const Candidate> open) const;
    void Remember(const Incoming& incoming);
    [[nodiscard]] Result<void> Do(Step step, std::span<const Candidate> open);
    [[nodiscard]] Result<void> Write(const Step& step, bool back, std::span<const Candidate> open);

    std::shared_ptr<const Project> project_;
    Workspace workspace_;
    GYO::Engine::Asset::Content content_;
    Credits credits_;
    std::vector<Asset> all_;
    std::vector<Step> steps_;
    std::size_t done_ = 0; // of steps_; the rest can be done again
    std::map<std::string, std::string, std::less<>> sources_; // by id
    mutable ClipLengths lengths_; // only remembers what is read, as
    mutable Remembered<std::vector<std::string>> pictures_;
};

// What the game would find wrong with the candidate in its file's place and does not find now; also when it could not come
// to it for another file that is wrong. An error: it gave no answer. It waits.
[[nodiscard]] Result<Problems> NewlyWrong(const PendingSave::Ask& ask, const Candidate& candidate);

} // namespace editor::assets
