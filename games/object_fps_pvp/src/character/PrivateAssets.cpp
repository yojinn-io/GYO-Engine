#include "object_fps_pvp/character/PrivateAssets.hpp"

#include "character/ModelFiles.hpp"
#include "data/FieldTable.hpp"
#include "data/JsonFields.hpp"

#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/io/helpers/ReadAllText.hpp"

#include <algorithm>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace object_fps_pvp::character {

namespace Base = GYO::Engine::Base;
namespace IO = GYO::Engine::IO;

namespace {

constexpr std::string_view kFile = "private_assets.json";

template <class T>
T Taken(IO::IOResult<T> result) {
    if (!result) throw std::runtime_error(Base::Describe(result.error()));
    return std::move(*result);
}

std::optional<PrivateAssets> Read(const std::string& path) {
    IO::FS::NativeFileSystem files;
    const auto uri = Taken(IO::FS::NativeFileUri(path));
    if (!Taken(files.Exists(uri))) return std::nullopt;
    const auto document = data::ParseDocument(Taken(IO::Helpers::ReadAllTextUtf8(files, uri)));
    const auto json = data::AsObject(document.Root(), "the file");
    data::OnlyMembers(json, {"version", "code"}, "the file");
    if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("version is not 1");
    std::string code = data::String(data::Member(json, "code"), "code");
    const auto digit = [](const char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); };
    if (code.size() != 8 || !std::ranges::all_of(code, digit)) throw std::runtime_error("code is not eight hexadecimal digits: '" + code + "'");
    return PrivateAssets{std::move(code)};
}

} // namespace

bool ReadPrivateAssets(const std::string& root, std::optional<PrivateAssets>& assets, data::FileRefusal& refusal) {
    refusal.path = kFile;
    auto read = data::ReadOrRefuse(refusal.what, [&] { return Read(root + "/" + refusal.path); });
    if (!read) return false;
    assets = std::move(*read);
    return true;
}

std::optional<std::string> PackTrouble(const std::string& pack) {
    try {
        static_cast<void>(ModelFiles(pack));
        return std::nullopt;
    } catch (const std::runtime_error& failure) {
        return failure.what();
    }
}

std::string Describe(const std::optional<PrivateAssets>& assets) {
    return assets ? "private animations " + assets->code : "no private animations";
}

} // namespace object_fps_pvp::character
