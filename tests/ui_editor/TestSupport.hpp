#pragma once

#include "doctest/doctest.h"

#include "ui_editor/UiSource.hpp"

#include "engine/ui/UiDocumentCodec.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>

namespace ui_editor_tests {

inline const std::filesystem::path kFixtures = std::filesystem::path(GYO_UI_EDITOR_FIXTURES);
// A copy of a game's gyo.ui (tests/ui_editor/fixtures/README.md).
inline const std::filesystem::path kPvpMenu = kFixtures / "pvp_menu.json";
// pvp_menu.json imported, its font chosen and saved (tests/ui_editor/fixtures/README.md).
inline const std::filesystem::path kPvpMenuSource = kFixtures / "pvp_menu.ui_source.json";
// A font file of the repository's tests, named by its path only.
inline const std::filesystem::path kFont = std::filesystem::path(GYO_UI_EDITOR_FONT);

inline std::string ReadText(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    REQUIRE(in.good());
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

inline void WriteText(const std::filesystem::path& path, const std::string& text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out << text;
    REQUIRE(out.good());
}

inline std::string Utf8(const std::filesystem::path& path) {
    const auto text = path.generic_u8string();
    return {reinterpret_cast<const char*>(text.data()), text.size()};
}

// A fresh empty folder under the build tree.
inline std::filesystem::path WorkDirectory(const std::string& name) {
    const auto path = std::filesystem::path(GYO_UI_EDITOR_WORK) / name;
    std::filesystem::remove_all(path);
    std::filesystem::create_directories(path);
    return path;
}

// The document as the codec writes it: what two documents are compared by (the codec has no equality).
inline std::string CodecText(const ui_editor::UiDocument& document) {
    auto text = GYO::Engine::Ui::UiDocumentCodec::Serialize(document);
    REQUIRE(text.has_value());
    return *text;
}

// A gyo.ui_source of one canvas "main", its font alias "ui" naming font and an image "logo" naming image, and a list
// "rows" whose template holds an image "row_icon" naming icon (paths as written in the file).
inline std::string SourceNaming(std::string font, std::string image, std::string icon) {
    for (std::string* path : {&font, &image, &icon}) {
        std::string escaped;
        for (const char each : *path) {
            if (each == '\\' || each == '"') escaped += '\\';
            escaped += each;
        }
        *path = std::move(escaped);
    }
    return R"({
  "schema": "gyo.ui_source",
  "version": 1,
  "document": {
    "schema": "gyo.ui", "version": 6,
    "design_canvas": {"size": [1280.0, 720.0], "scale_mode": "fit"},
    "fonts": {"ui": ")" + font + R"("},
    "default_font": "ui",
    "colors": {"white": "#FFFFFFFF"},
    "actions": [],
    "bindings": [{"id": "rows", "type": "list<object>", "item_fields": {"label": "string"}}],
    "canvases": [{"id": "main", "backdrop_color": "white", "focus_order": [], "children": [
      {"type": "image", "id": "logo", "rect": {"anchor_min": [0.5, 0.5], "anchor_max": [0.5, 0.5], "pivot": [0.5, 0.5],
        "position": [0.0, 0.0], "size_delta": [64.0, 64.0]}, "texture_asset": ")" + image + R"(",
        "source_uv": [0.0, 0.0, 1.0, 1.0], "tint": {"color": "white"}},
      {"type": "fixed_step_list", "id": "list", "rect": {"anchor_min": [0.5, 0.5], "anchor_max": [0.5, 0.5],
        "pivot": [0.5, 0.5], "position": [0.0, 0.0], "size_delta": [64.0, 64.0]}, "binding": "rows", "max_items": 4,
        "item_step": [0.0, 32.0], "template": [
        {"type": "image", "id": "row_icon", "rect": {"anchor_min": [0.5, 0.5], "anchor_max": [0.5, 0.5],
          "pivot": [0.5, 0.5], "position": [0.0, 0.0], "size_delta": [16.0, 16.0]}, "texture_asset": ")" + icon + R"(",
          "source_uv": [0.0, 0.0, 1.0, 1.0], "tint": {"color": "white"}}]}
    ]}]
  }
}
)";
}

} // namespace ui_editor_tests
