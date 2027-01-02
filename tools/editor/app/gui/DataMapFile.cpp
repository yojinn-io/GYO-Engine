#include "DataMapFile.hpp"

#include "editor/foundation/JsonRead.hpp"
#include "editor/level/Spawns.hpp"

#include <algorithm>
#include <functional>
#include <memory>
#include <vector>

namespace editor::app {
namespace {

namespace Base = GYO::Engine::Base;

std::shared_ptr<const data::FileContent> ContentOf(const data::Documents& documents, const std::string& path) {
    const data::Entry* const entry = documents.All().EntryAt(path);
    return entry != nullptr ? entry->content : nullptr;
}

Error NotThere(std::string what) { return Error::Make(ErrorCode::Unknown, "it is not there", std::move(what)); }

} // namespace

std::optional<MapEntry> DataMapFile::Read() const {
    const auto content = data_ ? ContentOf(data_->Document(), path_) : nullptr;
    if (!content) return std::nullopt;
    auto map = MapIn(content->Data(), path_);
    return map ? std::optional(std::move(*map)) : std::nullopt;
}

Result<void> DataMapFile::Change(const std::span<const level::gui::StartEdit> edits) {
    if (!data_) return Base::Err(NotThere(path_));
    return data_->Change(path_, [&](data::Documents& documents) -> Result<void> {
        using Does = level::gui::StartEdit::Does;
        const auto before = ContentOf(documents, path_); // kept: each change puts another in its place
        if (!before) return Base::Err(NotThere(path_));
        std::vector<std::size_t> gone;
        for (const auto& [does, index, place] : edits) {
            if (does == Does::Remove) {
                gone.push_back(index);
                continue;
            }
            const std::string row = detail::JoinPlace(kSpawns, index);
            const auto now = FindValue(before->Root(), row);
            if (!now) return Base::Err(NotThere(row));
            const auto next = level::WithPlace(detail::TextOf(*now), place);
            if (!next) return Base::Err(next.error());
            if (does == Does::Put) {
                if (auto done = documents.Set(path_, row, *next); !done) return done;
            } else if (auto added = documents.AddRow(path_, kSpawns, *next); !added) {
                return Base::Err(std::move(added).error());
            }
        }
        // The last first: each is where it was then.
        std::ranges::sort(gone, std::greater());
        for (const std::size_t index : gone) {
            if (auto done = documents.RemoveRow(path_, detail::JoinPlace(kSpawns, index)); !done) return done;
        }
        return {};
    });
}

level::gui::Steps DataMapFile::StepsNow() const {
    if (!data_) return {};
    const data::Documents& documents = data_->Document();
    return {documents.CanUndo(path_) ? documents.StepOf(path_) : 0, documents.NextStepOf(path_)};
}

void DataMapFile::EndEdit() {
    if (IsEdited()) data_->EndEdit();
}

} // namespace editor::app
