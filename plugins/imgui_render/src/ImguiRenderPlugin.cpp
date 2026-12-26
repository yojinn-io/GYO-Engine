#include "plugins/imgui_render/ImguiRenderPlugin.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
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
    for (const ImguiTextures::Made& made : mapped.made) textures.Release(made.texture);
    mapped.made.clear();
}

// The pixels of a region of a texture's whole content.
std::vector<std::uint8_t> Cut(const Img::ImguiTexture& texture, const R::TextureRegion& region) {
    constexpr std::size_t kBytesPerPixel = 4;
    const std::size_t row = static_cast<std::size_t>(region.width) * kBytesPerPixel;
    std::vector<std::uint8_t> out(row * region.height);
    for (std::uint32_t y = 0; y < region.height; ++y) {
        const std::size_t from = (static_cast<std::size_t>(region.y + y) * texture.width + region.x) * kBytesPerPixel;
        std::copy_n(texture.pixels.begin() + static_cast<std::ptrdiff_t>(from), row,
                    out.begin() + static_cast<std::ptrdiff_t>(row * y));
    }
    return out;
}

// Brings a made texture from the revision it holds to the texture's: the regions changed since, when every one of them
// is still kept; otherwise the whole content.
void CatchUp(const Img::ImguiTexture& texture, const ImguiTextures::Made& made, R::RenderTextures& textures) {
    const std::vector<Img::ImguiTextureChange>& changes = texture.changes;
    const bool kept = !changes.empty() && changes.front().revision <= made.revision + 1;
    if (!kept) {
        textures.Update(made.texture, {0, 0, texture.width, texture.height}, texture.pixels);
        return;
    }
    for (const Img::ImguiTextureChange& change : changes) {
        if (change.revision > made.revision) textures.Update(made.texture, change.region, Cut(texture, change.region));
    }
}

// Brings the RenderTextures made for Dear ImGui's textures to the set as it stands (the data side gives the ids,
// render.zh-Hant.md section 3; by revision, as ui_render's UploadAtlas): idempotent, so an Extract that sees a set
// twice, or one revision after another was missed, ends the same.
void Sync(const Img::ImguiTextureSet& set, ImguiTextures& mapped, R::RenderTextures& textures) {
    if (set.context != mapped.context) {
        ReleaseAll(mapped, textures);
        mapped.context = set.context;
    }
    const auto live = [&set](const std::uint64_t key) {
        return std::any_of(set.textures.begin(), set.textures.end(),
                           [key](const Img::ImguiTexture& texture) { return texture.key == key; });
    };
    std::erase_if(mapped.made, [&](const ImguiTextures::Made& made) {
        if (live(made.key)) return false;
        textures.Release(made.texture);
        return true;
    });
    for (const Img::ImguiTexture& texture : set.textures) {
        const auto found = std::find_if(mapped.made.begin(), mapped.made.end(),
                                        [&texture](const ImguiTextures::Made& made) { return made.key == texture.key; });
        const R::TextureDesc desc{texture.width, texture.height, R::TextureFilter::Linear};
        if (found == mapped.made.end()) {
            mapped.made.push_back({texture.key, textures.Create(desc, texture.pixels), texture.width, texture.height,
                                   texture.revision});
            continue;
        }
        if (found->width != texture.width || found->height != texture.height) {
            // Another size under the same key: made anew.
            textures.Release(found->texture);
            *found = {texture.key, textures.Create(desc, texture.pixels), texture.width, texture.height, texture.revision};
            continue;
        }
        if (found->revision == texture.revision) continue;
        CatchUp(texture, *found, textures);
        found->revision = texture.revision;
    }
}

SystemResult ExtractImgui(Kernel::ExtractRes<Img::ImguiFrame> frame, Kernel::ExtractRes<Img::ImguiTextureSet> set,
                          Kernel::ResMut<ExtractedImgui> out, Kernel::ResMut<ImguiTextures> mapped,
                          Kernel::ResMut<R::RenderTextures> textures) {
    if (set.Present()) Sync(*set, mapped.Get(), textures.Get());
    out.Get().frame = frame.Present() ? *frame : Img::ImguiFrame{};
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
    return mapped.Find(texture);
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
    // Dear ImGui's coordinates: the display it laid this frame's UI out in (as its backends project by the draw data's
    // own DisplaySize).
    pass.view = Engine::Math::Rect{0.0F, 0.0F, frame.displaySize.x, frame.displaySize.y};
    pass.vertices = frame.vertices;
    pass.indices = frame.indices;
    for (const Img::ImguiDraw& draw : frame.draws) {
        if (!(draw.clip.width > 0.0F) || !(draw.clip.height > 0.0F)) continue;
        const std::optional<R::TextureId> texture = Resolve(draw.texture, mapped, targets);
        if (!texture || R::SamplesUndrawn(camera, {&*texture, 1})) continue;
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

std::optional<Engine::Render::TextureId> ImguiTextures::Find(const std::uint64_t key) const noexcept {
    for (const Made& entry : made) {
        if (entry.key == key) return entry.texture;
    }
    return std::nullopt;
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
    queueMount.before.push_back(Engine::CameraRender::ComposeCameraPassesSystem{});
    queue.mounts.push_back(std::move(queueMount));
    r.AddSystem<&QueueImgui>(std::move(queue));

    setup.Prepare([](Kernel::World& world) -> Engine::Base::Result<void, Engine::Orchestration::OrchestrationError> {
        PutIfAbsent<ExtractedImgui>(world);
        PutIfAbsent<ImguiTextures>(world);
        return {};
    });
}

} // namespace GYO::Plugins::ImguiRender
