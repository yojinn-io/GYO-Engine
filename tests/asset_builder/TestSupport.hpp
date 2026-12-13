#pragma once

#include "engine/asset/Catalog.hpp"

#include "doctest/doctest.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace asset_builder_tests {

// A model with clips (the model Module's contract fixture): an armature with "Bend" (1 s) and "Hold" (0.5 s).
inline const std::filesystem::path kModelFixture = GYO_ASSET_BUILDER_MODEL;

inline std::vector<std::byte> ReadBytes(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    REQUIRE(in.good());
    const std::vector<char> chars((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::vector<std::byte> bytes(chars.size());
    for (std::size_t index = 0; index < chars.size(); ++index) bytes[index] = static_cast<std::byte>(chars[index]);
    return bytes;
}

inline std::string ReadText(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// The text with line ends as "\n": a checkout may give the repository's files "\r\n" (Git's autocrlf on Windows),
// and the tests compare with the files as committed. JSON reads the same either way.
inline std::string Lf(std::string text) {
    std::erase(text, '\r');
    return text;
}

inline void WriteBytes(const std::filesystem::path& path, const std::vector<std::byte>& bytes) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    REQUIRE(out.good());
}

inline void WriteText(const std::filesystem::path& path, const std::string& text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out << text;
    REQUIRE(out.good());
}

inline std::string Utf8(const std::filesystem::path& path) {
    const auto text = path.generic_u8string();
    return {reinterpret_cast<const char*>(text.data()), text.size()};
}

// A fresh empty folder under the build tree.
inline std::filesystem::path WorkDirectory(const std::string& name) {
    const auto path = std::filesystem::path(GYO_ASSET_BUILDER_WORK) / name;
    std::filesystem::remove_all(path);
    std::filesystem::create_directories(path);
    return path;
}

// Whether names in the folder are looked up ignoring case: the volume decides (macOS and Windows usually do, Linux
// does not), so a CaseMismatch case expects the refusal there and expects none elsewhere.
inline bool IgnoresCase(const std::filesystem::path& folder) {
    WriteText(folder / "CaseProbe", "");
    const bool ignores = std::filesystem::exists(folder / "caseprobe");
    std::filesystem::remove(folder / "CaseProbe");
    return ignores;
}

// Renames a file or folder to another spelling of its name (also where names ignore case).
inline void Respell(const std::filesystem::path& from, const std::filesystem::path& to) {
    const std::filesystem::path step = from.parent_path() / (from.filename().string() + ".respell");
    std::filesystem::rename(from, step);
    std::filesystem::rename(step, to);
}

// The text with the first `from` replaced by `to`; `from` must be there.
inline std::string Replaced(std::string text, const std::string_view from, const std::string_view to) {
    const std::size_t at = text.find(from);
    REQUIRE(at != std::string::npos);
    text.replace(at, from.size(), to);
    return text;
}

// The entry with that id in any catalog, or null.
inline const GYO::Engine::Asset::CatalogEntry* Entry(const GYO::Engine::Asset::Content& content, const std::string& id) {
    for (const GYO::Engine::Asset::Catalog& catalog : content.catalogs) {
        for (const GYO::Engine::Asset::CatalogEntry& entry : catalog.assets) {
            if (entry.id.Text() == id) return &entry;
        }
    }
    return nullptr;
}

// A content root: content.json listing the catalogs in order, each written as given.
inline void WriteContent(const std::filesystem::path& root,
                         const std::vector<std::pair<std::string, std::string>>& catalogs) {
    std::string list;
    for (const auto& [name, text] : catalogs) {
        list += (list.empty() ? "\"" : ", \"") + name + "\"";
        WriteText(root / name, text);
    }
    WriteText(root / "content.json", "{\n  \"version\": 1,\n  \"catalogs\": [" + list + "]\n}\n");
}

// A RIFF/WAVE file of integer PCM: frames of silence, little-endian.
inline std::vector<std::byte> Wav(const std::uint32_t rate, const std::uint16_t channels, const std::uint16_t bits,
                                  const std::uint32_t frames) {
    std::vector<std::byte> out;
    const auto u32 = [&](const std::uint32_t value) {
        for (int shift = 0; shift < 32; shift += 8) out.push_back(static_cast<std::byte>((value >> shift) & 0xFFU));
    };
    const auto u16 = [&](const std::uint16_t value) {
        out.push_back(static_cast<std::byte>(value & 0xFFU));
        out.push_back(static_cast<std::byte>(value >> 8U));
    };
    const auto tag = [&](const char* text) {
        for (int index = 0; index < 4; ++index) out.push_back(static_cast<std::byte>(text[index]));
    };
    const std::uint32_t blockAlign = channels * (bits / 8U);
    const std::uint32_t dataBytes = frames * blockAlign;
    tag("RIFF");
    u32(36U + dataBytes);
    tag("WAVE");
    tag("fmt ");
    u32(16U);
    u16(1U);
    u16(channels);
    u32(rate);
    u32(rate * blockAlign);
    u16(static_cast<std::uint16_t>(blockAlign));
    u16(bits);
    tag("data");
    u32(dataBytes);
    out.resize(out.size() + dataBytes, std::byte{0});
    return out;
}

// Every file under a folder and its bytes, to tell that nothing changed.
inline std::map<std::string, std::vector<std::byte>> Snapshot(const std::filesystem::path& root) {
    std::map<std::string, std::vector<std::byte>> files;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root)) {
        if (entry.is_regular_file()) files[Utf8(std::filesystem::relative(entry.path(), root))] = ReadBytes(entry.path());
    }
    return files;
}

} // namespace asset_builder_tests
