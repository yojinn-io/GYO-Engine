#pragma once

#include "doctest/doctest.h"

#include "engine/json/Document.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

namespace item_editor_tests {

inline const std::filesystem::path kShipped = std::filesystem::path(GYO_ITEM_EDITOR_FIXTURES) / "shipped";
inline const std::filesystem::path kShippedDocument = kShipped / "items" / "items.item_db.json";

inline std::string ReadText(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    REQUIRE(in.good());
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

inline void WriteText(const std::filesystem::path& path, const std::string_view text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out << text;
    REQUIRE(out.good());
}

inline std::string Utf8(const std::filesystem::path& path) {
    const auto text = path.generic_u8string();
    return {reinterpret_cast<const char*>(text.data()), text.size()};
}

// A fresh, empty folder under the build tree.
inline std::filesystem::path WorkFolder(const std::string& name) {
    const auto path = std::filesystem::path(GYO_ITEM_EDITOR_WORK) / name;
    std::filesystem::remove_all(path);
    std::filesystem::create_directories(path);
    return path;
}

// The shipped document's text.
inline std::string ShippedText() {
    return ReadText(kShippedDocument);
}

// A copy of the shipped fixture folder under the build tree, fresh.
inline std::filesystem::path CopyOfShipped(const std::string& name) {
    const auto path = WorkFolder(name);
    std::filesystem::copy(kShipped, path, std::filesystem::copy_options::recursive);
    return path;
}

// A JSON value held with its document.
class JsonValue final {
public:
    explicit JsonValue(const std::string_view text) : document_(Parse(text)) {}
    [[nodiscard]] GYO::Engine::Json::Value Get() const { return document_.Root(); }

private:
    static GYO::Engine::Json::Document Parse(const std::string_view text) {
        auto document = GYO::Engine::Json::Parse(text);
        REQUIRE(document.has_value());
        return std::move(document).value();
    }
    GYO::Engine::Json::Document document_;
};

} // namespace item_editor_tests
