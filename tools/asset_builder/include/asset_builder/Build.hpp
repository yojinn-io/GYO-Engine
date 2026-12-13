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
    std::vector<std::string> registered; // ids added to a catalog
};

struct CheckReport final {
    std::vector<std::string> missing;      // content paths of outputs that are not there
    std::vector<std::string> different;    // content paths of outputs whose bytes are not what a build makes
    std::vector<std::string> unregistered; // ids of outputs no catalog has

    [[nodiscard]] bool UpToDate() const noexcept { return missing.empty() && different.empty() && unregistered.empty(); }
};

// Every build (or the one with the source) is made in memory first: its source read and checked, its converter run,
// its outputs set against the catalogs. An output's id and path both unregistered is registered, as the type its
// converter gives (text for the game's JSON), in the first catalog content.json lists; an id registered at that path
// as that type is left as it is; an id registered at another path or as another type, or a path registered under
// another id, is CatalogMismatch, and the catalog is not changed. Only when every build passes are files written: the
// outputs whose bytes differ, then the catalog, each by atomic replace; then the content root and every output written
// are read again and must be what was planned.
// A refusal writes nothing. A write that fails part way leaves what was written before it, which the error's detail
// names; building again completes it.
// ReadFailed for a file that cannot be read; WriteFailed for one that cannot be written and for files that do not
// read back as written; InvalidCatalog for a content root asset refuses; InvalidManifest for a manifest ParseManifest
// refuses, a source no build has, a parameter the converter does not take or one it needs that is missing;
// NoConverter for a source document of a schema and version, or outputs, no converter takes; InvalidDocument,
// InvalidReference and GameRule from the converter; CatalogMismatch as above; ReplacesKeptFile for an output that
// would replace content.json, a catalog, the manifest, a build's source or another asset's file; CaseMismatch for a
// file it reads (content.json, a catalog, the manifest, a source, a file a converter reads) that is stored under
// another spelling than its content path.
[[nodiscard]] Result<BuildReport> Build(const BuildRequest& request);

// As Build, writing nothing: which outputs and catalog entries are not what a build would make. The same errors as
// Build for what Build refuses; CaseMismatch also for any registered file or build source stored under another
// spelling, every one of them named in its detail.
[[nodiscard]] Result<CheckReport> Check(const BuildRequest& request);

} // namespace asset_builder
