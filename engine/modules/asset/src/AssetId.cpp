#include "engine/asset/AssetId.hpp"

#include <charconv>

namespace GYO::Engine::Asset {

namespace {

// The first character of an added value's id: one IsValidAssetId does not allow.
constexpr char kAddedAssetIdMark = '+';

// A decimal number with no sign and no leading zero, so each number has one text.
template <class Number>
std::optional<Number> ParseNumber(const std::string_view text) noexcept {
    if (text.empty() || (text.size() > 1 && text.front() == '0')) return std::nullopt;
    for (const char character : text) {
        if (character < '0' || character > '9') return std::nullopt;
    }
    Number number = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
    if (error != std::errc{} || end != text.data() + text.size()) return std::nullopt;
    return number;
}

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

bool IsAddedAssetId(const std::string_view text) noexcept { return Detail::ParseAddedAssetId(text).has_value(); }

namespace Detail {

std::string AddedAssetIdText(const AddedAssetIdNumbers numbers) {
    return kAddedAssetIdMark + std::to_string(numbers.slot) + '.' + std::to_string(numbers.life);
}

std::optional<AddedAssetIdNumbers> ParseAddedAssetId(const std::string_view text) noexcept {
    if (text.empty() || text.front() != kAddedAssetIdMark) return std::nullopt;
    const std::string_view numbers = text.substr(1);
    const std::size_t dot = numbers.find('.');
    if (dot == std::string_view::npos) return std::nullopt;
    const auto slot = ParseNumber<std::size_t>(numbers.substr(0, dot));
    const auto life = ParseNumber<std::uint64_t>(numbers.substr(dot + 1));
    if (!slot || !life) return std::nullopt;
    return AddedAssetIdNumbers{*slot, *life};
}

} // namespace Detail

} // namespace GYO::Engine::Asset
