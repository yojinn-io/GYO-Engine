#pragma once

#include "editor/data/FileContent.hpp"
#include "editor/foundation/Problems.hpp"
#include "editor/foundation/Project.hpp"
#include "editor/foundation/Values.hpp"
#include "editor/foundation/Watch.hpp"
#include "editor/foundation/Words.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Every record of a game's data (tools/editor/docs/data-contract.zh-Hant.md): which there are, what each is called, what
// refers to it, and what is wrong with them.
namespace editor::data {

// Those of words.json here; who shows them puts them with the foundation's and the other workspaces'.
[[nodiscard]] const Words& OwnWords();
// With the foundation's.
[[nodiscard]] const Words& AllWords();

// The description's pattern of a file, an id or a line with a record's id in it.
[[nodiscard]] std::string WithId(std::string pattern, std::string_view id);

struct Entry final {
    const RecordKind* kind; // the project's; there while a Records with the entry is
    std::string name; // the file as the index writes it: what a reference by file says
    std::string path; // a content path
    std::string id;   // empty: its kind has none, or it cannot be read
    std::shared_ptr<const FileContent> content; // none: it cannot be read
};

// Where a record is named: a field of another record, or of a thing in a map.
struct Use final {
    std::string path;
    std::optional<std::uint64_t> object; // the thing's id in the scene
    std::string member;
    [[nodiscard]] friend bool operator==(const Use&, const Use&) = default;
};

// They do not change: With makes others, which share the files that are the same.
class Records final {
public:
    // Every file the description's kinds and the maps' scenes are in. sources: as OpenProject's, for a Watch.
    [[nodiscard]] static Records Read(std::shared_ptr<const Project> project, std::vector<SeenFile>* sources = nullptr);

    // Content paths, and what the file there is to say: a record, an index or a scene. None: as if there were no file.
    using Changes = std::map<std::string, std::shared_ptr<const FileContent>, std::less<>>;
    // As they would be with these files. One that an index names now and neither these nor the changes have is read, and is
    // added to sources.
    [[nodiscard]] Records With(const Changes& changes, std::vector<SeenFile>* sources = nullptr) const;

    // In the index's order; none for a kind there is not, or whose index cannot be read.
    [[nodiscard]] const std::vector<Entry>* Of(std::string_view kind) const noexcept;
    // By its id, or by its file as the index writes it: the first, as the game would find it.
    [[nodiscard]] const Entry* Find(std::string_view kind, std::string_view value, bool byFile) const noexcept;
    // By its content path, of any kind; none for one no index names.
    [[nodiscard]] const Entry* EntryAt(std::string_view path) const noexcept;
    // Its name for people: its own, or that of the first record that refers to it as the description says; its id or its
    // file when it has none.
    [[nodiscard]] std::string TitleOf(const Entry& entry) const;
    // In the order of the description's kinds, then the maps. Those in a file that cannot be read are not here.
    [[nodiscard]] std::vector<Use> UsesOf(const Entry& entry) const;

    // The files a place in a file refers to: a member and what is in it, everything when it is empty; in a scene of one
    // of its things. One that is not found is not here.
    [[nodiscard]] std::vector<std::string> NamedIn(std::string_view path, std::optional<std::uint64_t> object, std::string_view under) const;

    // For CheckValues and NewValues: the project's lists, those of the records as they are here.
    [[nodiscard]] const ListIds& Lists() const noexcept { return lists_; }
    // Good while this one is there.
    [[nodiscard]] RecordAt At() const;

    // What the editor itself finds. What only the game knows, and what is wrong in a map, is not here.
    [[nodiscard]] const Problems& Wrong() const noexcept { return problems_; }
    // The values the description does not allow in a map's scene; nothing for another file.
    [[nodiscard]] bool IsScene(std::string_view path) const;
    [[nodiscard]] Problems WrongInScene(std::string_view scene) const;
    [[nodiscard]] const Description& Kinds() const noexcept { return project_->description; }
    [[nodiscard]] const Project& Game() const noexcept { return *project_; }

private:
    // A file as it was read, or as it would be.
    struct File final {
        std::shared_ptr<const FileContent> content;
        std::string why; // it cannot be read; empty and no content: there is none
    };
    struct Named final {
        std::string list;
        bool byFile = false;
        std::string value;
        Use where;
    };

    explicit Records(std::shared_ptr<const Project> project) : project_(std::move(project)) {}

    const File& FileAt(const std::string& path, std::vector<SeenFile>* sources);
    // Says that the file there cannot be read, or that there is none; member: the place that names it.
    void SayNoFile(const std::string& path, const File& file, Severity severity, const Problem& namedAt);
    // Everything below files_ from it.
    void Derive(std::vector<SeenFile>* sources);
    void ListEntries(const RecordKind& kind, std::vector<SeenFile>* sources);
    void CheckEntries(const RecordKind& kind);
    void CheckLines();
    void NoteNamed(const std::vector<Field>& fields, const GYO::Engine::Json::ObjectView& data, const Use& from);
    void NoteScene(const std::string& scene, std::vector<SeenFile>* sources);

    std::shared_ptr<const Project> project_;
    std::map<std::string, File, std::less<>> files_;

    std::map<std::string, std::vector<Entry>, std::less<>> entries_;
    ListIds lists_;
    std::vector<Named> named_;
    Problems problems_;
};

} // namespace editor::data
