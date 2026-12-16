#include "Paths.hpp"

#include "engine/os/Files.hpp"

#include <string>
#include <utility>

namespace GYO::Engine::OS {

namespace Detail {

bool IsValidUtf8(const std::string_view text) noexcept {
    std::size_t i = 0;
    while (i < text.size()) {
        const auto lead = static_cast<unsigned char>(text[i]);
        std::size_t length = 0;
        char32_t code = 0;
        if (lead < 0x80) {
            ++i;
            continue;
        }
        if (lead >= 0xC2 && lead <= 0xDF) {
            length = 2;
            code = lead & 0x1Fu;
        } else if (lead >= 0xE0 && lead <= 0xEF) {
            length = 3;
            code = lead & 0x0Fu;
        } else if (lead >= 0xF0 && lead <= 0xF4) {
            length = 4;
            code = lead & 0x07u;
        } else {
            return false;
        }
        if (i + length > text.size()) return false;
        for (std::size_t k = 1; k < length; ++k) {
            const auto next = static_cast<unsigned char>(text[i + k]);
            if ((next & 0xC0u) != 0x80u) return false;
            code = (code << 6) | (next & 0x3Fu);
        }
        // Overlong three- and four-byte forms, surrogates, beyond U+10FFFF.
        if ((length == 3 && code < 0x800) || (length == 4 && code < 0x10000) || (code >= 0xD800 && code <= 0xDFFF) ||
            code > 0x10FFFF) {
            return false;
        }
        i += length;
    }
    return true;
}

OSError RefusedArgument(const OSErrorCode code, std::string message, const std::size_t pathBytes) {
    return OSError::Make(code, std::move(message), "path_bytes=" + std::to_string(pathBytes));
}

Base::Result<void, OSError> CheckPath(const std::string_view utf8Path) {
    if (utf8Path.empty()) return Base::Err(RefusedArgument(OSErrorCode::InvalidPath, "path is empty", 0));
    if (utf8Path.find('\0') != std::string_view::npos) {
        return Base::Err(RefusedArgument(OSErrorCode::InvalidPath, "path contains a NUL byte", utf8Path.size()));
    }
    if (!IsValidUtf8(utf8Path)) {
        return Base::Err(RefusedArgument(OSErrorCode::InvalidEncoding, "path is not valid UTF-8", utf8Path.size()));
    }
    return {};
}

Base::Result<void, OSError> CheckCommand(const std::span<const std::string> command) {
    if (command.empty()) return Base::Err(RefusedArgument(OSErrorCode::InvalidPath, "a command names no program", 0));
    if (auto program = CheckPath(command.front()); !program) return Base::Err(std::move(program).error());
    for (const std::string& argument : command.subspan(1)) {
        if (argument.find('\0') != std::string::npos) {
            return Base::Err(RefusedArgument(OSErrorCode::InvalidPath, "an argument contains a NUL byte", argument.size()));
        }
        if (!IsValidUtf8(argument)) {
            return Base::Err(
                RefusedArgument(OSErrorCode::InvalidEncoding, "an argument is not valid UTF-8", argument.size()));
        }
    }
    return {};
}

std::string_view WithoutTrailingSlashes(std::string_view path) noexcept {
    while (!path.empty() && path.back() == '/') path.remove_suffix(1);
    return path;
}

} // namespace Detail

namespace Files {

Base::Result<std::filesystem::path, OSError> PathFromUtf8(const std::string_view utf8) {
    // Validated first: on Windows the standard library would throw on invalid UTF-8.
    if (!Detail::IsValidUtf8(utf8)) {
        return Base::Err(Detail::RefusedArgument(OSErrorCode::InvalidEncoding, "path is not valid UTF-8", utf8.size()));
    }
    std::u8string text;
    text.reserve(utf8.size());
    for (const char c : utf8) text.push_back(static_cast<char8_t>(c));
    return std::filesystem::path(text);
}

} // namespace Files

} // namespace GYO::Engine::OS
