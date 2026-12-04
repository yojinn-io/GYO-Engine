#include "engine/render_world/RenderWorldModule.hpp"

#include <utility>

#include "engine/base/Assert.hpp"
#include "engine/base/Result.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/kernel/World.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/Presentation.hpp"
#include "engine/render/RenderMeshes.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/RenderTargetCache.hpp"
#include "engine/render/RenderTextures.hpp"

namespace GYO::Engine::RenderWorld {

namespace {

using SystemResult = Base::Result<void, Kernel::KernelError>;

const RenderWorldOptions& OptionsOf(const RenderWorldOptions* given) {
    static const RenderWorldOptions defaults{};
    return given != nullptr ? *given : defaults;
}

// After the frame was drawn (kCleanupStage): this frame's passes and texture asks are gone; the textures stay, and so
// do the game shaders this frame asked for.
SystemResult ClearRenderFrame(Kernel::ResMut<Render::RenderCommands> commands, Kernel::ResMut<Render::RenderTextures> textures,
                              Kernel::ResMut<Render::RenderMeshes> meshes, Kernel::ResMut<Render::RenderImages> images,
                              Kernel::ResMut<Render::RenderFrameReceipt> receipt, Kernel::ResMut<Render::RenderShaders> shaders,
                              Kernel::ResMut<Render::RenderTargetCache> targets) {
    // What this frame drew and what the backend got done (its receipt, written in the Submit stage of this frame;
    // render-pipeline declaration 14.13, SDL-5), then the next frame's asks; the receipt is read, then cleared.
    textures.Get().EndFrame(commands.Read(), receipt.Read());
    receipt.Get().Clear();
    commands.Get().passes.clear();
    commands.Get().retained.clear();
    meshes.Get().ClearPending();
    // After the asks were cleared: the textures of held images no drawable showed this frame go with the next frame's
    // asks (every pipeline's extract has run by now, whichever order they ran in).
    images.Get().EndFrame(textures.Get());
    // After the asks were cleared too: the cached targets no frame took for kCachedTargetFrames frames go with the next
    // frame's asks.
    targets.Get().EndFrame(textures.Get());
    // The game shaders no pipeline asked for this frame are let go; the backend lets go of theirs in the next Submit
    // (render-pipeline declaration 18.3 point 4).
    shaders.Get().EndFrame();
    return {};
}

template <class T>
void PutIfAbsent(Kernel::World& world) {
    if (world.Resource<T>() == nullptr) world.SetResource(T{});
}

} // namespace

void RenderWorldModule::Build(Orchestration::WorldSetup& setup) {
    const RenderWorldOptions& options = OptionsOf(setup.Options<RenderWorldOptions>());
    Kernel::Registrar& r = setup.Registrar();
    r.Resource<Render::RenderCommands>({.name = "RenderCommands"});
    r.Resource<Render::RenderTextures>({.name = "RenderTextures"});
    r.Resource<Render::RenderFrameReceipt>({.name = "RenderFrameReceipt"});
    r.Resource<Render::RenderMeshes>({.name = "RenderMeshes"});
    r.Resource<Render::RenderImages>({.name = "RenderImages"});
    r.Resource<Render::RenderShaders>({.name = "RenderShaders"});
    r.Resource<Render::RenderTargetCache>({.name = "RenderTargetCache"});
    r.Resource<Render::Presentation>({.name = "Presentation"});
    r.InsertStage(options.schedule, options.after, Kernel::StagePlace::After, std::string(kSubmitStage));
    r.InsertStage(options.schedule, kSubmitStage, Kernel::StagePlace::After, std::string(kCleanupStage));
    Kernel::SystemOptions clear;
    clear.name = "ClearRenderFrame";
    Kernel::Mount mount;
    mount.schedule = options.schedule;
    mount.stage = std::string(kCleanupStage);
    clear.mounts.push_back(std::move(mount));
    r.AddSystem<&ClearRenderFrame>(std::move(clear));
    if (!setup.ExtractFrom().empty()) {
        Kernel::ScheduleOptions extract;
        extract.name = std::string(kExtractSchedule);
        extract.extract = true;
        extract.stages.push_back(std::string(kExtractSchedule));
        r.Schedule(std::move(extract));
        setup.Frame().InsertBefore(options.schedule, std::string(kExtractSchedule));
    }
    setup.Prepare([](Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
        PutIfAbsent<Render::RenderCommands>(world);
        PutIfAbsent<Render::RenderTextures>(world);
        PutIfAbsent<Render::RenderFrameReceipt>(world);
        PutIfAbsent<Render::RenderMeshes>(world);
        PutIfAbsent<Render::RenderImages>(world);
        PutIfAbsent<Render::RenderShaders>(world);
        PutIfAbsent<Render::RenderTargetCache>(world);
        PutIfAbsent<Render::Presentation>(world);
        return {};
    });
}

} // namespace GYO::Engine::RenderWorld
