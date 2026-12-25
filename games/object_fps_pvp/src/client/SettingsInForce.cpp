#include "client/SettingsInForce.hpp"

#include "client/SystemMounts.hpp"

#include "object_fps_pvp/client/Settings.hpp"

#include "engine/audio/Mixer.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/render/Drawables.hpp"

#include <cmath>
#include <optional>

namespace object_fps_pvp::client {

namespace AU = GYO::Engine::Audio;
namespace C = GYO::Engine::Camera;
namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace R = GYO::Engine::Render;

namespace {

// The Product's mixer, which outlives its Worlds, and the gain this World gave it (none yet: a World starts by giving it).
struct MasterVolume final {
    static constexpr bool kInSummary = false;
    AU::Mixer* mixer = nullptr;
    std::optional<double> given;
};

K::SystemResult FollowMasterVolume(K::Res<ClientSettings> settings, K::ResMut<MasterVolume> volume) {
    if (volume.Read().given == settings->masterVolume) return {};
    volume->mixer->SetMasterGain(static_cast<float>(settings->masterVolume));
    volume->given = settings->masterVolume;
    return {};
}

// The brightness is a gain on linear light, which only a Hdr camera's tonemapping pass applies; Linear is no curve, so
// that at a gain of 1 the picture would be the plain camera's.
K::SystemResult FollowPicture(K::Res<ClientSettings> settings, K::Query<K::Read<C::Camera3d>> cameras, K::Query<K::Read<R::Msaa>> samples,
                              K::Query<K::Read<R::Hdr>, K::Read<R::ColorGrading>> graded,
                              K::CommandsFor<K::Inserts<R::Msaa, R::Hdr, R::Tonemapping, R::ColorGrading>,
                                             K::Removes<R::Msaa, R::Hdr, R::Tonemapping, R::ColorGrading>>
                                  commands) {
    const auto wanted = static_cast<R::Msaa::Samples>(settings->antiAliasing);
    const auto exposure = static_cast<float>(std::log2(settings->brightness));
    cameras.ForEach([&](const K::EntityId camera, const C::Camera3d&) {
        const R::Msaa* msaa = samples.Get<R::Msaa>(camera);
        if (wanted == R::Msaa::Samples::Off) {
            if (msaa != nullptr) commands.Remove<R::Msaa>(camera);
        } else if (msaa == nullptr || msaa->samples != wanted) {
            commands.Insert(camera, R::Msaa{wanted});
        }
        const R::ColorGrading* grading = graded.Get<R::ColorGrading>(camera);
        if (exposure == 0.0F) {
            if (grading != nullptr) {
                commands.Remove<R::Hdr>(camera);
                commands.Remove<R::Tonemapping>(camera);
                commands.Remove<R::ColorGrading>(camera);
            }
        } else if (grading == nullptr || grading->global.exposure != exposure) {
            R::ColorGrading bright;
            bright.global.exposure = exposure;
            commands.Insert(camera, R::Hdr{});
            commands.Insert(camera, R::Tonemapping{R::Tonemapping::Method::Linear});
            commands.Insert(camera, bright);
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
        world.SetResource(MasterVolume{mixer, std::nullopt});
        return {};
    });
}

void BuildPictureSettings(O::WorldSetup& setup) {
    setup.Registrar().AddSystem<&FollowPicture>(InFrame("object_fps_pvp.FollowPicture", O::DefaultSchedules::preUpdate));
}

} // namespace object_fps_pvp::client
