#pragma once

#include "engine/base/Result.hpp"
#include "engine/os/OSError.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

// Internal to engine/os: the walk Files::PathAsStored shares between the
// per-OS sources. Each OS gives only the step that reads one name as its
// directory stores it.

namespace GYO::Engine::OS::Detail {

// path in '/' form; its first rootLength bytes (a root such as "/", "C:/" or
// "//server/share/") are kept as written. Every other component is kept or
// replaced in place, so the components, the separators and their count stay as
// written: an empty component, "." and ".." as written; a name by
// storedName(entry, name), where entry is the path as written up to and
// including that name. storedName answers the name the directory stores, or
// nothing when the entry does not exist, after which the rest stays as written.
template <class StoredName>
Base::Result<std::string, OSError> WalkPathAsStored(const std::string_view path, const std::size_t rootLength,
                                                     StoredName&& storedName) {
    std::string out(path.substr(0, rootLength));
    std::size_t at = rootLength;
    while (at <= path.size()) {
        const std::size_t slash = path.find('/', at);
        const std::size_t end = slash == std::string_view::npos ? path.size() : slash;
        const std::string_view written = path.substr(at, end - at);
        if (written.empty() || written == "." || written == "..") {
            out.append(written);
        } else {
            const std::string entry(path.substr(0, end));
            Base::Result<std::optional<std::string>, OSError> stored = storedName(entry, written);
            if (!stored) return Base::Err(std::move(stored.error()));
            if (!stored.value()) {
                out.append(path.substr(at));
                return out;
            }
            out.append(*stored.value());
        }
        if (end == path.size()) break;
        out.push_back('/');
        at = end + 1;
    }
    return out;
}

} // namespace GYO::Engine::OS::Detail
