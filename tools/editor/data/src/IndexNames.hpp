#pragma once

#include "editor/data/Batch.hpp"
#include "editor/data/FileContent.hpp"
#include "editor/foundation/JsonRead.hpp"

#include <algorithm>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

// The files an index names, for this library.
namespace editor::detail {

using data::IndexEdit;

[[nodiscard]] inline bool Has(const std::vector<std::string>& all, const std::string& one) { return std::ranges::find(all, one) != all.end(); }

// theirs with what mine took out of base gone and what it put in there, each after the one it follows in mine.
template <class Goes>
[[nodiscard]] std::vector<std::string> Merged(const std::vector<std::string>& theirs, const IndexEdit& edit, const bool onlyAdds, const Goes& goes) {
    std::vector<std::string> merged = theirs;
    std::erase_if(merged, [&](const std::string& name) { return !onlyAdds && Has(edit.base, name) && !Has(edit.mine, name) && goes(name); });
    auto after = merged.begin();
    for (const std::string& name : edit.mine) {
        if (const auto there = std::ranges::find(merged, name); there != merged.end()) after = std::next(there);
        else if (!Has(edit.base, name) && goes(name)) after = std::next(merged.insert(after, name));
    }
    return merged;
}

[[nodiscard]] inline std::string ListText(const std::vector<std::string>& names) {
    std::string text;
    for (const std::string& name : names) text += (text.empty() ? "[" : ", ") + detail::Quoted(name);
    return text.empty() ? "[]" : text + "]";
}

// The files an index of the kind names, as it writes them; none when it is not one.
[[nodiscard]] inline std::optional<std::vector<std::string>> NamesIn(const std::string& text, const RecordKind& kind) {
    const auto file = data::FileContent::Read(text, kind.index);
    if (!file) return std::nullopt;
    const auto listed = RequireArray((*file)->Data(), kind.member, kind.index);
    if (!listed) return std::nullopt;
    std::vector<std::string> names;
    for (const auto value : *listed) {
        if (const auto name = value.AsString()) names.emplace_back(*name);
    }
    return names;
}

} // namespace editor::detail
