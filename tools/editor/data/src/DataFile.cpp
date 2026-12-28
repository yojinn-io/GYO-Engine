#include "editor/data/DataFile.hpp"

#include "editor/foundation/JsonRead.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Writer.hpp"

#include <cstddef>
#include <utility>

namespace editor::data {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

// What fits in here is one line of a file, so that a row of a table is one, and a change of it shows as one.
constexpr std::size_t kWidth = 120;
constexpr std::size_t kIndent = 2;

std::string OneLine(const Json::Value& value) {
    std::string text;
    Json::Writer writer(text, {.indent = kIndent, .lines = 0});
    Json::WriteValue(writer, value);
    // A parsed value is representable; only memory can fail.
    const auto finished = writer.Finish();
    GYO_ASSERT(finished.has_value());
    return text;
}

// before: how much of its first line is taken. The whole file is never one line.
void Print(std::string& text, const Json::Value& value, const std::size_t depth, const std::size_t before) {
    const auto object = value.AsObject();
    const auto list = value.AsArray();
    const std::string line = OneLine(value);
    const bool hasParts = (object && object->Size() > 0) || (list && list->Size() > 0);
    if (!hasParts || (depth > 0 && before + line.size() <= kWidth)) {
        text += line;
        return;
    }
    const std::string indent((depth + 1) * kIndent, ' ');
    const char* between = "\n";
    const auto print = [&](const std::string& key, const Json::Value& one) {
        text += std::exchange(between, ",\n") + indent + key;
        Print(text, one, depth + 1, indent.size() + key.size());
    };
    text += object ? '{' : '[';
    if (object) {
        for (const Json::Member member : *object) print(detail::Quoted(member.key) + ": ", member.value);
    } else {
        for (const Json::Value one : *list) print("", one);
    }
    text += "\n" + std::string(depth * kIndent, ' ') + (object ? '}' : ']');
}

} // namespace

Result<std::shared_ptr<const FileContent>> FileContent::Read(const std::string_view text, const std::string& path) {
    auto document = Json::Parse(text);
    if (!document) return Base::Err(detail::Invalid("not JSON", Base::CauseDetail(document.error(), path)));
    if (!document->Root().AsObject()) return Base::Err(detail::Invalid("not a JSON object", path));
    std::string compact = detail::TextOf(document->Root());
    return std::shared_ptr<const FileContent>(new FileContent(std::move(compact), std::move(*document)));
}

Result<DataFile> DataFile::Read(std::string text, std::string path) {
    auto content = FileContent::Read(text, path);
    if (!content) return Base::Err(std::move(content).error());
    const State says{std::move(*content)};
    return DataFile(Held{std::move(text), says}, std::move(path), says);
}

DataFile DataFile::New(std::shared_ptr<const FileContent> content, std::string path) {
    return DataFile(std::nullopt, std::move(path), State{std::move(content)});
}

Result<void> DataFile::Set(const std::span<const Change> changes, const std::map<std::string, Chances>& chances) {
    std::string text = Now()->Text();
    for (const Change& change : changes) {
        auto changed = detail::WithMember(text, change.member, change.value);
        if (!changed) return Base::Err(std::move(changed).error());
        text = std::move(*changed);
    }
    auto content = FileContent::Read(text, path_);
    if (!content) return Base::Err(std::move(content).error());
    State next{std::move(*content), history_.Current().chances};
    for (const auto& [list, one] : chances) next.chances.insert_or_assign(list, one);
    history_.Commit(std::move(next));
    return {};
}

void DataFile::Holds(std::optional<std::string> text) {
    held_.reset();
    if (!text) return;
    auto content = FileContent::Read(*text, path_);
    GYO_ASSERT(content.has_value()); // it is this one's own
    held_ = Held{std::move(*text), State{std::move(*content)}};
}

const Chances* DataFile::ChancesOf(const std::string& list) const {
    const auto& all = history_.Current().chances;
    const auto one = all.find(list);
    return one == all.end() ? nullptr : &one->second;
}

std::string DataFile::Write() const {
    if (held_ && history_.Current() == held_->says) return held_->text;
    std::string text;
    Print(text, Now()->Root(), 0, 0);
    return text += '\n';
}

} // namespace editor::data
