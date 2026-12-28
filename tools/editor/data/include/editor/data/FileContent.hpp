#pragma once

#include "editor/foundation/Error.hpp"

#include "engine/json/Document.hpp"

#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace editor::data {

// What a content file says: a record, the index of a kind of them, a scene. The editor knows its outer form only, a JSON
// object. It does not change: an edit makes another, so that the steps of a history and everything computed from it can
// share one.
class FileContent final {
public:
    // InvalidFormat, naming the path, for what is not a JSON object.
    [[nodiscard]] static Result<std::shared_ptr<const FileContent>> Read(std::string_view text, const std::string& path);

    // Compact JSON, numbers as written.
    [[nodiscard]] const std::string& Text() const noexcept { return text_; }
    [[nodiscard]] GYO::Engine::Json::Value Root() const { return document_.Root(); }
    [[nodiscard]] GYO::Engine::Json::ObjectView Data() const { return *document_.Root().AsObject(); }

private:
    FileContent(std::string text, GYO::Engine::Json::Document document) : text_(std::move(text)), document_(std::move(document)) {}

    std::string text_;
    GYO::Engine::Json::Document document_;
};

} // namespace editor::data
