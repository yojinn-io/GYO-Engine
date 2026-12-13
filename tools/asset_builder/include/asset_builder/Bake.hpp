#pragma once

#include "asset_builder/Error.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// Bringing a product's content up to date in a configured build directory: the build layer's content target, run
// through the command the build layer wrote (<build>/content/<product>/bake.json), and what its assembly reported
// (the report bake.json names). The processing is the assembly's; this is a way in and a report.
namespace asset_builder {

// UTF-8 paths.
struct BakeRequest final {
    std::string buildDirectory;         // a configured build directory (the one holding content/<product>/bake.json)
    std::optional<std::string> product; // none: the one product whose content the build directory has
};

// What the assembly did with a deployed file: ran its processor, took the processed result from the cache, deployed
// the source because its processor kept it, or copied it (no processor).
enum class BakeResult : std::uint8_t { Processed = 1, Cached, Kept, Copied };

// The report's word for a result ("processed", "cached", "kept", "copied").
[[nodiscard]] const char* ToString(BakeResult result) noexcept;

// What became of one deployed file other than a catalog, as the assembly reported it.
struct BakeEntry final {
    std::string path;             // its content path
    std::vector<std::string> ids; // the ids listing it
    BakeResult result = BakeResult::Copied;
    std::optional<std::string> processor; // none when copied
    std::optional<bool> cached;           // whether the cache answered; none when copied
};

struct BakeReport final {
    std::string product;
    std::vector<BakeEntry> entries; // in deployment order
    std::string output;             // everything the build printed
};

// Removes the report of an earlier run, runs bake.json's command and reads the report the assembly wrote.
// Without a product, the one folder of <build>/content holding a bake.json is the product.
// NotConfigured when there is no such product or, without one asked for, none or more than one (the detail lists
// them); also when bake.json is not version 1 with a command of strings and a report path.
// BakeFailed when the command cannot start; when the report says the assembly failed (the detail names the file, its
// ids and processor and the processor's output); when the build ends otherwise than with 0; or when it wrote no
// report, or one naming a result other than the four (the detail has the exit and the build's output).
// WriteFailed when the old report cannot be removed.
[[nodiscard]] Result<BakeReport> Bake(const BakeRequest& request);

} // namespace asset_builder
