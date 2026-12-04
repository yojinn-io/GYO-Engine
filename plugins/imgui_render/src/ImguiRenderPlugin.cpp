#include "plugins/imgui_render/ImguiRenderPlugin.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "engine/base/Result.hpp"
#include "engine/camera_render/CameraRenderModule.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/kernel/World.hpp"
#include "engine/render/Compose.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/render_world/RenderWorldModule.hpp"

namespace GYO::Plugins::ImguiRender {

namespace {

namespace R = Engine::Render;
namespace Img = Plugins::Imgui;

using SystemResult = Engine::Base::Result<void, Kernel::KernelError>;

const ImguiRenderOptions& OptionsOf(const ImguiRenderOptions* given) {
    static const ImguiRenderOptions defaults{};
    return given != nullptr ? *given : defaults;
}

void ReleaseAll(ImguiTextures& mapped, R::RenderTextures& textures) {
    for (const auto& [key, texture] : mapped.byKey) textures.Release(texture);
    mapped.byKey.clear();
}

// Replays the frame's asks about Dear ImGui's textures as RenderTextures' (the data side gives the ids,
// render.zh-Hant.md section 3).
void ApplyTextures(const Img::ImguiFrame& frame, ImguiTextures& mapped, R::RenderTextures& textures) {
    if (frame.context != mapped.context) {
        ReleaseAll(mapped, textures);
        mapped.context = frame.context;
    }
    for (const Img::ImguiTextureOp& op : frame.textures) {
        switch (op.kind) {
        case Img::ImguiTextureOp::Kind::Create: {
            const R::TextureDesc desc{op.width, op.height, R::TextureFilter::Linear};
            mapped.byKey.emplace_back(op.key, textures.Create(desc, op.pixels));
            break;
        }
        case Img::ImguiTextureOp::Kind::Update: {
            const R::TextureId texture = mapped.Find(op.key);
            if (texture != R::TextureId{}) textures.Update(texture, op.region, op.pixels);
            break;
        }
        case Img::ImguiTextureOp::Kind::Destroy: {
            const auto found = std::find_if(mapped.byKey.begin(), mapped.byKey.end(),
                                            [&op](const auto& entry) { return entry.first == op.key; });
            if (found == mapped.byKey.end()) break;
            textures.Release(found->second);
            mapped.byKey.erase(found);
            break;
        }
        }
    }
}

SystemResult ExtractImgui(Kernel::ExtractRes<Img::ImguiFrame> source, Kernel::ResMut<ExtractedImgui> out,
                          Kernel::ResMut<ImguiTextures> mapped, Kernel::ResMut<R::RenderTextures> textures) {
    if (!source.Present()) {
        out.Get().frame = Img::ImguiFrame{};
        return {};
    }
    ApplyTextures(*source, mapped.Get(), textures.Get());
    out.Get().frame = *source;
    // The asks were applied once; the copy draws only.
    out.Get().frame.textures.clear();
    return {};
}

// The texture a draw names: one of Dear ImGui's own by its key, a render target of the source by what the render World
// made for it. nullopt: it names nothing live.
std::optional<R::TextureId> Resolve(const std::uint64_t texture, const ImguiTextures& mapped, const R::TargetTextures& targets) {
    if (const std::optional<Engine::Camera::CameraTarget> target = Img::TargetOfTexture(texture)) {
        const R::TextureId* made = targets.Find(*target);
        if (made == nullptr) return std::nullopt;
        return *made;
    }
    const R::TextureId made = mapped.Find(texture);
    if (made == R::TextureId{}) return std::nullopt;
    return made;
}

std::optional<R::Pass2D> PassOver(const R::ExtractedCamera& camera, const Img::ImguiFrame& frame,
                                  const ImguiTextures& mapped, const R::TargetTextures& targets) {
    R::Pass2D pass;
    pass.target = R::PhaseTarget(camera, R::CameraPhase::Overlay);
    const Engine::Camera::Viewport& viewport = camera.computed.viewport;
    pass.viewport = R::PixelRect{static_cast<std::uint32_t>(std::max(0, viewport.position.x)),
                                 static_cast<std::uint32_t>(std::max(0, viewport.position.y)),
                                 static_cast<std::uint32_t>(std::max(0, viewport.size.x)),
                                 static_cast<std::uint32_t>(std::max(0, viewport.size.y))};
    // Dear ImGui's coordinates: the viewport in logical pixels.
    const float scale = camera.computed.scaleFactor > 0.0F ? camera.computed.scaleFactor : 1.0F;
    pass.view = Engine::Math::Rect{0.0F, 0.0F, static_cast<float>(viewport.size.x) / scale,
                                   static_cast<float>(viewport.size.y) / scale};
    pass.vertices = frame.vertices;
    pass.indices = frame.indices;
    for (const Img::ImguiDraw& draw : frame.draws) {
        if (!(draw.clip.width > 0.0F) || !(draw.clip.height > 0.0F)) continue;
        const std::optional<R::TextureId> texture = Resolve(draw.texture, mapped, targets);
        if (!texture) continue;
        R::Draw2D out;
        out.texture = *texture;
        out.blend = R::BlendMode::Alpha;
        out.clip = draw.clip;
        out.indexOffset = draw.indexOffset;
        out.indexCount = draw.indexCount;
        out.vertexOffset = draw.vertexOffset;
        pass.draws.push_back(out);
    }
    if (pass.draws.empty()) return std::nullopt;
    return pass;
}

SystemResult QueueImgui(Kernel::Res<R::ExtractedCameras> cameras, Kernel::Res<ExtractedImgui> extracted,
                        Kernel::Res<ImguiTextures> mapped, Kernel::Res<R::TargetTextures> targets,
                        Kernel::ResMut<R::CameraPasses> passes) {
    const Img::ImguiFrame& frame = extracted->frame;
    if (!frame.camera) return {};
    R::CameraPasses& slots = passes.Get();
    for (std::size_t i = 0; i < cameras->cameras.size() && i < slots.byCamera.size(); ++i) {
        if (cameras->cameras[i].entity != *frame.camera) continue;
        std::optional<R::Pass2D> pass = PassOver(cameras->cameras[i], frame, *mapped, *targets);
        if (pass) slots.byCamera[i][R::CameraPhase::Overlay].push_back(std::move(*pass));
        break;
    }
    return {};
}

template <class T>
void PutIfAbsent(Kernel::World& world) {
    if (world.Resource<T>() == nullptr) world.SetResource(T{});
}

} // namespace

Engine::Render::TextureId ImguiTextures::Find(const std::uint64_t key) const noexcept {
    for (const auto& [k, texture] : byKey) {
        if (k == key) return texture;
    }
    return {};
}

void ImguiRenderPlugin::Build(Engine::Orchestration::WorldSetup& setup) {
    const ImguiRenderOptions& options = OptionsOf(setup.Options<ImguiRenderOptions>());
    Kernel::Registrar& r = setup.Registrar();
    r.Resource<ExtractedImgui>({.name = "ExtractedImgui"});
    r.Resource<ImguiTextures>({.name = "ImguiTextures"});

    Kernel::SystemOptions extract;
    extract.name = "ExtractImgui";
    Kernel::Mount extractMount;
    extractMount.schedule = std::string(Engine::RenderWorld::kExtractSchedule);
    extractMount.stage = std::string(Engine::RenderWorld::kExtractSchedule);
    extract.mounts.push_back(std::move(extractMount));
    r.AddSystem<&ExtractImgui>(std::move(extract));

    Kernel::SystemOptions queue;
    queue.name = "QueueImgui";
    Kernel::Mount queueMount;
    queueMount.schedule = options.schedule;
    queueMount.stage = options.stage;
    queueMount.before.push_back(std::string(Engine::CameraRender::kComposeCameraPasses));
    queue.mounts.push_back(std::move(queueMount));
    r.AddSystem<&QueueImgui>(std::move(queue));

    setup.Prepare([](Kernel::World& world) -> Engine::Base::Result<void, Engine::Orchestration::OrchestrationError> {
        PutIfAbsent<ExtractedImgui>(world);
        PutIfAbsent<ImguiTextures>(world);
        return {};
    });
}

} // namespace GYO::Plugins::ImguiRender
