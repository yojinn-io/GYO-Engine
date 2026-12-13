#pragma once

#include "asset_builder/Error.hpp"

#include <optional>
#include <string>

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

struct ImportReport final {
    std::string outputPath; // contentRoot joined with path
    std::string catalog;    // the catalog written, as content.json lists it
    bool copied{};          // false: the file already was at that path
    bool added{};           // false: an entry with the id was updated
    std::optional<std::string> previousPath{};
};

// Registers the file (PlanRegistration, PlannedCatalog, asset's WriteCatalog) and copies it into the content root. A type a loader of the
// builder reads is checked as the game reads it: "sound" with the audio Module's WavLoader (48000 Hz PCM16), "model"
// with the model Module's FbxLoader under the entry's settings; the path's format must be the loader's. Other types
// are registered by the catalog's rules only. Nothing is written until all of that passes; then the file (unless it
// already is the file at that path) and the catalog are written by atomic replace, the file first, and the content
// root and the file are read again: the content as asset's ReadContent reads it must be what was planned, the file its
// bytes. The file may not replace (as the file system resolves paths) content.json, the build manifest, a catalog or
// another registered asset's file.
// ReadFailed for a file that cannot be read; WriteFailed for one that cannot be written (the detail names what was
// written before it) and for what does not read back as written; InvalidCatalog for a content root asset refuses or a
// catalog that changed between two reads; InvalidRegistration for what PlanRegistration refuses; InvalidImport for a
// file its loader refuses and a path not of the loader's format; ReplacesKeptFile for a file that would replace one
// it may not; CaseMismatch for a path whose existing folders or file are stored under another spelling (content.json and
// the catalogs included), before anything is written.
[[nodiscard]] Result<ImportReport> ImportAsset(const ImportRequest& request);

} // namespace asset_builder
