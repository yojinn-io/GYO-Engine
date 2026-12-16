#pragma once

#include "asset_builder/Error.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// The output record, gyo.asset_build_outputs version 1: the outputs each build last made, written by AssetBuilder only.
// It is asset_build.outputs.json beside the manifest, listed in no catalog. A build removes what its source made before
// and makes no more (an item taken out of the item database), and only what the record says it made: it does not
// guess from the manifest's ids which files are its own.
namespace asset_builder {

inline constexpr std::string_view kOutputRecordName = "asset_build.outputs.json";
inline constexpr std::string_view kOutputRecordSchema = "gyo.asset_build_outputs";
inline constexpr std::uint64_t kOutputRecordVersion = 1;

struct RecordedOutput final {
    std::string id;
    std::string path; // a relative content path

    [[nodiscard]] friend bool operator==(const RecordedOutput&, const RecordedOutput&) = default;
};

struct RecordedBuild final {
    std::string source;                  // a relative content path
    std::vector<RecordedOutput> outputs; // in the order made

    [[nodiscard]] friend bool operator==(const RecordedBuild&, const RecordedBuild&) = default;
};

struct OutputRecord final {
    std::vector<RecordedBuild> builds;

    [[nodiscard]] const RecordedBuild* Find(std::string_view source) const noexcept;

    [[nodiscard]] friend bool operator==(const OutputRecord&, const OutputRecord&) = default;
};

// InvalidManifest naming the first value that breaks a rule, as builds[0].outputs[1].path: the text is not JSON; a
// member is missing, of another kind, or one this version does not have; the schema or version is not this one; a
// source or a path is not a relative content path; an id is not an asset id; two builds have one source.
[[nodiscard]] Result<OutputRecord> ParseOutputRecord(std::string_view text);

// The record as AssetBuilder writes it: one build per line group, one output per line, ending in a newline.
[[nodiscard]] std::string OutputRecordText(const OutputRecord& record);

} // namespace asset_builder
