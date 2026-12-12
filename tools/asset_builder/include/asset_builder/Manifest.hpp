#pragma once

#include "asset_builder/Error.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// The build manifest, gyo.asset_build version 1: what AssetBuilder makes in one content root. It is asset_build.json
// beside content.json, listed in no catalog, so assembly never deploys it. Each build names a source document, the
// outputs a converter makes from it (a role per output, with the id and path to register and the format and version
// to write) and the converter's parameters.
namespace asset_builder {

inline constexpr std::string_view kManifestName = "asset_build.json";
inline constexpr std::string_view kManifestSchema = "gyo.asset_build";
inline constexpr std::uint64_t kManifestVersion = 1;

struct BuildOutput final {
    std::string role;   // the converter's name for this output
    std::string id;     // an asset id
    std::string path;   // a relative content path
    std::string format; // the output's schema, for example "gyo.event_sounds"
    std::uint64_t version{};

    [[nodiscard]] friend bool operator==(const BuildOutput&, const BuildOutput&) = default;
};

struct BuildParameter final {
    std::string name;
    std::string value;

    [[nodiscard]] friend bool operator==(const BuildParameter&, const BuildParameter&) = default;
};

struct BuildEntry final {
    std::string source;               // a relative content path
    std::vector<BuildOutput> outputs; // in the order written
    std::vector<BuildParameter> parameters;

    [[nodiscard]] const BuildOutput* Output(std::string_view role) const noexcept;
    [[nodiscard]] const std::string* Parameter(std::string_view name) const noexcept;

    [[nodiscard]] friend bool operator==(const BuildEntry&, const BuildEntry&) = default;
};

struct BuildManifest final {
    std::vector<BuildEntry> builds;

    [[nodiscard]] const BuildEntry* Find(std::string_view source) const noexcept;

    [[nodiscard]] friend bool operator==(const BuildManifest&, const BuildManifest&) = default;
};

// InvalidManifest naming the first value that breaks a rule, as builds[0].outputs.anim_events.id: the text is not
// JSON; a member is missing, of another kind, or one this version does not have; the schema or version is not this
// one; a source or an output path is not a relative content path, or is content.json or the manifest itself; an id is
// not an asset id; two builds have one source; two outputs share an id or a path, or an output's path is a source;
// a parameter is not a string.
[[nodiscard]] Result<BuildManifest> ParseManifest(std::string_view text);

} // namespace asset_builder
