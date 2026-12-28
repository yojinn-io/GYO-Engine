#pragma once

#include "editor/data/FileContent.hpp"
#include "editor/foundation/JsonRead.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

// The files an index names, for this library.
namespace editor::detail {

[[nodiscard]] inline bool Has(const std::vector<std::string>& all, const std::string& one) { return std::ranges::find(all, one) != all.end(); }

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
