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
#include <cstdint>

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

// What applies the brightness to a camera's picture, once.
enum class BrightnessBy : std::uint8_t {
    // The camera's own tonemapping pass. The brightness is a gain on linear light, which only a Hdr camera's pass applies.
    OwnPass,
    // The shaders of what it draws (LitCamera), before the curve: its light goes past 1, which no curve would leave white.
    ItsShaders,
    // The camera that shows the picture: a doorway's, in an arena without a light. (Lit, a doorway's camera applies it to
    // its own things as the one that shows its picture does to its own: the picture itself is shown as it is.)
    ItsViewer,
};

// The components are this System's on the game's cameras: the game puts none there itself. A doorway's Msaa is portal_view's
// (its viewer's).
K::SystemResult FollowPicture(K::Res<ClientSettings> settings, K::Query<K::Read<C::Camera3d>> cameras, K::Query<K::Read<R::Msaa>> samples,
                              K::Query<K::Read<R::ColorGrading>> graded, K::Query<K::Read<R::Hdr>> hdr, K::Query<K::Read<R::Tonemapping>> curves,
                              K::Query<K::Read<LitCamera>> lit, K::Query<K::Read<PV::PortalCamera>> doorways,
                              K::CommandsFor<K::Inserts<R::Msaa, R::Hdr, R::Tonemapping, R::ColorGrading>,
                                             K::Removes<R::Msaa, R::Hdr, R::Tonemapping, R::ColorGrading>>
                                  commands) {
    const auto wanted = static_cast<R::Msaa::Samples>(settings->antiAliasing);
    const auto exposure = static_cast<float>(std::log2(settings->brightness));
    const bool adjusted = exposure != 0.0F;
    cameras.ForEach([&](const K::EntityId camera, const C::Camera3d&) {
        const bool doorway = doorways.Contains(camera);
        if (!doorway) {
            const R::Msaa* msaa = samples.Get<R::Msaa>(camera);
            if (wanted == R::Msaa::Samples::Off) {
                if (msaa != nullptr) commands.Remove<R::Msaa>(camera);
            } else if (msaa == nullptr || msaa->samples != wanted) {
                commands.Insert(camera, R::Msaa{wanted});
            }
        }
        const BrightnessBy by = lit.Contains(camera) ? BrightnessBy::ItsShaders : doorway ? BrightnessBy::ItsViewer : BrightnessBy::OwnPass;
        // Each component looked at by itself: a camera may be lit only after the brightness reached it.
        const R::ColorGrading* grading = graded.Get<R::ColorGrading>(camera);
        if (!adjusted || by == BrightnessBy::ItsViewer) {
            if (grading != nullptr) commands.Remove<R::ColorGrading>(camera);
        } else if (grading == nullptr || grading->global.exposure != exposure) {
            R::ColorGrading bright;
            bright.global.exposure = exposure;
            commands.Insert(camera, bright);
        }
        const bool pass = adjusted && by == BrightnessBy::OwnPass;
        if (pass && !hdr.Contains(camera)) commands.Insert(camera, R::Hdr{});
        if (!pass && hdr.Contains(camera)) commands.Remove<R::Hdr>(camera);
        // Linear is no curve, so that at a gain of 1 the picture would be the plain camera's. A doorway's camera has none
        // where its viewer has none: the sky seen in the doorway would go through a curve that the one around it does not.
        // (What is brighter than white there is cut before the viewer darkens it: a doorway's picture has 8 bits a channel.)
        const bool linear = adjusted && by != BrightnessBy::ItsShaders;
        if (linear && !curves.Contains(camera)) commands.Insert(camera, R::Tonemapping{R::Tonemapping::Method::Linear});
        if (!linear && curves.Contains(camera)) commands.Remove<R::Tonemapping>(camera);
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
