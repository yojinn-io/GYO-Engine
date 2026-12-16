#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <variant>

#include "engine/asset/AssetId.hpp"
#include "engine/asset/AssetLoadFailure.hpp"
#include "engine/asset/AssetTypeName.hpp"

// A Handle holds an asset alive (declaration 5.5, following Bevy's
// Arc<StrongHandle>). Copies share one strong core: a copy is an atomic
// increment. When the last copy goes, the core pushes (id, life) to the store's
// queue of drops, without taking the store's lock; the store's maintenance
// (Pump) decides whether the asset goes. One life of an asset can have several
// cores one after another (a request after the last core went and before
// maintenance makes a new one: a revival).
//
// A request refused at the request level (UnknownId, TypeMismatch), or an Add
// the store refused (StoreClosed, TypeMismatch, TypeNameTaken), gives a Handle
// with that failure and no core: dropping it pushes nothing and it holds
// nothing.
//
// Two Handles are equal when their ids are. A Handle that outlives its store
// stays safe: the push goes nowhere.
//
// A Handle tells nothing of the store's current state (Design Invariant AS-11):
// the life it was given is only for a view to tell that it is older than the
// Handle, and like the body it is reached through Detail::HandleAccess (the
// store, world_asset, tests), not by authors.

namespace GYO::Engine::Asset {

namespace Detail {

class DropQueue;

// No life: lives start at 1. What HandleAccess::Life gives for a Handle without a core.
inline constexpr std::uint64_t kNoLife = 0;

// The store's two tables of entries: the catalog's (one entry per catalog id, for the store's whole life) and the
// added values' (AssetStore::Add; a place is used again once its value is removed).
enum class EntryTable : std::uint8_t { Catalog, Added };

// Where the store keeps an entry: its table and its index there.
struct EntryKey final {
    EntryTable table = EntryTable::Catalog;
    std::size_t index = 0;

    [[nodiscard]] friend bool operator==(const EntryKey&, const EntryKey&) = default;
};

// A strong core: the entry, the life it holds and the store's queue of drops its last copy pushes to.
struct HandleCore final {
    EntryKey entry;
    std::uint64_t life = kNoLife;
    std::shared_ptr<DropQueue> drops;
};

// The shared body of a Handle: a strong core, or a refusal (a request-level failure, an Add the store refused).
class HandleBody final {
public:
    HandleBody(AssetId id, HandleCore core);
    // A refusal: no core, so it holds nothing and pushes nothing.
    HandleBody(AssetId id, AssetLoadFailure failure);
    ~HandleBody();
    HandleBody(const HandleBody&) = delete;
    HandleBody& operator=(const HandleBody&) = delete;

    [[nodiscard]] const AssetId& Id() const noexcept { return id_; }
    // Null for a refusal.
    [[nodiscard]] const HandleCore* Core() const noexcept { return std::get_if<HandleCore>(&held_); }
    // Null for a core.
    [[nodiscard]] const AssetLoadFailure* Failure() const noexcept { return std::get_if<AssetLoadFailure>(&held_); }

private:
    AssetId id_;
    std::variant<HandleCore, AssetLoadFailure> held_;
};

// The store's and world_asset's access to a Handle's body and life (not for
// authors: a System reads states through AssetView, AS-11).
struct HandleAccess;

} // namespace Detail

template <class T>
    requires HasAssetTypeName<T>
class Handle final {
public:
    // Names nothing.
    Handle() = default;

    [[nodiscard]] const AssetId& Id() const noexcept { return body_ ? body_->Id() : EmptyId(); }

    // The failure of a refusal (UnknownId, TypeMismatch; for an Add also StoreClosed, TypeNameTaken), or null.
    [[nodiscard]] const AssetLoadFailure* RequestFailure() const noexcept {
        return body_ ? body_->Failure() : nullptr;
    }

    [[nodiscard]] friend bool operator==(const Handle& left, const Handle& right) noexcept {
        return left.Id() == right.Id();
    }

    explicit Handle(std::shared_ptr<const Detail::HandleBody> body) : body_(std::move(body)) {}

private:
    friend struct Detail::HandleAccess;

    // The body (the strong core or the request-level failure), through Detail::HandleAccess only.
    [[nodiscard]] const std::shared_ptr<const Detail::HandleBody>& Body() const noexcept { return body_; }
    // The life of the asset this Handle holds; Detail::kNoLife without a core. Through Detail::HandleAccess only.
    [[nodiscard]] std::uint64_t Life() const noexcept {
        const Detail::HandleCore* core = body_ ? body_->Core() : nullptr;
        return core != nullptr ? core->life : Detail::kNoLife;
    }

    static const AssetId& EmptyId() noexcept {
        static const AssetId empty;
        return empty;
    }

    std::shared_ptr<const Detail::HandleBody> body_;
};

namespace Detail {

struct HandleAccess final {
    template <class T>
    [[nodiscard]] static const std::shared_ptr<const HandleBody>& Body(const Handle<T>& handle) noexcept {
        return handle.Body();
    }
    template <class T>
    [[nodiscard]] static std::uint64_t Life(const Handle<T>& handle) noexcept {
        return handle.Life();
    }
};

} // namespace Detail

// The hash function of a Handle (declaration 5.9.1): its id string only, so a Handle hashes the same in every
// process and whatever order the catalog lists its entries in (Design Invariant AS-6).
template <class Sink, class T>
    requires Detail::HashesText<Sink>
void HashValue(Sink& sink, const Handle<T>& handle) {
    HashValue(sink, handle.Id());
}

} // namespace GYO::Engine::Asset

template <class T>
struct std::hash<GYO::Engine::Asset::Handle<T>> {
    [[nodiscard]] std::size_t operator()(const GYO::Engine::Asset::Handle<T>& handle) const noexcept {
        return std::hash<GYO::Engine::Asset::AssetId>{}(handle.Id());
    }
};
