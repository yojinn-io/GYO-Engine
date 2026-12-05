#pragma once

#include "engine/orchestration/Plugin.hpp"

namespace GYO::Plugins::Cvtt {

// The registration unit of cvtt (config/plugins.csv;
// docs/architecture/target/v2/cvtt.zh-Hant.md): a product that carries it has
// its "image"/"png" entries processed at build time by cvtt.texture into
// "image"/"ktx2" (compressed, with mip levels) or kept, so its Configure
// registers the loader of what it deploys, image's Ktx2Loader, when the
// Product's buffer holds the asset loader registry (world_asset); a refusal is
// a startup error (CV-E1). Put into no World. Nothing of cvtt itself is linked
// into the product: the encoder is in the build-time tool only (CV-1).
class CvttPlugin final : public Engine::Orchestration::Plugin {
public:
    void Configure(Engine::Orchestration::ProductSetup& setup) override;
    // In no World: there is nothing to register.
    void Build(Engine::Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Plugins::Cvtt
