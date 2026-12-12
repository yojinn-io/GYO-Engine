#include "Converter.hpp"

#include "FileAccess.hpp"
#include "Loaders.hpp"

#include "engine/asset/ContentPath.hpp"
#include "engine/asset/LoadContext.hpp"

#include <array>
#include <optional>
#include <utility>

namespace asset_builder::detail {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Model = GYO::Engine::Model;

Error Unusable(std::string message, const std::string& where, const std::string_view what) {
    return Error::Make(ErrorCode::InvalidReference, std::move(message), where + ": " + std::string(what));
}

// The type name a reference is recorded with; only the catalog's type is judged here.
struct Referenced final {};

} // namespace
} // namespace asset_builder::detail

template <>
struct GYO::Engine::Asset::AssetTypeName<asset_builder::detail::Referenced> {
    static constexpr std::string_view value = "reference";
};

namespace asset_builder::detail {

Result<std::span<const std::byte>> FileCache::Read(const std::string& contentPath) {
    auto found = files_.find(contentPath);
    if (found == files_.end()) {
        auto bytes = ReadFile(Asset::JoinContentRoot(root_, contentPath));
        if (!bytes) return Base::Err(std::move(bytes).error());
        found = files_.emplace(contentPath, std::move(bytes).value()).first;
    }
    return std::span<const std::byte>(found->second);
}

Result<const Model::ModelData*> FileCache::Model(const Asset::CatalogEntry& entry) {
    auto found = models_.find(entry.path);
    if (found == models_.end()) {
        auto bytes = Read(entry.path);
        if (!bytes) return Base::Err(std::move(bytes).error());
        auto model = LoadModel(entry, *bytes, ErrorCode::InvalidReference);
        if (!model) return Base::Err(std::move(model).error());
        found = models_.emplace(entry.path, std::move(model).value()).first;
    }
    return &found->second;
}

Result<const Asset::CatalogEntry*> ConvertInput::Reference(const std::string_view reference, const std::string_view typeName,
                                                           const std::string& where) const {
    // A LoadContext for the source document: the same resolution and the same mapping to ids a loader gets.
    Asset::LoadContext context(Asset::AssetId(build.source), build.source, 0, &paths);
    static_cast<void>(context.ReferencePath<Referenced>(reference));
    const Asset::DeclaredReference& declared = context.References().back();
    if (declared.failure) {
        switch (*declared.failure) {
        case Asset::ReferenceFailureCode::BadReference:
            return Base::Err(Unusable("not a path to a file of the content root", where, reference));
        case Asset::ReferenceFailureCode::UnlistedReference:
            return Base::Err(Unusable("no catalog entry has this file", where, declared.path));
        case Asset::ReferenceFailureCode::AmbiguousReference:
            return Base::Err(Unusable("two catalog entries have this file", where, declared.path));
        }
    }
    const Asset::CatalogEntry* entry = FindEntry(content, declared.id.Text());
    if (entry == nullptr) return Base::Err(Unusable("no catalog entry has this file", where, declared.path));
    if (entry->type != typeName) {
        return Base::Err(Unusable("registered as " + entry->type + ", not " + std::string(typeName), where,
                                  entry->id.Text()));
    }
    return entry;
}

std::span<const Converter* const> Converters() {
    static const std::array<const Converter*, 1> converters{&ModelEventsConverter()};
    return converters;
}

} // namespace asset_builder::detail
