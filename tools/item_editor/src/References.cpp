#include "item_editor/References.hpp"

#include "engine/asset/ContentPath.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"

#include <utility>

namespace item_editor {

namespace Base = GYO::Engine::Base;
namespace Io = GYO::Engine::IO;

Result<std::string> ContentPathOf(const std::string_view contentRoot, const std::string_view file) {
    const auto refuse = [&](std::string message, std::string detail) {
        return Base::Err(Error::Make(ErrorCode::InvalidReference, std::move(message), std::move(detail)));
    };
    if (contentRoot.empty()) return refuse("there is no content root", std::string(file));
    auto names = Io::FS::NativePathWithin(file, contentRoot);
    if (!names) {
        const bool outside = names.error().code == Io::IOErrorCode::PathEscapesRoot;
        return refuse(outside ? "not under the content root " + std::string(contentRoot) : "not a path",
                      Base::CauseDetail(names.error(), file));
    }
    if (names->empty()) return refuse("the content root itself, not a file under it", std::string(file));
    if (!GYO::Engine::Asset::IsRelativeContentPath(*names)) {
        return refuse("its names under the content root are no content path (no '\\', ':' or control character)",
                      std::string(file) + " -> " + *names);
    }
    return std::move(names).value();
}

bool IsContentRoot(const std::string_view contentRoot, const std::string_view folder) {
    if (contentRoot.empty()) return false;
    const auto names = Io::FS::NativePathWithin(folder, contentRoot);
    return names && names->empty();
}

} // namespace item_editor
