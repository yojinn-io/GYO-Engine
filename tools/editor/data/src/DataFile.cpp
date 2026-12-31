#include "editor/data/DataFile.hpp"

#include "editor/foundation/JsonRead.hpp"

#include <utility>

namespace editor::data {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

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

const Chances* DataFile::ChancesOf(const std::string& list) const {
    const auto& all = history_.Current().chances;
    const auto one = all.find(list);
    return one == all.end() ? nullptr : &one->second;
}

std::string DataFile::Write() const {
    if (held_ && history_.Current() == held_->says) return held_->text;
    return detail::FileText(Now()->Root());
}

} // namespace editor::data
