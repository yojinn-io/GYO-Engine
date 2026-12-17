#include "Converter.hpp"

#include "FileAccess.hpp"
#include "converters/ItemDb.hpp"
#include "converters/ModelEvents.hpp"

#include "engine/asset/ContentPath.hpp"
#include "engine/base/Assert.hpp"

#include <array>
#include <optional>
#include <utility>

namespace asset_builder::detail {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

Error Unusable(std::string message, const std::string& where, const std::string_view what) {
    return Error::Make(ErrorCode::InvalidReference, std::move(message), where + ": " + std::string(what));
}

} // namespace

Result<std::span<const std::byte>> FileCache::Read(const std::string& contentPath) {
    auto found = files_.find(contentPath);
    if (found == files_.end()) {
        if (auto spelled = CheckSpelling(root_, std::span(&contentPath, 1)); !spelled) {
            return Base::Err(std::move(spelled).error());
        }
        auto bytes = ReadFile(Asset::JoinContentRoot(root_, contentPath));
        if (!bytes) return Base::Err(std::move(bytes).error());
        found = files_.emplace(contentPath, std::move(bytes).value()).first;
    }
    return std::span<const std::byte>(found->second);
}

std::vector<std::string> FileCache::Paths() const {
    std::vector<std::string> paths;
    for (const auto& [path, bytes] : files_) paths.push_back(path);
    return paths;
}

Result<ParameterFile> ConvertInput::Parameter(const std::string_view name) {
    const std::string* parameter = build.Parameter(name);
    GYO_ASSERT(parameter != nullptr); // a parameter the converter takes, which CheckParameters makes the build have
    const std::string& path = *parameter;
    const std::string where = "params." + std::string(name) + ": " + path;
    if (!Asset::IsRelativeContentPath(path)) {
        return Base::Err(Error::Make(ErrorCode::InvalidManifest, "not a relative content path", where));
    }
    auto bytes = files.Read(path);
    if (!bytes) return Base::Err(std::move(bytes).error());
    auto document = Json::Parse(AsText(*bytes));
    if (!document) return Base::Err(Error::Make(ErrorCode::InvalidDocument, "not JSON", Base::CauseDetail(document.error(), where)));
    if (!document->Root().AsObject()) return Base::Err(Error::Make(ErrorCode::InvalidDocument, "not an object", where));
    return ParameterFile{path, std::move(document).value()};
}

Result<std::string> ConvertInput::Path(const std::string_view reference, const std::string& where) const {
    // The resolution a loader's references get (LoadContext::ReferencePath): against the source's folder.
    std::optional<std::string> path = Asset::ResolveReferencePath(build.source, reference);
    if (!path) return Base::Err(Unusable("not a path to a file of the content root", where, reference));
    return std::move(*path);
}

Result<const Asset::CatalogEntry*> ConvertInput::Reference(const std::string_view reference, const std::string_view typeName,
                                                           const std::string& where) const {
    auto path = Path(reference, where);
    if (!path) return Base::Err(std::move(path).error());
    const std::span<const Asset::CatalogEntry* const> entries = index.At(*path);
    if (entries.empty()) return Base::Err(Unusable("no catalog entry has this file", where, *path));
    if (entries.size() > 1) return Base::Err(Unusable("two catalog entries have this file", where, *path));
    const Asset::CatalogEntry* entry = entries.front();
    if (entry->type != typeName) {
        return Base::Err(Unusable("registered as " + entry->type + ", not " + std::string(typeName), where,
                                  entry->id.Text()));
    }
    return entry;
}

std::span<const Converter* const> Converters() {
    static const std::array<const Converter*, 2> converters{&ModelEventsConverter(), &ItemDbConverter()};
    return converters;
}

} // namespace asset_builder::detail
