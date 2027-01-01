#pragma once

// A list of the content whose things a field names (tools-level-objects declaration 3.3), as the level editor is told where
// to read it: a field that names something says which list (FieldTable::Reference), so the description has the lists its
// fields use and no other.

#include "object_fps_pvp/data/Words.hpp"

#include <string>
#include <variant>
#include <vector>

namespace object_fps_pvp::data {

// A file of the content (index) whose member is a list of files next to it, each one a thing of the list.
struct ListedFiles final {
    std::string index;
    std::string member;
};
// One file of the content that is all there is of its kind (a RecordNote's; no field names one).
struct OneFile final {
    std::string file;
};
// Every asset of the type in the content's catalog, or only those that are of these kinds of the raw material
// (world/AssetKinds.hpp), or whose file is in the folder: of two uses of one type, each lists its own.
struct CatalogAssets final {
    std::string type;
    std::vector<std::string> kinds{};
    std::string folder{};
};

struct ContentList final {
    // Its name in the description.
    std::string name;
    Words label;
    std::variant<ListedFiles, OneFile, CatalogAssets> source;
};

} // namespace object_fps_pvp::data
