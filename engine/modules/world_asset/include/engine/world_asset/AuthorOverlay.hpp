#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "engine/asset/AssetId.hpp"
#include "engine/asset/AssetLoadFailure.hpp"
#include "engine/asset/Handle.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/kernel/SystemTraits.hpp"
#include "engine/kernel/World.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"

// A value a Module reads from data: the engine's file, carried in the program, and the author's file (an asset whose
// value is a Patch: the fields it writes) applied over it, again after each reload. The Module calls RegisterAuthorOverlay
// in its Build and PutAuthorOverlay in its Prepare.

namespace GYO::Engine::WorldAsset {

// What the Value Resource holds.
enum class AuthorOverlayStatus : std::uint8_t {
    EngineOnly,   // the author gave no file: the engine's
    Waiting,      // the author's file is not read yet
    Ready,        // the engine's with the author's over it
    ReloadFailed, // the last reload of the author's file failed: the value read before is kept
    Failed,       // the author's file could not be read: no value (no falling back to the engine's)
};

// The state of a Value read this way.
template <class Value>
struct AuthorOverlayState final {
    static constexpr bool kInSummary = false;
    AuthorOverlayStatus status = AuthorOverlayStatus::Waiting;
    // Failed: why the file could not be read; ReloadFailed: why its last reload failed; none otherwise.
    std::optional<Asset::AssetLoadFailure> failure;

    // Whether the Value Resource is one to use.
    [[nodiscard]] bool Usable() const noexcept {
        return status == AuthorOverlayStatus::EngineOnly || status == AuthorOverlayStatus::Ready ||
               status == AuthorOverlayStatus::ReloadFailed;
    }
};

// What the author's file is applied over (the engine's, complete) and its asset id.
template <class Value>
struct AuthorOverlaySource final {
    static constexpr bool kInSummary = false;
    Value engine;
    std::string asset;
};

// LoadAuthorOverlay's memory (a Local): the file asked for, and which of its values the Value holds (the asset's
// revision: one more per reload).
template <class Patch>
struct AuthorOverlayLoad final {
    std::optional<Asset::Handle<Patch>> handle;
    std::uint64_t revision = 0;
    std::uint64_t toldReload = 0; // the attempt of the failed reload last told; 0: none
};

// The author's file applied over the engine's into the Value Resource once it is loaded, and again after each reload
// (a new revision); the Value is left as it is in between, so the author's own changes to it hold. A reload that
// failed keeps the value read before (world_asset keeps it) and is told once per attempt.
template <class Value, class Patch, Value (*Apply)(const Value&, const Patch&)>
Kernel::SystemResult LoadAuthorOverlay(Kernel::Res<AuthorOverlaySource<Value>> source,
                                       Kernel::Res<AssetRequests> requests, Kernel::Res<AssetView> assets,
                                       Kernel::Local<AuthorOverlayLoad<Patch>> loadMemory, Kernel::ResMut<Value> value,
                                       Kernel::ResMut<AuthorOverlayState<Value>> state) {
    using Status = AuthorOverlayStatus;
    AuthorOverlayLoad<Patch>& load = *loadMemory;
    const Asset::AssetId id(source->asset);
    if (!load.handle) load.handle = requests->template Load<Patch>(id);
    const Asset::Handle<Patch>& handle = *load.handle;
    if (const Patch* patch = assets->Get(handle)) {
        if (const std::uint64_t revision = assets->Revision(handle); revision != load.revision) {
            value.Get() = Apply(source->engine, *patch);
            load.revision = revision;
        }
        const std::vector<Asset::FailureRecord> reloads = assets->ReloadFailures();
        const auto reload = std::find_if(reloads.begin(), reloads.end(),
                                         [&id](const Asset::FailureRecord& record) { return record.id == id; });
        if (reload != reloads.end()) {
            if (load.toldReload != reload->attempt) {
                state.Get() = AuthorOverlayState<Value>{
                    .status = Status::ReloadFailed,
                    .failure = Asset::AssetLoadFailure::Make(reload->code, "the reload failed; the value read before is kept",
                                                             id.Text())};
                load.toldReload = reload->attempt;
            }
        } else if (state.Read().status != Status::Ready) {
            state.Get() = AuthorOverlayState<Value>{.status = Status::Ready, .failure = {}};
            load.toldReload = 0;
        }
        return {};
    }
    const Asset::AssetLoadFailure* failure = assets->Failure(handle);
    const Status now = failure != nullptr ? Status::Failed : Status::Waiting;
    if (state.Read().status != now) {
        state.Get() = AuthorOverlayState<Value>{.status = now,
                                                .failure = failure != nullptr ? std::optional(*failure) : std::nullopt};
    }
    return {};
}

// The names a Value read this way registers its Resources under.
struct AuthorOverlayNames final {
    std::string value;
    std::string state;
    std::string source;
};

// In the Module's Build: Value and its State registered; with an author's file (asset not empty) its Source too and
// LoadAuthorOverlay mounted as system says.
template <class Value, class Patch, Value (*Apply)(const Value&, const Patch&)>
void RegisterAuthorOverlay(Kernel::Registrar& r, const AuthorOverlayNames& names, const std::string& asset,
                           Kernel::SystemOptions system) {
    r.Resource<Value>({.name = names.value});
    r.Resource<AuthorOverlayState<Value>>({.name = names.state});
    if (asset.empty()) return;
    r.Resource<AuthorOverlaySource<Value>>({.name = names.source});
    r.AddSystem<&LoadAuthorOverlay<Value, Patch, Apply>>(std::move(system));
}

// In the Module's Prepare: the Value is the engine's from the first frame unless one was put before (an author's
// stays); the State says the engine's alone without an author's file, else waiting for it; the Source holds what the
// file is applied over.
template <class Value>
void PutAuthorOverlay(Kernel::World& world, const Value& engine, const std::string& asset) {
    if (world.Resource<Value>() == nullptr) world.SetResource(engine);
    world.SetResource(AuthorOverlayState<Value>{
        .status = asset.empty() ? AuthorOverlayStatus::EngineOnly : AuthorOverlayStatus::Waiting, .failure = {}});
    if (!asset.empty()) world.SetResource(AuthorOverlaySource<Value>{engine, asset});
}

} // namespace GYO::Engine::WorldAsset
