#pragma once

#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <utility>

// The id of an asset: the string key of a catalog entry, and the persistent key
// that authors, content, saves and decision data record (declaration
// docs/architecture/target/v2/asset-declaration.zh-Hant.md, 5.2). Two ids are
// equal when their strings are equal; there is no hash-only equality.
//
// An AssetId holds any string; IsValidAssetId says whether it is in the form a
// catalog accepts (rule (A) 4 of 5.3), IsAddedAssetId whether it is in the form
// of an added value (AssetStore::Add). An id that is in no catalog is
// reported where it is looked up, not here.

namespace GYO::Engine::Asset {

inline constexpr std::size_t kMaxAssetIdLength = 128;

// The lives of an id in a store (an item alive from its first Handle to its removal) are numbered from kFirstLife;
// kNoLife is none (a Handle that holds nothing, an id the store has no record of).
inline constexpr std::uint64_t kNoLife = 0;
inline constexpr std::uint64_t kFirstLife = 1;

// ASCII [a-z0-9._-], 1 to kMaxAssetIdLength characters.
[[nodiscard]] bool IsValidAssetId(std::string_view text) noexcept;

// The form of the ids of values put in with AssetStore::Add: kAddedAssetIdMark and the caller's key, any non-empty
// text (a file's absolute path, a name the caller chose), such as "+/content/ui/icon.png". The id is the caller's key
// alone, so the same key names the same value whatever the order values were put in. It names a value only in the
// store it was put in, in this process, and is not a persistent key (Design Invariant AS-6). The mark is not a
// character IsValidAssetId allows, so no id in this form is a catalog's.
inline constexpr char kAddedAssetIdMark = '+';
[[nodiscard]] bool IsAddedAssetId(std::string_view text) noexcept;

class AssetId final {
public:
    AssetId() = default;
    explicit AssetId(std::string text) : text_(std::move(text)) {}
    explicit AssetId(std::string_view text) : text_(text) {}
    explicit AssetId(const char* text) : text_(text) {}

    [[nodiscard]] const std::string& Text() const noexcept { return text_; }
    [[nodiscard]] bool Empty() const noexcept { return text_.empty(); }

    [[nodiscard]] friend bool operator==(const AssetId&, const AssetId&) = default;
    [[nodiscard]] friend std::strong_ordering operator<=>(const AssetId& left, const AssetId& right) {
        return left.text_.compare(right.text_) <=> 0;
    }

private:
    std::string text_;
};

// The id of the value put in under key (IsAddedAssetId). key is not empty.
[[nodiscard]] AssetId AddedAssetId(std::string_view key);

namespace Detail {

// Whether Sink hashes a string by a hash function of its own (the Kernel's Hasher does). Declared before the
// hash functions below, so it finds only the sink's (argument-dependent lookup), never them.
template <class Sink>
concept HashesText = requires(Sink& sink, const std::string& text) { HashValue(sink, text); };

} // namespace Detail

// The hash function of an id (declaration 5.9.1; Design Invariant AS-6): the id string, written by the sink's
// own hash function for a string. It is the Kernel's customization point (HashValue, found by argument-dependent
// lookup) without asset depending on the Kernel: Sink is the Kernel's Hasher. Handle and AssetRef hash through
// this one (one concept, one implementation); no store index, no type.
template <class Sink>
    requires Detail::HashesText<Sink>
void HashValue(Sink& sink, const AssetId& id) {
    HashValue(sink, id.Text());
}

} // namespace GYO::Engine::Asset

template <>
struct std::hash<GYO::Engine::Asset::AssetId> {
    [[nodiscard]] std::size_t operator()(const GYO::Engine::Asset::AssetId& id) const noexcept {
        return std::hash<std::string>{}(id.Text());
    }
};
