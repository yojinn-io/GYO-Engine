#include "plugins/cvtt/CvttPlugin.hpp"

#include <string>
#include <utility>

#include "engine/asset/AssetStore.hpp"
#include "engine/image/Ktx2Loader.hpp"
#include "engine/orchestration/Setup.hpp"

namespace GYO::Plugins::Cvtt {

void CvttPlugin::Configure(Engine::Orchestration::ProductSetup& setup) {
    const auto* registry = std::as_const(setup.Buffer()).Find<Engine::Asset::AssetLoaderRegistry>();
    if (registry == nullptr) return;
    if (auto registered = registry->Register<Engine::Image::Ktx2Loader>(); !registered) {
        setup.Report("CV-E1", "registering the ktx2 image loader failed: " +
                                  std::string(Engine::Asset::ToString(registered.error().code)) + ": " + registered.error().message);
    }
}

void CvttPlugin::Build(Engine::Orchestration::WorldSetup&) {}

} // namespace GYO::Plugins::Cvtt
