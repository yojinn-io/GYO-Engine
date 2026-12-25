#include "voxel_map_editor/NavBake.hpp"

#include "JsonRules.hpp"
#include "NavTexts.hpp"

#include <regex>
#include <utility>

// A baked surface on disk: saved over the previous one, and checked against what it would be baked from.
namespace voxel_map_editor {
namespace {

using namespace JsonRules;
using namespace NavParts;

// The tiles an index lists under a name BakeNav gives, also an index of an older format this version no longer reads.
std::vector<std::string> ListedTiles(const std::string_view indexText) {
    static const std::regex kTileFile(std::string(kNavTileDirectory) + "/t_-?[0-9]+_-?[0-9]+_[0-9a-f]{16}\\.json");
    std::vector<std::string> files;
    const auto document = Json::Parse(indexText);
    if (!document) return files;
    const auto root = document->Root().AsObject();
    if (!root) return files;
    const auto tiles = Get(*root, "tiles").AsArray();
    if (!tiles) return files;
    for (const Json::Value tile : *tiles) {
        const auto entry = tile.AsObject();
        if (!entry) continue;
        const auto file = Get(*entry, "file").AsString();
        if (file && std::regex_match(std::string(*file), kTileFile)) files.emplace_back(*file);
    }
    return files;
}

} // namespace

std::string NavBodyDirectory(const std::string_view navDirectory, const std::string_view body) {
    return std::string(navDirectory) + "/" + std::string(body);
}

Result<std::vector<std::string>> SaveNav(const std::string& directory, const BakedNav& baked) {
    const std::string index = directory + "/" + std::string(kNavIndexFile);
    std::vector<std::string> previous;
    if (const auto text = ReadText(index, Nav::kMaxNavMeshTextBytes); text) previous = ListedTiles(*text);
    for (const BakedTile& tile : baked.tiles) {
        std::erase(previous, tile.file);
        if (auto written = WriteFileReplacing(directory + "/" + tile.file, tile.text); !written) return Base::Err(std::move(written).error());
    }
    if (auto written = WriteFileReplacing(index, baked.index); !written) return Base::Err(std::move(written).error());
    for (const std::string& tile : previous) {
        if (auto removed = RemoveFileIfPresent(directory + "/" + tile); !removed) return Base::Err(std::move(removed).error());
    }
    return previous;
}

Result<NavState> CheckNav(const std::string& directory, const NavSource& source) {
    const auto index = ReadText(directory + "/" + std::string(kNavIndexFile), Nav::kMaxNavMeshTextBytes);
    if (!index) return Base::Err(index.error());
    const auto mesh = Nav::ParseNavMesh(*index);
    if (!mesh) return Base::Err(Refused("the navigation index", mesh.error()));
    NavState state;
    if (mesh->mapSha256 != source.mapSha256) state.stale.push_back("the map changed");
    if (mesh->settingsSha256 != source.settingsSha256 || mesh->body != source.body) {
        state.stale.push_back("the settings or the body table changed");
    }
    if (mesh->buildVersion != kNavBuildVersion) {
        state.stale.push_back("it was baked by '" + mesh->buildVersion + "', this is '" + std::string(kNavBuildVersion) + "'");
    }
    std::vector<std::string> texts;
    for (const Nav::NavTileEntry& entry : mesh->tiles) {
        auto tile = ReadText(directory + "/" + entry.file, Nav::kMaxNavTileTextBytes);
        if (!tile) return Base::Err(std::move(tile).error());
        texts.push_back(std::move(*tile));
    }
    if (const auto read = ReadBack(*index, std::vector<std::string_view>(texts.begin(), texts.end())); !read) return Base::Err(read.error());
    for (const Nav::NavTileEntry& entry : mesh->tiles) {
        if (entry.method == kNavUsualMethod) continue;
        state.notes.push_back(TileName(entry.at) + " was cut the second way (" + entry.method +
                              "), so paths over it may be longer; bake-nav says why and what to do");
    }
    return state;
}

} // namespace voxel_map_editor
