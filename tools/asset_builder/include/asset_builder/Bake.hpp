#pragma once

#include "asset_builder/Error.hpp"

#include <optional>
#include <string>
#include <vector>

// Bringing a product's content up to date in a configured build directory: the build layer's content target, run
// through the command the build layer wrote (<build>/content/<product>/bake.json), and what its assembly reported
// (report.json beside it). The processing is the assembly's; this is a way in and a report.
namespace asset_builder {

// UTF-8 paths.
struct BakeRequest final {
    std::string buildDirectory; // a configured build directory (the one holding content/<product>/bake.json)
    std::optional<std::string> product; // none: the one product whose content the build directory has
};

// What became of one deployed file other than a catalog, as the assembly reported it.
struct BakeEntry final {
    std::string path;                     // its content path
    std::vector<std::string> ids;         // the ids listing it
    std::string result;                   // processed, cached, kept or copied
    std::optional<std::string> processor; // none when copied
    std::optional<bool> cached;           // whether the cache answered; none when copied
};

struct BakeReport final {
    std::string product;
    std::vector<BakeEntry> entries; // in deployment order
    std::string output;             // everything the build printed
};

// Removes the report of an earlier run, runs bake.json's command and reads the report the assembly wrote.
// Without a product, the one folder of <build>/content holding a bake.json; NotConfigured when there is none or more
// than one (the detail lists them). NotConfigured when bake.json is not there or is not version 1 with a command of strings; BakeFailed when the
// command cannot start, the report says the assembly failed (the detail names the file, its ids and processor and the
// processor's output), the build ends otherwise than with 0, or it wrote no report it reads (the detail has the exit and
// the build's output); WriteFailed when the old report cannot be removed.
[[nodiscard]] Result<BakeReport> Bake(const BakeRequest& request);

} // namespace asset_builder
