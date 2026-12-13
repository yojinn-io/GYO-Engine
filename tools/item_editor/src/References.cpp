#include "item_editor/References.hpp"

#include "engine/io/path/PathUtils.hpp"
#include "engine/os/Files.hpp"

#include <utility>

namespace item_editor {

namespace Base = GYO::Engine::Base;

Result<std::string> AbsolutePath(const std::string_view file) {
    const auto refuse = [&](std::string message, std::string detail) {
        return Base::Err(Error::Make(ErrorCode::InvalidReference, std::move(message), std::move(detail)));
    };
    if (file.empty()) return refuse("an empty path", std::string(file));
    auto absolute = GYO::Engine::OS::Files::MakeAbsolute(file);
    if (!absolute) return refuse("not a path", Base::CauseDetail(absolute.error(), file));
    bool aboveRoot = false; // '..' at the root names the root, as the OS takes it
    return GYO::Engine::IO::Path::RemoveDotSegments(*absolute, aboveRoot);
}

} // namespace item_editor
