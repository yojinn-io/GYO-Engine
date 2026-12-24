#pragma once

#include "asset_builder/Error.hpp"
#include "asset_builder/Manifest.hpp"

#include "ContentAccess.hpp"

#include "engine/asset/AssetTypeName.hpp"
#include "engine/asset/Catalog.hpp"
#include "engine/json/Document.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// A converter turns one kind of source document into the files of one game's formats. It is chosen by the source's
// schema and version together with every output's role, format and version (a second game that wants other formats
// from the same documents is another converter), and it holds the knowledge of those formats: their members, the
// values the game takes and the type the game reads them as. Where the game's own files are (a settings file it reads)
// comes in as a parameter.
namespace asset_builder::detail {

struct OutputFormat final {
    std::string_view role;
    std::string_view format;
    std::uint64_t version{};
    std::string_view type; // the catalog type the output is registered as
    bool perRecord{};      // made once per record of the source, each with its key: the manifest's id and path have kRecordKey
};

// The files of the content root a build run reads, each read once.
class FileCache final {
public:
    explicit FileCache(std::string root) : root_(std::move(root)) {}

    // The bytes of the file at a content path. ReadFailed when it cannot be read; CaseMismatch when it is stored under
    // another spelling (CheckSpelling).
    [[nodiscard]] Result<std::span<const std::byte>> Read(const std::string& contentPath);

    // The content path of every file read, each once.
    [[nodiscard]] std::vector<std::string> Paths() const;

private:
    std::string root_;
    std::map<std::string, std::vector<std::byte>, std::less<>> files_;
};

// A file a parameter names: its content path and its document, whose root is an object.
struct ParameterFile final {
    std::string path;
    GYO::Engine::Json::Document document;
};

// What a converter is given for one build of the manifest.
struct ConvertInput final {
    const CatalogIndex& index;
    const BuildEntry& build;
    const GYO::Engine::Json::Document& source; // the build's source document, parsed
    FileCache& files;

    // The content path a path written in the source names: resolved against the source's folder by asset's rules
    // (ResolveReferencePath), the only rules a written path is held to. InvalidReference naming `where` when it
    // names no content file.
    [[nodiscard]] Result<std::string> Path(std::string_view reference, const std::string& where) const;

    // The entry a path written in the source names: resolved as Path does, found in the catalogs at exactly one
    // entry, registered with the type typeName. InvalidReference naming `where` otherwise: a path that cannot name a
    // content file, one no entry has, one two entries have, or an entry of another type.
    [[nodiscard]] Result<const GYO::Engine::Asset::CatalogEntry*> Reference(std::string_view reference,
                                                                            std::string_view typeName,
                                                                            const std::string& where) const;

    // The file the parameter `name` names, read and parsed. InvalidManifest when the parameter is not a relative content
    // path; what FileCache::Read gives when the file cannot be read; InvalidDocument when it is not JSON or its root is
    // not an object. The parameter is one the converter takes, which the build has (CheckParameters).
    [[nodiscard]] Result<ParameterFile> Parameter(std::string_view name);

    // As above, with the type a Module's loader of U reads.
    template <class U>
        requires GYO::Engine::Asset::HasAssetTypeName<U>
    [[nodiscard]] Result<const GYO::Engine::Asset::CatalogEntry*> Reference(std::string_view reference,
                                                                            const std::string& where) const {
        return Reference(reference, GYO::Engine::Asset::AssetTypeName<U>::value, where);
    }
};

struct ConvertedOutput final {
    std::string_view role;
    std::string text;
    std::string key{}; // the record's, for a per-record output (non-empty, one per record); empty for the others
};

struct Converter final {
    std::string_view schema; // the source's
    std::uint64_t version{};
    std::span<const OutputFormat> outputs;
    std::span<const std::string_view> parameters; // every one required, no other taken
    // The text of every output by its role: once for an output made once, once per record for a per-record one.
    Result<std::vector<ConvertedOutput>> (*convert)(ConvertInput& input);
};

// Every converter the builder has.
[[nodiscard]] std::span<const Converter* const> Converters();

} // namespace asset_builder::detail
