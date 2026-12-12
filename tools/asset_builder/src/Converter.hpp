#pragma once

#include "asset_builder/Error.hpp"
#include "asset_builder/Manifest.hpp"

#include "ContentAccess.hpp"

#include "engine/asset/AssetTypeName.hpp"
#include "engine/asset/Catalog.hpp"
#include "engine/json/Document.hpp"
#include "engine/model/ModelData.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// A converter turns one kind of source document into the files of one game's formats. It is chosen by the source's
// schema and version together with every output's role, format and version (a second game that wants other formats
// from the same documents is another converter), and it holds the knowledge of those formats: their members and the
// values the game takes. Where the game's own files are (a settings file it reads) comes in as a parameter.
namespace asset_builder::detail {

struct OutputFormat final {
    std::string_view role;
    std::string_view format;
    std::uint64_t version{};
};

// The files of the content root a build run reads, each read once, and the models loaded from them.
class FileCache final {
public:
    explicit FileCache(std::string root) : root_(std::move(root)) {}

    [[nodiscard]] const std::string& Root() const noexcept { return root_; }
    // The bytes of the file at a content path. ReadFailed when it cannot be read.
    [[nodiscard]] Result<std::span<const std::byte>> Read(const std::string& contentPath);
    // The entry's file as FbxLoader loads it under the entry's settings. InvalidReference when it does not load.
    [[nodiscard]] Result<const GYO::Engine::Model::ModelData*> Model(const GYO::Engine::Asset::CatalogEntry& entry);

private:
    std::string root_;
    std::map<std::string, std::vector<std::byte>, std::less<>> files_;
    std::map<std::string, GYO::Engine::Model::ModelData, std::less<>> models_;
};

// What a converter is given for one build of the manifest.
struct ConvertInput final {
    const GYO::Engine::Asset::Content& content;
    const CatalogPathIndex& paths;
    const BuildEntry& build;
    const GYO::Engine::Json::Document& source; // the build's source document, parsed
    FileCache& files;

    // The entry a path written in the source names: resolved against the source's folder by asset's rules
    // (ResolveReferencePath through a LoadContext), mapped through the catalog to exactly one id, registered with the
    // type typeName. InvalidReference naming `where` otherwise: a path that cannot name a content file, one no entry
    // has, one two entries have, or an entry of another type.
    [[nodiscard]] Result<const GYO::Engine::Asset::CatalogEntry*> Reference(std::string_view reference,
                                                                            std::string_view typeName,
                                                                            const std::string& where) const;

    template <class U>
        requires GYO::Engine::Asset::HasAssetTypeName<U>
    [[nodiscard]] Result<const GYO::Engine::Asset::CatalogEntry*> Reference(std::string_view reference,
                                                                            const std::string& where) const {
        return Reference(reference, GYO::Engine::Asset::AssetTypeName<U>::value, where);
    }
};

struct Converter final {
    std::string_view schema; // the source's
    std::uint64_t version{};
    std::span<const OutputFormat> outputs;
    std::span<const std::string_view> parameters; // every one required, no other taken
    // The text of each output, in the order of outputs.
    Result<std::vector<std::string>> (*convert)(ConvertInput& input);
};

// Every converter the builder has.
[[nodiscard]] std::span<const Converter* const> Converters();

// The converters, one per source format and output formats.
[[nodiscard]] const Converter& ModelEventsConverter();

} // namespace asset_builder::detail
