#pragma once

#include "asset_builder/Error.hpp"

#include <optional>
#include <string>
#include <vector>

// Building a content root's game data from the sources its build manifest (asset_build.json) names, and checking
// that what is there is what a build would make.
namespace asset_builder {

// UTF-8 paths.
struct BuildRequest final {
    std::string contentRoot;           // the folder holding content.json and asset_build.json
    std::optional<std::string> source; // the content path of one build's source; none: every build
};

struct BuildReport final {
    std::vector<std::string> written;    // content paths of outputs replaced or made
    std::vector<std::string> unchanged;  // content paths of outputs that already had those bytes
    std::vector<std::string> registered;   // ids added to a catalog or moved to another path in it
    std::vector<std::string> removed;      // content paths of files of outputs no longer made, removed
    std::vector<std::string> deregistered; // ids of outputs no longer made, taken out of their catalogs
};

struct CheckReport final {
    std::vector<std::string> missing;      // content paths of outputs that are not there
    std::vector<std::string> different;    // content paths of outputs whose bytes are not what a build makes
    std::vector<std::string> unregistered; // ids of outputs no catalog has at their paths
    std::vector<std::string> stale;        // content paths of files of outputs no longer made that a build would remove
    std::vector<std::string> staleEntries; // ids of outputs no longer made that a build would take out of the catalogs
    bool recordOutdated{};                 // the output record is not what a build would write

    [[nodiscard]] bool UpToDate() const noexcept {
        return missing.empty() && different.empty() && unregistered.empty() && stale.empty() && staleEntries.empty() &&
               !recordOutdated;
    }
};

// Every build (or the one with the source) is made in memory first: its source read and checked, its converter run,
// its outputs (a per-record output once per record, its id and path expanded) held to the manifest's rules.
// What the output record (OutputRecord.hpp) says a build made and it no longer makes is taken out: when the source was
// built now, or, building every build, when the manifest no longer has the source. When the catalog has its id at its
// path, its entry moves to the path an output now holds the id at, keeping the rest of the entry and its place, or is
// taken out of its catalog when no output holds the id; its file is removed when no output holds the path; an output
// that holds both its id and its path is left. A catalog that has the id at another path while no output holds the
// id, or the path under another id while no output holds the path, is CatalogMismatch: the author changed it.
// The outputs are then set against the catalogs, the entries taken out left out. An output's id and path both
// unregistered is registered, as the type its converter gives (text for the game's JSON), in the first catalog
// content.json lists; an id registered at that path as that type is left as it is; an id registered as another type,
// or at another path it is not moving from, or a path registered under another id, is CatalogMismatch, and the
// catalog is not changed.
// Only when every build passes are files written: the outputs whose bytes differ, then the catalogs, each by atomic
// replace, then the files taken out removed; then the content root and every output written are read again and must
// be what was planned; last the record, when it changes, read again too.
// A refusal writes nothing. A write that fails part way leaves what was written before it, which the error's detail
// names, and the record as it was; building again completes it.
// ReadFailed for a file that cannot be read; WriteFailed for one that cannot be written or removed and for files that do
// not read back as written; InvalidCatalog for a content root asset refuses; InvalidManifest for a manifest
// ParseManifest refuses, an output record ParseOutputRecord refuses, a source no build has, a parameter the converter
// does not take or one it needs that is missing, an output written once that the converter makes per record or the
// other way round, an expanded output CheckExpanded refuses or whose id or path another output holds, a recorded output
// whose id a build out of scope now holds at another path (with a source: every build must be made to move it), and a
// file a converter reads that a build makes or takes out (it would be read as the last run left it);
// NoConverter for a source document of a schema and version, or outputs, no converter takes; InvalidDocument,
// InvalidReference and GameRule from the converter; CatalogMismatch as above; ReplacesKeptFile for an output that
// would replace, or a recorded output whose removal would remove, content.json, a catalog, the manifest, the record, a
// build's source or another asset's file; CaseMismatch for a file it reads (content.json, a catalog, the manifest, the
// record, a source, a file a converter reads) or an output it writes that is stored under another spelling than its
// content path.
[[nodiscard]] Result<BuildReport> Build(const BuildRequest& request);

// As Build, writing nothing: which outputs and catalog entries are not what a build would make, which outputs it would
// take out, and whether it would write the record anew. The same errors as
// Build for what Build refuses; CaseMismatch also for any registered file or build source stored under another
// spelling, every one of them named in its detail.
[[nodiscard]] Result<CheckReport> Check(const BuildRequest& request);

} // namespace asset_builder
