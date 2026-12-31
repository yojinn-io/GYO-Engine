#include "object_fps_pvp/world/ContentCheck.hpp"

#include "data/JsonFields.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Writer.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::world {

namespace Json = GYO::Engine::Json;

namespace {

constexpr std::string_view kRequestSchema = "gyo.check_request";
constexpr std::string_view kAnswerSchema = "gyo.check_answer";
constexpr std::int64_t kCheckVersion = 1;

std::string FileName(const Json::ObjectView& object, const std::string_view name) {
    std::string file = data::String(data::Member(object, name), name);
    if (file.empty()) throw std::runtime_error(std::string(name) + " is empty");
    return file;
}

void WriteText(Json::Writer& writer, const std::string_view key, const std::string_view text) {
    writer.Key(key);
    writer.String(text);
}

void WriteMessage(Json::Writer& writer, const data::Words& message) {
    writer.Key("message");
    writer.BeginObject();
    WriteText(writer, "ja", message.ja);
    WriteText(writer, "en", message.en);
    writer.EndObject();
}

} // namespace

std::optional<CheckRequest> ParseCheckRequest(const std::string_view text, std::string& error) {
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the request");
        if (data::String(data::Member(json, "schema"), "schema") != kRequestSchema) {
            throw std::runtime_error("schema is not '" + std::string(kRequestSchema) + "'");
        }
        if (data::Integer(data::Member(json, "version"), "version") != kCheckVersion) {
            throw std::runtime_error("version is not " + std::to_string(kCheckVersion));
        }
        CheckRequest request{.content = FileName(json, "content"), .replace = {}};
        const auto replace = data::Member(json, "replace").AsArray();
        if (!replace) throw std::runtime_error("replace is not an array");
        for (const auto item : replace.value()) {
            const auto one = data::AsObject(item, "a member of replace");
            std::string path = data::ContentPath(data::Member(one, "path"), "path");
            if (std::ranges::find(request.replace, path, &CheckRequest::Replaced::path) != request.replace.end()) {
                throw std::runtime_error("replace has '" + path + "' twice");
            }
            request.replace.push_back({.path = std::move(path), .file = FileName(one, "file")});
        }
        if (data::HasMember(json, "private_assets")) request.privateAssets = FileName(json, "private_assets");
        return request;
    } catch (const std::runtime_error& failure) {
        error = failure.what();
        return std::nullopt;
    }
}

std::string CheckAnswerText(const ContentRead& read) {
    std::string text;
    Json::Writer writer(text, {.indent = 2, .lines = 2});
    writer.BeginObject();
    WriteText(writer, "schema", kAnswerSchema);
    writer.Key("version");
    writer.Int(kCheckVersion);
    writer.Key("checked");
    writer.BeginArray();
    for (const std::string& path : read.checked) writer.String(path);
    writer.EndArray();
    writer.Key("problems");
    writer.BeginArray();
    for (const ContentProblem& problem : read.problems) {
        writer.BeginObject();
        if (!problem.path.empty()) WriteText(writer, "path", problem.path);
        if (problem.what.object) {
            writer.Key("object");
            writer.Uint(*problem.what.object);
        }
        if (!problem.what.member.empty()) WriteText(writer, "member", problem.what.member);
        if (problem.what.message) WriteMessage(writer, *problem.what.message);
        WriteText(writer, "detail", problem.what.detail);
        writer.EndObject();
    }
    writer.EndArray();
    if (!read.unread.empty()) {
        writer.Key("unread");
        writer.BeginArray();
        for (const ContentUnread& unread : read.unread) {
            writer.BeginObject();
            WriteText(writer, "path", unread.path);
            if (unread.object) {
                writer.Key("object");
                writer.Uint(*unread.object);
            }
            WriteText(writer, "because", unread.because);
            writer.EndObject();
        }
        writer.EndArray();
    }
    if (!read.unlisted.empty()) {
        writer.Key("unlisted");
        writer.BeginArray();
        for (const std::string& path : read.unlisted) writer.String(path);
        writer.EndArray();
    }
    if (!read.notices.empty()) {
        writer.Key("notices");
        writer.BeginArray();
        for (const ContentNotice& notice : read.notices) {
            writer.BeginObject();
            WriteText(writer, "path", notice.path);
            WriteMessage(writer, notice.message);
            WriteText(writer, "detail", notice.detail);
            writer.EndObject();
        }
        writer.EndArray();
    }
    writer.EndObject();
    const bool written = writer.Finish().has_value();
    GYO_ASSERT(written && "an answer is JSON");
    text += '\n';
    return text;
}

} // namespace object_fps_pvp::world
