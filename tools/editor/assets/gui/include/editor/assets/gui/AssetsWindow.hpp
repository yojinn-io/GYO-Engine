#pragma once

#include "editor/assets/Assets.hpp"
#include "editor/assets/gui/Preview.hpp"
#include "editor/foundation/gui/Look.hpp"

#include <imgui.h>

#include <cstddef>
#include <cstdint>
#include <functional>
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
    };
    // author: who brought something in last.
    [[nodiscard]] static Result<AssetsWindow> Open(std::shared_ptr<const Project> project, Workspace workspace, Elsewhere elsewhere, std::string author);

    // The project was opened again. With an error all of it is as it was.
    [[nodiscard]] Result<void> Follow(std::shared_ptr<const Project> project);
    // It is shown again: what uses an asset may have changed meanwhile.
    void LookAgain();

    // A file it wants: one to bring in of a kind or in place of an asset, or where a copy of one goes.
    struct Wish final {
        enum class To : std::uint8_t { Import = 1, Replace, Export } to;
        std::string of; // the kind or the asset
        std::string extension;
        std::string name; // what a copy is called at first
    };
    [[nodiscard]] std::optional<Wish> TakeWish() { return std::exchange(wish_, std::nullopt); }
    void Give(const Wish& wish, const std::string& file);

    void DrawList(const editor::gui::Speech& speech);
    void DrawView(const editor::gui::Speech& speech, Tools& tools);
    void DrawProperties(const editor::gui::Speech& speech, Pictures& pictures);
    // The one the author clicked; none otherwise. Good until the next change.
    [[nodiscard]] const Problem* DrawProblems(const editor::gui::Speech& speech) const;
    [[nodiscard]] std::vector<editor::gui::Hint> Hints(const editor::gui::Speech& speech) const;
    // Where the author clicked to go: not this workspace's to show.
    [[nodiscard]] std::optional<Use> TakeUse() { return std::exchange(use_, std::nullopt); }

    // By its id, or by the path of its file; one that is not registered is offered to be. False, and nothing is done, for
    // what is no asset.
    bool GoTo(std::string_view idOrPath);
    // The one that is looked at, for GoTo; empty: none.
    [[nodiscard]] const std::string& Place() const noexcept { return shown_; }

    void Undo() { Step(&Assets::Undo); }
    void Redo() { Step(&Assets::Redo); }
    // Not while one is asked about another file.
    [[nodiscard]] bool CanUndo() const noexcept { return !replacing_ && !importing_ && assets_.CanUndo(); }
    [[nodiscard]] bool CanRedo() const noexcept { return !replacing_ && !importing_ && assets_.CanRedo(); }

    [[nodiscard]] const Problems& Wrong() const noexcept { return problems_; }
    [[nodiscard]] const std::string& Author() const noexcept { return author_; }
    [[nodiscard]] const Assets& All() const noexcept { return assets_; }

private:
    enum class Holds : std::uint8_t { Model = 1, Picture, Sound };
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
    };

    AssetsWindow(Assets assets, std::shared_ptr<const Project> project, Elsewhere elsewhere, std::string author);

    [[nodiscard]] static std::optional<Holds> HeldBy(const Asset& asset);
    [[nodiscard]] std::optional<Asset> Shown() const;
    [[nodiscard]] Subject Read(const Asset& asset) const;
    void Look(const std::string& id);
    // What there is may be another by now.
    void Changed();
    void Step(Result<void> (Assets::*step)(std::span<const Candidate>));
    // Says why it was not done; whether it was.
    bool Done(const Result<void>& result);

    void Add(const std::string& kind, const std::string& file);
    // Its name or the kind is another.
    void LookAgainAt(Row& row);
    void ShowRow();
    // What is wrong with a row, with its name beside the others'.
    [[nodiscard]] Problems WrongWith(const Importing& importing, std::size_t row) const;
    void BeginReplace(const Asset& asset, const std::string& file);
    void ShowReplaced();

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

    std::optional<Replacing> replacing_;
    float replacingHeight_ = 0; // of the question about it
    std::optional<Importing> importing_;
    std::optional<Wish> wish_;
    std::optional<Use> use_;
    std::string notDone_; // why, until the next change
};

} // namespace editor::assets::gui
