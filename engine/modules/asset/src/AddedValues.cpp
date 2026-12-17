#include "AddedValues.hpp"

#include <utility>

#include "engine/base/Assert.hpp"

namespace GYO::Engine::Asset::Detail {

std::string_view AddedKeyOf(const AssetId& id) noexcept {
    GYO_ASSERT(IsAddedAssetId(id.Text()) && "not an added value's id");
    return std::string_view(id.Text()).substr(1);
}

AddedValue* AddedValues::Find(const std::string_view key) {
    const auto found = values_.find(key);
    return found != values_.end() ? &found->second : nullptr;
}

const AddedValue* AddedValues::Find(const std::string_view key) const {
    const auto found = values_.find(key);
    return found != values_.end() ? &found->second : nullptr;
}

std::shared_ptr<const HandleBody> AddedValues::Insert(const std::string_view key, const std::string_view typeName,
                                                      const std::type_index type, std::shared_ptr<const void> value) {
    const std::uint64_t life = nextLife_++;
    auto [placed, added] = values_.try_emplace(std::string(key), AddedValue{AddedAssetId(key), std::string(typeName),
                                                                            type, std::move(value), life, 1, {}, 0});
    GYO_ASSERT(added && "a value is put in under a key that has one alive");
    AddedValue& entry = placed->second;
    return NewBody(entry.id, life, drops_, entry.body);
}

Held AddedValues::Replace(AddedValue& alive, std::shared_ptr<const void> value, Garbage& garbage) {
    garbage.push_back(std::exchange(alive.value, std::move(value)));
    ++alive.revision;
    return Hold(alive);
}

Held AddedValues::Hold(AddedValue& alive) {
    return HoldAlive(alive.id, alive.life, alive.body, alive.dropsToSkip, drops_);
}

AddedValues::DropOutcome AddedValues::TakeDrop(const std::string_view key, const std::uint64_t life,
                                               Garbage& garbage) {
    const auto found = values_.find(key);
    if (found == values_.end() || found->second.life != life) return DropOutcome::Stale;
    if (found->second.dropsToSkip > 0) {
        --found->second.dropsToSkip;
        return DropOutcome::Skipped;
    }
    garbage.push_back(std::move(found->second.value));
    values_.erase(found);
    return DropOutcome::Removed;
}

std::size_t AddedValues::Clear(Garbage& garbage) {
    const std::size_t count = values_.size();
    for (auto& entry : values_) garbage.push_back(std::move(entry.second.value));
    values_.clear();
    return count;
}

} // namespace GYO::Engine::Asset::Detail
