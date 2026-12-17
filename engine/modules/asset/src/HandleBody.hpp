#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <utility>
#include <variant>
#include <vector>

#include "engine/asset/AssetId.hpp"
#include "engine/asset/AssetLoadFailure.hpp"
#include "engine/asset/Handle.hpp"

// The store's side of a Handle (private to the asset Module): the body copies of a Handle share and the queue its
// last copy pushes to (declaration 5.5; Bevy's StrongHandle and its drop channel, bevy_asset handle.rs).

namespace GYO::Engine::Asset::Detail {

// The queue of drops (5.5): a Handle's last body pushes (id, life) here without the store's lock. Closed when the
// store shuts down; a push then goes nowhere.
class DropQueue final {
public:
    struct Drop {
        AssetId id;
        std::uint64_t life;
    };

    void Push(AssetId id, const std::uint64_t life) {
        const std::lock_guard guard(mutex_);
        if (closed_) return;
        drops_.push_back(Drop{std::move(id), life});
    }

    [[nodiscard]] std::vector<Drop> TakeAll() {
        const std::lock_guard guard(mutex_);
        return std::exchange(drops_, {});
    }

    void Close() {
        const std::lock_guard guard(mutex_);
        closed_ = true;
        drops_.clear();
    }

private:
    std::mutex mutex_;
    std::vector<Drop> drops_;
    bool closed_ = false;
};

// An id with a strong hold of one of its lives, or with the failure of a request refused at the request level.
class HandleBody final {
public:
    // What a body that holds an asset holds: the life, and the queue of the store that gave it.
    struct Strong {
        std::uint64_t life;
        std::shared_ptr<DropQueue> drops;
    };

    HandleBody(AssetId id, Strong strong) : id_(std::move(id)), held_(std::move(strong)) {}
    // A refused request: it holds nothing and pushes nothing.
    HandleBody(AssetId id, AssetLoadFailure failure) : id_(std::move(id)), held_(std::move(failure)) {}
    // The last copy of a Handle went: its (id, life) goes to the store's maintenance.
    ~HandleBody() {
        if (Strong* strong = std::get_if<Strong>(&held_)) strong->drops->Push(std::move(id_), strong->life);
    }
    HandleBody(const HandleBody&) = delete;
    HandleBody& operator=(const HandleBody&) = delete;

    [[nodiscard]] const AssetId& Id() const noexcept { return id_; }
    // What it holds; null for a refused request.
    [[nodiscard]] const Strong* Hold() const noexcept { return std::get_if<Strong>(&held_); }
    // Null for a body that holds an asset.
    [[nodiscard]] const AssetLoadFailure* Failure() const noexcept { return std::get_if<AssetLoadFailure>(&held_); }

private:
    AssetId id_;
    std::variant<Strong, AssetLoadFailure> held_;
};

// A new body that holds (id, life), recorded as the item's alive one.
[[nodiscard]] inline std::shared_ptr<const HandleBody> NewBody(AssetId id, const std::uint64_t life,
                                                               std::shared_ptr<DropQueue> drops,
                                                               std::weak_ptr<const HandleBody>& alive) {
    auto body = std::make_shared<const HandleBody>(std::move(id), HandleBody::Strong{life, std::move(drops)});
    alive = body;
    return body;
}

struct Held {
    std::shared_ptr<const HandleBody> body;
    // A new body after the one that held the item went: the drop of that one is skipped.
    bool revived = false;
};

// An alive item held again (the second half of Bevy's get_or_create_path_handle, server/info.rs:274-310): its body
// when it can be upgraded; otherwise a new one, and one drop is skipped (the body that went has pushed its drop, or
// will).
[[nodiscard]] inline Held HoldAlive(const AssetId& id, const std::uint64_t life, std::weak_ptr<const HandleBody>& alive,
                                    std::uint32_t& dropsToSkip, std::shared_ptr<DropQueue> drops) {
    if (auto body = alive.lock()) return Held{std::move(body), false};
    ++dropsToSkip;
    return Held{NewBody(id, life, std::move(drops), alive), true};
}

} // namespace GYO::Engine::Asset::Detail
