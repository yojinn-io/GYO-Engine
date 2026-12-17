#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>

#include "engine/asset/AssetId.hpp"
#include "engine/asset/AssetLoadFailure.hpp"
#include "engine/asset/AssetTypeName.hpp"

// A Handle holds an asset alive (declaration 5.5, following Bevy's
// Arc<StrongHandle>). Copies share one strong body: a copy is an atomic
// increment. When the last copy goes, the body pushes (id, life) to the store's
// queue of drops, without taking the store's lock; the store's maintenance
// (Pump) decides whether the asset goes. One life of an asset can have several
// bodies one after another (a request after the last body went and before
// maintenance makes a new one: a revival).
//
// A request refused at the request level (UnknownId, TypeMismatch) gives a
// Handle with that failure that holds nothing: dropping it pushes nothing.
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

// The shared body of a Handle: the store's (its layout is the store's own). What others read of it is below.
class HandleBody;

// The id the body names.
[[nodiscard]] const AssetId& IdOf(const HandleBody& body) noexcept;
// The request-level failure of a refused request, or null for a body that holds an asset.
[[nodiscard]] const AssetLoadFailure* RequestFailureOf(const HandleBody& body) noexcept;
// The life the body holds; kNoLife for a refused request.
[[nodiscard]] std::uint64_t LifeOf(const HandleBody& body) noexcept;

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

    [[nodiscard]] const AssetId& Id() const noexcept { return body_ ? Detail::IdOf(*body_) : EmptyId(); }

    // The failure of a request refused at the request level (UnknownId, TypeMismatch), or null.
    [[nodiscard]] const AssetLoadFailure* RequestFailure() const noexcept {
        return body_ ? Detail::RequestFailureOf(*body_) : nullptr;
    }

    [[nodiscard]] friend bool operator==(const Handle& left, const Handle& right) noexcept {
        return left.Id() == right.Id();
    }

    explicit Handle(std::shared_ptr<const Detail::HandleBody> body) : body_(std::move(body)) {}

private:
    friend struct Detail::HandleAccess;

    // The body (a strong hold or the request-level failure), through Detail::HandleAccess only.
    [[nodiscard]] const std::shared_ptr<const Detail::HandleBody>& Body() const noexcept { return body_; }
    // The life of the asset this Handle holds; kNoLife when it holds nothing. Through Detail::HandleAccess only.
    [[nodiscard]] std::uint64_t Life() const noexcept { return body_ ? Detail::LifeOf(*body_) : kNoLife; }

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
