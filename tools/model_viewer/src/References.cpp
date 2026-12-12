#include "model_viewer/References.hpp"

#include "engine/os/Files.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

namespace model_viewer {
namespace {

namespace Base = GYO::Engine::Base;
namespace Files = GYO::Engine::OS::Files;

Error BadReference(std::string message, const std::string_view reference) {
    return Error::Make(ErrorCode::InvalidReference, std::move(message), std::string(reference));
}

// An absolute path in '/' form (OS::Files::MakeAbsolute's): its root, then its names with '.' and '..' taken out.
struct AbsolutePath final {
    std::vector<std::string> root; // {""} for "/", {"C:"} for a drive, {"", "", server, share} for a share
    std::vector<std::string> names;
};

std::vector<std::string> Names(const std::string_view path) {
    std::vector<std::string> names;
    std::size_t start = 0;
    while (start <= path.size()) {
        const std::size_t end = std::min(path.find('/', start), path.size());
        names.emplace_back(path.substr(start, end - start));
        start = end + 1;
    }
    return names;
}

// Takes "" and "." out and lets ".." take out the name before it (none above the root).
void Append(std::vector<std::string>& names, const std::vector<std::string>& more) {
    for (const std::string& name : more) {
        if (name.empty() || name == ".") continue;
        if (name == "..") {
            if (!names.empty()) names.pop_back();
            continue;
        }
        names.push_back(name);
    }
}

AbsolutePath Split(const std::string_view path) {
    AbsolutePath split;
    std::vector<std::string> parts = Names(path);
    std::size_t rootSize = 1; // "/x": "" ; "C:/x": "C:"
    if (path.starts_with("//")) rootSize = 4; // "", "", server, share
    rootSize = std::min(rootSize, parts.size());
    split.root.assign(parts.begin(), parts.begin() + static_cast<std::ptrdiff_t>(rootSize));
    Append(split.names, {parts.begin() + static_cast<std::ptrdiff_t>(rootSize), parts.end()});
    return split;
}

std::string Join(const AbsolutePath& path) {
    std::string text;
    for (const std::string& part : path.root) text += part + "/";
    for (std::size_t i = 0; i < path.names.size(); ++i) text += (i == 0 ? "" : "/") + path.names[i];
    return text;
}

// One name under the OS layer's comparison (case ignored on Windows); unequal when it cannot compare.
bool SameName(const std::string& left, const std::string& right) {
    if (left == right) return true;
    if (left.empty() || right.empty()) return false;
    const auto same = Files::SamePathComponent(left, right);
    return same && *same;
}

Result<AbsolutePath> MadeAbsolute(const std::string_view path) {
    auto absolute = Files::MakeAbsolute(path);
    if (!absolute) {
        return Base::Err(Error::Make(ErrorCode::ReadFailed, "cannot make the path absolute",
                                     Base::CauseDetail(absolute.error(), path)));
    }
    return Split(*absolute);
}

// Every path of the document through convert (ForEachPath); the first error stops it, with where it is.
template <class Convert>
Result<ModelEvents> WithPaths(ModelEvents events, Convert&& convert) {
    auto done = ForEachPath(events, [&](std::string& path, const std::string& where) -> Result<void> {
        auto converted = convert(path);
        if (!converted) return Base::Err(At(where, std::move(converted).error()));
        path = std::move(converted).value();
        return {};
    });
    if (!done) return Base::Err(std::move(done).error());
    return events;
}

} // namespace

Result<void> CheckReference(const std::string_view reference) {
    if (reference.empty()) return Base::Err(BadReference("an empty path", reference));
    if (reference.find('\\') != std::string_view::npos) return Base::Err(BadReference("a path with '\\'", reference));
    // Absolute on any platform: the document is read on all of them.
    const bool drive = reference.size() >= 2 && reference[1] == ':';
    if (reference.front() == '/' || drive) return Base::Err(BadReference("an absolute path", reference));
    // One way to write each file: no empty or "." name, and ".." only as the leading names.
    bool leading = true;
    for (const std::string& name : Names(reference)) {
        if (name.empty() || name == ".") return Base::Err(BadReference("an empty or '.' name in the path", reference));
        if (name != "..") {
            leading = false;
        } else if (!leading) {
            return Base::Err(BadReference("'..' after a name in the path", reference));
        }
    }
    return {};
}

Result<std::string> NormalPath(const std::string_view path) {
    auto absolute = MadeAbsolute(path);
    if (!absolute) return Base::Err(std::move(absolute).error());
    return Join(*absolute);
}

Result<std::string> ReferenceTo(const std::string_view document, const std::string_view file) {
    auto from = MadeAbsolute(document);
    if (!from) return Base::Err(std::move(from).error());
    auto to = MadeAbsolute(file);
    if (!to) return Base::Err(std::move(to).error());
    const bool sameRoot = from->root.size() == to->root.size() &&
                          std::equal(from->root.begin(), from->root.end(), to->root.begin(), SameName);
    if (!sameRoot) return Base::Err(BadReference("not on the document's drive or share", file));
    if (!from->names.empty()) from->names.pop_back(); // the document's folder
    std::size_t common = 0;
    while (common < from->names.size() && common < to->names.size() &&
           SameName(from->names[common], to->names[common])) {
        ++common;
    }
    std::string relative;
    for (std::size_t i = common; i < from->names.size(); ++i) relative += "../";
    for (std::size_t i = common; i < to->names.size(); ++i) relative += to->names[i] + (i + 1 < to->names.size() ? "/" : "");
    if (relative.empty() || relative.ends_with('/')) return Base::Err(BadReference("not a file", file));
    return relative;
}

Result<std::string> ResolveReference(const std::string_view document, const std::string_view reference) {
    if (auto checked = CheckReference(reference); !checked) return Base::Err(std::move(checked).error());
    auto path = MadeAbsolute(document);
    if (!path) return Base::Err(std::move(path).error());
    if (!path->names.empty()) path->names.pop_back(); // the document's folder
    const std::vector<std::string> names = Names(reference);
    const auto up = static_cast<std::size_t>(std::count(names.begin(), names.end(), std::string("..")));
    if (up > path->names.size()) return Base::Err(BadReference("above the root of the document's drive", reference));
    Append(path->names, names);
    return Join(*path);
}

Result<ModelEvents> ResolveReferences(ModelEvents events, const std::string_view document) {
    return WithPaths(std::move(events), [&](const std::string& reference) { return ResolveReference(document, reference); });
}

Result<ModelEvents> ReferencesTo(ModelEvents events, const std::string_view document) {
    return WithPaths(std::move(events), [&](const std::string& file) { return ReferenceTo(document, file); });
}

} // namespace model_viewer
