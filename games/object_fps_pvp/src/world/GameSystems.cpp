#include "object_fps_pvp/world/GameSystems.hpp"

#include "engine/net/NetModule.hpp"

#include <utility>

namespace object_fps_pvp::world {

namespace N = GYO::Engine::Net;

bool Networked(const O::WorldSetup& setup) { return setup.Options<N::NetWorldOptions>() != nullptr; }

K::SystemOptions FixedSystem(std::string name, std::string stage, std::vector<K::OrderTarget> after, const bool onServer) {
    K::SystemOptions options;
    options.name = std::move(name);
    K::Mount mount;
    mount.schedule = std::string(O::DefaultSchedules::fixed);
    mount.stage = std::move(stage);
    mount.after = std::move(after);
    if (onServer) mount.conditions.push_back(N::OnServer());
    options.mounts.push_back(std::move(mount));
    return options;
}

K::SystemOptions FrameSystem(std::string name, std::string stage) {
    K::SystemOptions options;
    options.name = std::move(name);
    K::Mount mount;
    mount.schedule = std::string(O::DefaultSchedules::frame);
    mount.stage = std::move(stage);
    options.mounts.push_back(std::move(mount));
    return options;
}

K::SystemOptions FrameSystem(std::string name, std::string stage, K::ConditionRef condition) {
    K::SystemOptions options = FrameSystem(std::move(name), std::move(stage));
    options.mounts.front().conditions.push_back(std::move(condition));
    return options;
}

} // namespace object_fps_pvp::world
