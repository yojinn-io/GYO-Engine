#include "object_fps_pvp/world/ArenaLoad.hpp"

#include "engine/asset/AssetLoadFailure.hpp"

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Asset;
namespace Nav = GYO::Engine::Navigation;
namespace VM = GYO::Engine::VoxelMap;
namespace WA = GYO::Engine::WorldAsset;

namespace {

std::string Describe(const std::vector<WA::AssetReadyFailure>& failures) {
    std::string text;
    for (const WA::AssetReadyFailure& failure : failures) {
        if (!text.empty()) text += "; ";
        text += failure.id.Empty() ? failure.writtenPath : failure.id.Text();
        if (!failure.parent.Empty()) text += " (named by " + failure.parent.Text() + ")";
        text += ": ";
        text += A::ToString(failure.code);
    }
    return text;
}

// Why what a handle names will never be ready, or nothing.
std::string NeverReady(const WA::AssetReadiness& ready) {
    if (!ready.failures.empty()) return Describe(ready.failures);
    // The loaders are registered before any World is built (ConfigureGame): a wait for one never ends.
    if (!ready.waitingForLoader.empty() || !ready.skipped.empty()) return "no loader for it (ConfigureGame registers them)";
    return {};
}

} // namespace

MapReading ReadMap(const WA::AssetView& view, const A::Handle<VM::VoxelMapAsset>& map) {
    MapReading reading;
    const WA::AssetReadiness ready = view.Ready({map});
    reading.failure = NeverReady(ready);
    if (!reading.failure.empty()) return reading;
    const VM::VoxelMapAsset* asset = view.Get(map);
    if (asset == nullptr) return reading;
    reading.total = static_cast<std::uint32_t>(asset->regions.size());
    for (const auto& reference : asset->regions) {
        const VM::VoxelRegionDocument* region = view.Get(reference);
        if (region != nullptr) ++reading.done;
        reading.regions.push_back(region);
    }
    if (!ready.complete) {
        reading.regions.clear();
        return reading;
    }
    // A Loaded region has passed the rules that need no index; the rest (its sha, its chunks inside the map) here.
    if (auto checked = VM::CheckVoxelMap(asset->document, reading.regions); !checked) {
        const VM::VoxelMapError& error = checked.error();
        reading.failure = "the map: " + (error.detail.empty() ? error.message : error.message + " at " + error.detail);
        reading.regions.clear();
        return reading;
    }
    reading.complete = true;
    reading.index = &asset->document;
    return reading;
}

SurfaceReading ReadSurface(const WA::AssetView& view, const A::Handle<Nav::NavMeshAsset>& surface) {
    SurfaceReading reading;
    const WA::AssetReadiness ready = view.Ready({surface});
    reading.failure = NeverReady(ready);
    if (!reading.failure.empty() || !ready.complete) return reading;
    const Nav::NavMeshAsset* asset = view.Get(surface);
    if (asset == nullptr) return reading;
    for (const auto& reference : asset->tiles) reading.tiles.push_back(view.Get(reference));
    reading.complete = true;
    reading.index = &asset->document;
    return reading;
}

} // namespace object_fps_pvp::world
