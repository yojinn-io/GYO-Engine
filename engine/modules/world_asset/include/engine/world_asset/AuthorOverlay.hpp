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
#include "engine/kernel/SystemTraits.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"

// A value a Module reads from data: the engine's file, carried in the program, and the author's file (an asset whose
// value is a Patch: the fields it writes) applied over it, again after each reload. The Module registers the Source
// and the State as Resources, puts them in its Prepare, and mounts LoadAuthorOverlay when the author gave a file.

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
template <class Value, class Patch>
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
Kernel::SystemResult LoadAuthorOverlay(Kernel::Res<AuthorOverlaySource<Value, Patch>> source,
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

} // namespace GYO::Engine::WorldAsset
