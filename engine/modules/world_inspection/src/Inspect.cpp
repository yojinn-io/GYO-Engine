#include "engine/world_inspection/Inspect.hpp"

#include "Snapshot.hpp"

#include "engine/logging/Logger.hpp"
#include "engine/logging/Write.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace GYO::Engine::WorldInspection {

namespace {

// Shared by the prepare function and the "out" of one World build.
struct Channel final {
    InspectOptions options;
    // WorldSetup::ExtractFrom of the build: the World whose registry the extract reads' ids belong to.
    std::string sourceWorld;
    // The registry version of the last snapshot that was written; empty before the first one.
    std::optional<std::uint64_t> sent;

    // Writes a registry snapshot and a world snapshot when the registry's version differs from the one last sent,
    // and only when some sink takes them (without a Logger every record would go to standard error).
    void Send(const Kernel::World& world) {
        const std::uint64_t version = world.Types().Version();
        if (sent == version) return;
        if (!Logging::Installed() || !Logging::Enabled(options.level, kCategory)) return;
        Detail::WriteRegistrySnapshot(world, options.level, sourceWorld);
        Detail::WriteWorldSnapshot(world, options.level);
        sent = version;
    }
};

} // namespace

void Inspect(Orchestration::WorldSetup& setup, const InspectOptions options) {
    auto channel = std::make_shared<Channel>();
    channel->options = options;
    channel->sourceWorld = setup.ExtractFrom();
    setup.Prepare([channel](Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
        channel->Send(world);
        return {};
    });
    setup.ExchangeOut([channel](Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
        channel->Send(world);
        return {};
    });
}

} // namespace GYO::Engine::WorldInspection
