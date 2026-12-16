#include "engine/asset/AssetId.hpp"

#include <string>

#include "engine/base/Assert.hpp"

namespace GYO::Engine::Asset {

namespace {

// The first character of an added value's id: one IsValidAssetId does not allow.
constexpr char kAddedAssetIdMark = '+';

} // namespace

bool IsValidAssetId(const std::string_view text) noexcept {
    if (text.empty() || text.size() > kMaxAssetIdLength) return false;
    for (const char character : text) {
        const bool allowed = (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') ||
                             character == '.' || character == '_' || character == '-';
        if (!allowed) return false;
    }
    return true;
}

bool IsAddedAssetId(const std::string_view text) noexcept {
    return text.size() > 1 && text.front() == kAddedAssetIdMark;
}

AssetId AddedAssetId(const std::string_view key) {
    GYO_ASSERT(!key.empty() && "an added value's key is empty");
    std::string text;
    text.reserve(key.size() + 1);
    text += kAddedAssetIdMark;
    text += key;
    return AssetId(std::move(text));
}

} // namespace GYO::Engine::Asset
