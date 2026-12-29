#pragma once

#include "asset_builder/Error.hpp"

#include <optional>
#include <string>
#include <vector>

// Importing a file into a content root: the file copied to a content path and registered under an id.
namespace asset_builder {

// UTF-8 paths.
struct ImportRequest final {
    std::string contentRoot; // the folder holding content.json
    std::string file;        // the file to import; only read
    std::string path;        // its relative content path
    std::string id;          // the catalog id
    std::string type;        // the catalog type; given, never guessed from the file
    std::optional<std::string> catalog{};  // as RegistrationRequest::catalog
    std::optional<std::string> settings{}; // a JSON object: the entry's settings (RegistrationRequest::settings)
};

// A file the imported file's loader names by path (asset 5.17), imported with it.
struct ImportedReference final {
    std::string id;   // the entry's id: the one already registered at the path, or one made from the path
    std::string type; // the type the loader names it as
    std::string path; // its content path
    bool copied{};    // false: the file already was at that path
    bool added{};     // false: an entry already had the path
};

// A file the loader names that is not imported, and why; the import goes on without it (a reference's failure is
// that dependency's, not the file's: the game reports it when it loads the file).
struct UnresolvedReference final {
    std::string written; // the path as the file writes it
    std::string reason;
};

struct ImportReport final {
    std::string outputPath; // contentRoot joined with path
    std::string catalog;    // the catalog written, as content.json lists it
    bool copied{};          // false: the file already was at that path
    bool added{};           // false: an entry with the id was updated
    std::optional<std::string> previousPath{};
    std::vector<ImportedReference> references; // in the order the loaders named them, each content path once
    std::vector<UnresolvedReference> unresolved;
};

// Registers the file (PlanRegistration, PlannedCatalog, asset's WriteCatalog) and copies it into the content root. A type a loader of the
// builder reads is checked as the game reads it: "sound" with the audio Module's WavLoader (48000 Hz PCM16), "model"
// with the model Module's FbxLoader under the entry's settings, "voxel_map" and "voxel_region" with the voxel_map
// Module's loaders, "nav_mesh" and "nav_tile" with the navigation Module's; the path's format must be the loader's. Other types are registered by the catalog's rules only.
// The files the loader names by path come with it, and theirs in turn: each is read from beside the file as written
// (the file's folder joined with the written path), checked by its type's loader the same way, copied to the content
// path the loader resolved, and registered as the type the loader names, in the file's catalog. Its id is the one
// already registered at that path (as that type), or the file's id, '.', and the path from the file's folder with
// '/' as '.' and the last extension dropped (maps/m/map.json's regions/r_0_0.json under id game.map.m:
// game.map.m.regions.r_0_0). A reference that is not a content path, has no file beside the file, or is outside the
// file's folder with no entry at its path (no id can be made: import it first) is reported in unresolved, not
// refused. Nothing is written until all of that passes; then the files (unless one already is the file at its path)
// and the catalog are written by atomic replace, the files first, and the content root and the files are read again:
// the content as asset's ReadContent reads it must be what was planned, the files their bytes. A file may not replace
// (as the file system resolves paths) content.json, the build manifest, a catalog or another registered asset's
// file: one already registered at a reference's path is left as it is when it has the same bytes.
// ReadFailed for a file that cannot be read; WriteFailed for one that cannot be written (the detail names what was
// written before it) and for what does not read back as written; InvalidCatalog for a content root asset refuses or a
// catalog that changed between two reads; InvalidRegistration for what PlanRegistration refuses; InvalidImport for a
// file its loader refuses and a path not of the loader's format (a reference's file too); InvalidRegistration also for
// a reference whose path is registered as another type or whose made id is registered at another path;
// ReplacesKeptFile for a file that would replace one
// it may not; CaseMismatch for a path whose existing folders or file are stored under another spelling (content.json and
// the catalogs included), before anything is written.
[[nodiscard]] Result<ImportReport> ImportAsset(const ImportRequest& request);

} // namespace asset_builder
