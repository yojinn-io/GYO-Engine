#include "client/SettingsInForce.hpp"

#include "client/SceneLight.hpp"
#include "client/SystemMounts.hpp"

#include "object_fps_pvp/client/Settings.hpp"

#include "engine/audio/Mixer.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/portal_view/PortalViewModule.hpp"
#include "engine/render/Drawables.hpp"

#include <cmath>

namespace object_fps_pvp::client {

namespace AU = GYO::Engine::Audio;
namespace C = GYO::Engine::Camera;
namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace PV = GYO::Engine::PortalView;
namespace R = GYO::Engine::Render;

namespace {

// The Product's mixer, which outlives its Worlds.
struct MasterVolume final {
    static constexpr bool kInSummary = false;
    AU::Mixer* mixer = nullptr;
};

// Every frame: the mixer only stores it.
K::SystemResult FollowMasterVolume(K::Res<ClientSettings> settings, K::Res<MasterVolume> volume) {
    volume->mixer->SetMasterGain(static_cast<float>(settings->masterVolume));
    return {};
}

// The four components are this System's on the game's cameras: the game puts none there itself.
// The brightness is a gain on linear light, which only a Hdr camera's tonemapping pass applies; Linear is no curve, so
// that at a gain of 1 the picture would be the plain camera's. Not so on a lit camera: its light goes past 1, which no
// curve would leave white, and what it draws (LitCamera) applies the grading in its own shaders, before the curve.
// A doorway's camera is lit as the one that shows its picture is. Lit, it applies the grading as that one does, to its own
// things only: the picture is shown as it is. Not lit it has none, as that one's tonemapping pass goes over the picture too.
K::SystemResult FollowPicture(K::Res<ClientSettings> settings, K::Query<K::Read<C::Camera3d>> cameras, K::Query<K::Read<R::Msaa>> samples,
                              K::Query<K::Read<R::ColorGrading>> graded, K::Query<K::Read<R::Hdr>> hdr, K::Query<K::Read<LitCamera>> lit,
                              K::Query<K::Read<PV::PortalCamera>> doorways,
                              K::CommandsFor<K::Inserts<R::Msaa, R::Hdr, R::Tonemapping, R::ColorGrading>,
                                             K::Removes<R::Msaa, R::Hdr, R::Tonemapping, R::ColorGrading>>
                                  commands) {
    const auto wanted = static_cast<R::Msaa::Samples>(settings->antiAliasing);
    const auto chosen = static_cast<float>(std::log2(settings->brightness));
    cameras.ForEach([&](const K::EntityId camera, const C::Camera3d&) {
        const float exposure = doorways.Contains(camera) && !lit.Contains(camera) ? 0.0F : chosen;
        const R::Msaa* msaa = samples.Get<R::Msaa>(camera);
        if (wanted == R::Msaa::Samples::Off) {
            if (msaa != nullptr) commands.Remove<R::Msaa>(camera);
        } else if (msaa == nullptr || msaa->samples != wanted) {
            commands.Insert(camera, R::Msaa{wanted});
        }
        const R::ColorGrading* grading = graded.Get<R::ColorGrading>(camera);
        if (exposure == 0.0F) {
            if (grading != nullptr) commands.Remove<R::ColorGrading>(camera);
        } else if (grading == nullptr || grading->global.exposure != exposure) {
            R::ColorGrading bright;
            bright.global.exposure = exposure;
            commands.Insert(camera, bright);
        }
        // Looked at by itself: a camera may be lit only after the brightness reached it.
        const bool linear = exposure != 0.0F && !lit.Contains(camera);
        if (linear && !hdr.Contains(camera)) {
            commands.Insert(camera, R::Hdr{});
            commands.Insert(camera, R::Tonemapping{R::Tonemapping::Method::Linear});
        } else if (!linear && hdr.Contains(camera)) {
            commands.Remove<R::Hdr>(camera);
            commands.Remove<R::Tonemapping>(camera);
        }
    });
    return {};
}

} // namespace

void BuildMasterVolume(O::WorldSetup& setup) {
    AU::Mixer* mixer = setup.ProductBuffer().Find<AU::Mixer>();
    if (mixer == nullptr) return;  // no sdl_audio: silent
    setup.Registrar().Resource<MasterVolume>({.name = "object_fps_pvp.MasterVolume"});
    setup.Registrar().AddSystem<&FollowMasterVolume>(InFrame("object_fps_pvp.FollowMasterVolume", O::DefaultSchedules::preUpdate));
    setup.Prepare([mixer](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        world.SetResource(MasterVolume{mixer});
        return {};
    });
}

void BuildPictureSettings(O::WorldSetup& setup) {
    setup.Registrar().AddSystem<&FollowPicture>(InFrame("object_fps_pvp.FollowPicture", O::DefaultSchedules::preUpdate));
}

} // namespace object_fps_pvp::client
