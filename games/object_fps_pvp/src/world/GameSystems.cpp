#include "object_fps_pvp/world/GameSystems.hpp"

#include "engine/net/NetModule.hpp"

#include <utility>

namespace object_fps_pvp::world {

K::SystemOptions GameSystem(const O::WorldSetup& setup, std::string name, SystemMount mount) {
    K::SystemOptions options;
    options.name = std::move(name);
    K::Mount m;
    m.schedule = std::string(mount.schedule);
    m.stage = std::string(mount.stage);
    m.after = std::move(mount.after);
    if (mount.authority && setup.Options<GYO::Engine::Net::NetWorldOptions>() != nullptr) m.conditions.push_back(GYO::Engine::Net::OnServer());
    options.mounts.push_back(std::move(m));
    return options;
}

} // namespace object_fps_pvp::world
