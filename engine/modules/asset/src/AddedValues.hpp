#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <typeindex>
#include <unordered_map>
#include <vector>

#include "HandleBody.hpp"
#include "engine/asset/AssetId.hpp"

// The values put in with AssetStore::Add (private to the asset Module). Bevy keeps the assets of an AssetId::Uuid in
// a map of their own beside the indexed ones (crates/bevy_asset/src/assets.rs:289-290); so does the store: by the
// caller's key, with nothing of a catalog entry (no file, no format, no settings, no job, no edge).

namespace GYO::Engine::Asset::Detail {

// One alive value: always Loaded.
struct AddedValue {
    AssetId id;
    std::string typeName;
    std::type_index type;
    std::shared_ptr<const void> value;
    std::uint64_t life;
    // 1 for the value it was put in with, one more for each value that replaced it.
    std::uint64_t revision;
    std::weak_ptr<const HandleBody> body;
    std::uint32_t dropsToSkip = 0;
};

// The key an added value's id was made from (IsAddedAssetId(id.Text())).
[[nodiscard]] std::string_view AddedKeyOf(const AssetId& id) noexcept;

// What the store does with them, under its lock. Values it lets go are put in garbage, destroyed after the lock is
// released.
class AddedValues final {
public:
    using Garbage = std::vector<std::shared_ptr<const void>>;

    enum class DropOutcome : std::uint8_t {
        // Of another life than the alive one (or of none): nothing changes.
        Stale,
        // A revival is under way: the drop of the body that went is used up.
        Skipped,
        Removed,
    };

    explicit AddedValues(std::shared_ptr<DropQueue> drops) : drops_(std::move(drops)) {}

    // The value alive under key, or null.
    [[nodiscard]] AddedValue* Find(std::string_view key);
    [[nodiscard]] const AddedValue* Find(std::string_view key) const;

    // A value under a key that has none alive: Loaded, revision 1, with a life of its own: the next of the store's
    // count of lives of added values, so a key put in again after its value was removed never has the life it had,
    // and no two values of the store have one life. The body that holds it.
    [[nodiscard]] std::shared_ptr<const HandleBody> Insert(std::string_view key, std::string_view typeName,
                                                           std::type_index type, std::shared_ptr<const void> value);
    // A new value for an alive one (same life, one more revision): its Handles read it. The body that holds it (the
    // alive one, or a new one when the last went before maintenance).
    [[nodiscard]] Held Replace(AddedValue& alive, std::shared_ptr<const void> value, Garbage& garbage);
    // An alive value held by a request.
    [[nodiscard]] Held Hold(AddedValue& alive);

    // Maintenance: the drop of a body of key's value.
    DropOutcome TakeDrop(std::string_view key, std::uint64_t life, Garbage& garbage);
    // Shutdown: every value goes. How many there were.
    std::size_t Clear(Garbage& garbage);

    [[nodiscard]] std::size_t Size() const noexcept { return values_.size(); }
    template <class Visit>
    void ForEach(Visit visit) const {
        for (const auto& entry : values_) visit(entry.second);
    }

private:
    // Lookups by a std::string_view key without making a std::string.
    struct KeyHash {
        using is_transparent = void;
        [[nodiscard]] std::size_t operator()(const std::string_view key) const noexcept {
            return std::hash<std::string_view>{}(key);
        }
    };

    std::unordered_map<std::string, AddedValue, KeyHash, std::equal_to<>> values_;
    std::shared_ptr<DropQueue> drops_;
    std::uint64_t nextLife_ = kFirstLife;
};

} // namespace GYO::Engine::Asset::Detail
