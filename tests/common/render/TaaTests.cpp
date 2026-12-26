// A 3D camera's temporal anti-aliasing as data (render-pipeline D declaration section 3, D3-1): the jitter, its
// projection, a camera's histories (made, swapped, reset, let go) and the TAA pass. No World, no backend. Tags
// "[taa-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <optional>
#include <vector>

#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/render/CameraHistory.hpp"
#include "engine/render/Compose.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/ShaderAbi.hpp"
#include "engine/render/Taa.hpp"

#include "Receipts.hpp"

namespace M = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace Abi = GYO::Engine::Render::ShaderAbi;

namespace {

bool Near(const float a, const float b, const float tolerance = 1e-6F) { return std::fabs(a - b) <= tolerance; }

bool Same(const M::Vec2 a, const M::Vec2 b) { return a.x == b.x && a.y == b.y; }

bool Same(const M::Matrix4& a, const M::Matrix4& b) { return a.values == b.values; }

// A point's place on the screen in normalized device coordinates (x, y) through clipFromView.
M::Vec2 Ndc(const M::Matrix4& clipFromView, const float x, const float y, const float z) {
    const auto& m = clipFromView.values;
    const float cx = m[0] * x + m[4] * y + m[8] * z + m[12];
    const float cy = m[1] * x + m[5] * y + m[9] * z + m[13];
    const float cw = m[3] * x + m[7] * y + m[11] * z + m[15];
    return M::Vec2{cx / cw, cy / cw};
}

// A camera's need with distinct views, so a test can tell which one a value came from.
R::CameraHistoryNeed NeedOf(const std::uint64_t camera, const float shift = 0.0F, const bool cut = false) {
    R::CameraHistoryNeed need;
    need.camera = camera;
    need.taa = true;
    need.cut = cut;
    need.clipFromView = M::MakePerspective(1.0F, 40.0F / 24.0F, 0.1F, 100.0F);
    need.viewFromWorld = M::MakeTranslation(M::Vec3{shift, 0.0F, 0.0F});
    need.clipFromWorld = M::Multiply(need.clipFromView, need.viewFromWorld);
    need.viewSize = M::Vec2{40.0F, 24.0F};
    return need;
}

// One frame of a TAA camera's histories: synced, its TAA pass drawn (its next history written) and the frame done.
struct Frames {
    R::RenderTextures textures;
    R::CameraHistories histories;
    std::uint64_t table = 1;

    Frames() { textures.SetMainSize(R::TargetSize{40, 24}); }

    std::vector<R::SyncedCameraHistory> Run(const std::vector<R::CameraHistoryNeed>& needs, const bool done = true) {
        std::vector<R::SyncedCameraHistory> drawn = R::SyncCameraHistories(needs, table, textures, histories);
        R::RenderCommands commands;
        for (const R::SyncedCameraHistory& synced : drawn) {
            if (!synced.taa) continue;
            R::PassFullscreen pass;
            pass.moreTargets = {synced.taa->write};
            commands.passes.push_back(pass);
        }
        textures.EndFrame(commands, done ? GYO::Test::AllDoneReceipt(commands, textures.Pending()) : R::RenderFrameReceipt{});
        return drawn;
    }
};

} // namespace

TEST_CASE("render: taa: the jitter is Bevy's eight Halton(2, 3) values less 0.5, taken by the camera's own count") {
    CHECK_MESSAGE((Same(R::kTaaJitter[0], M::Vec2{0.0F, 0.0F}) && Same(R::kTaaJitter[1], M::Vec2{0.0F, -0.16666666F}) &&
                   Same(R::kTaaJitter[3], M::Vec2{0.25F, -0.3888889F}) && Same(R::kTaaJitter[7], M::Vec2{0.375F, 0.055555582F})),
                  "[taa-jitter-values] bevy_anti_alias/src/taa/mod.rs:368-377");
    CHECK_MESSAGE((Same(R::TaaJitterOf(0), R::kTaaJitter[0]) && Same(R::TaaJitterOf(5), R::kTaaJitter[5]) && Same(R::TaaJitterOf(8), R::kTaaJitter[0]) &&
                   Same(R::TaaJitterOf(11), R::kTaaJitter[3])),
                  "[taa-jitter-cycle] the count modulo 8 (Bevy: FrameCount % 8)");
}

TEST_CASE("render: taa: a jittered projection: an orthographic one translated, a perspective one sheared, as Bevy's; every point moves the offset") {
    const M::Vec2 offset{0.25F, -0.5F};
    const M::Vec2 view{100.0F, 50.0F};
    // Bevy's jitter: offset * (2, -2) / view_size.
    const float jx = 0.005F;
    const float jy = 0.02F;
    const M::Matrix4 ortho = M::MakeOrthographic(-10.0F, 10.0F, -5.0F, 5.0F, 0.1F, 50.0F);
    const M::Matrix4 jitteredOrtho = R::JitterProjection(ortho, offset, view);
    M::Matrix4 bevyOrtho = ortho;
    bevyOrtho.values[12] -= jx;
    bevyOrtho.values[13] -= jy;
    CHECK_MESSAGE(Same(jitteredOrtho, bevyOrtho), "[taa-jitter-ortho] w 1: w_axis.xy -= jitter (bevy_render/src/camera.rs:893-897)");
    // Bevy's right-handed perspective (glam's perspective_rh: w = -z): z_axis.xy += jitter.
    M::Matrix4 rightHanded = M::MakePerspective(1.0F, 2.0F, 0.1F, 100.0F);
    rightHanded.values[11] = -1.0F;
    M::Matrix4 bevyPerspective = rightHanded;
    bevyPerspective.values[8] += jx;
    bevyPerspective.values[9] += jy;
    CHECK_MESSAGE(Same(R::JitterProjection(rightHanded, offset, view), bevyPerspective),
                  "[taa-jitter-perspective] w -z: z_axis.xy += jitter (camera.rs:898-901)");
    // GYO's left-handed perspective (w = +z) and the orthographic one: every point moves by -jitter in clip space.
    const M::Matrix4 leftHanded = M::MakePerspective(1.0F, 2.0F, 0.1F, 100.0F);
    const M::Matrix4 jitteredLeft = R::JitterProjection(leftHanded, offset, view);
    for (const float z : {0.5F, 5.0F, 60.0F}) {
        const M::Vec2 before = Ndc(leftHanded, 1.0F, -2.0F, z);
        const M::Vec2 after = Ndc(jitteredLeft, 1.0F, -2.0F, z);
        CHECK_MESSAGE((Near(after.x - before.x, -jx) && Near(after.y - before.y, -jy)), "[taa-jitter-left-handed] the same move at every depth");
        const M::Vec2 orthoBefore = Ndc(ortho, 1.0F, -2.0F, z);
        const M::Vec2 orthoAfter = Ndc(jitteredOrtho, 1.0F, -2.0F, z);
        CHECK_MESSAGE((Near(orthoAfter.x - orthoBefore.x, -jx) && Near(orthoAfter.y - orthoBefore.y, -jy)), "[taa-jitter-ortho-move] alike");
    }
    CHECK_MESSAGE(Same(R::JitterProjection(leftHanded, offset, M::Vec2{0.0F, 50.0F}), leftHanded), "[taa-jitter-empty] no view, no jitter");
}

TEST_CASE("render: taa: a camera's two histories swap by its count; the next frame the same pair; reset starts again from jitter 0") {
    Frames frames;
    const R::CameraTaa first = *frames.Run({NeedOf(4, 1.0F)}).at(0).taa;
    const R::CameraHistories::Entry* entry = frames.histories.Of(4);
    REQUIRE((entry != nullptr && entry->taa.has_value()));
    const R::TextureId a = (*entry->taa)[0];
    const R::TextureId b = (*entry->taa)[1];
    const R::RenderTargetDesc* desc = frames.textures.FindTarget(a);
    REQUIRE(desc != nullptr);
    CHECK_MESSAGE((desc->format == R::RenderTargetFormat::Rgba8Unorm && desc->filter == R::TextureFilter::Linear &&
                   std::holds_alternative<R::FollowTarget>(desc->size) && !(a == b)),
                  "[taa-history-made] two of the picture's format, Linear, the target's size");
    CHECK_MESSAGE((first.reset && first.write == a && Same(first.jitter, R::kTaaJitter[0])), "[taa-history-first] a new pair: reset, jitter 0");
    CHECK_MESSAGE(Same(first.jitteredClipFromWorld, M::Multiply(R::JitterProjection(NeedOf(4, 1.0F).clipFromView, R::kTaaJitter[0], M::Vec2{40.0F, 24.0F}),
                                                                NeedOf(4, 1.0F).viewFromWorld)),
                  "[taa-history-jittered] its 3D passes' clip from world: the jittered projection times the view");
    const R::SyncedCameraHistory secondFrame = frames.Run({NeedOf(4, 2.0F)}).at(0);
    const R::CameraTaa second = *secondFrame.taa;
    CHECK_MESSAGE((!second.reset && second.read == a && second.write == b && Same(second.jitter, R::kTaaJitter[1])),
                  "[taa-history-swap] reads what the frame before wrote, writes the other; jitter 1");
    CHECK_MESSAGE(Same(secondFrame.history.previousClipFromWorld, NeedOf(4, 1.0F).clipFromWorld), "[taa-history-previous] the frame before's unjittered view");
    const R::CameraTaa third = *frames.Run({NeedOf(4, 3.0F)}).at(0).taa;
    CHECK_MESSAGE((!third.reset && third.read == b && third.write == a && Same(third.jitter, R::kTaaJitter[2]) &&
                   (*frames.histories.Of(4)->taa)[0] == a),
                  "[taa-history-kept] the same pair, swapped again");
    const R::SyncedCameraHistory resetFrame = frames.Run({NeedOf(4, 4.0F, true)}).at(0);
    const R::CameraTaa reset = *resetFrame.taa;
    CHECK_MESSAGE((reset.reset && resetFrame.history.reset && Same(reset.jitter, R::kTaaJitter[0]) &&
                   Same(resetFrame.history.previousClipFromWorld, NeedOf(4, 4.0F).clipFromWorld)),
                  "[taa-history-reset] CameraCut::reset: from jitter 0, no motion of the camera");
    const R::CameraTaa after = *frames.Run({NeedOf(4, 5.0F)}).at(0).taa;
    CHECK_MESSAGE((!after.reset && Same(after.jitter, R::kTaaJitter[1]) && after.read == reset.write), "[taa-history-after-reset] counts on from 0");
}

TEST_CASE("render: taa: a history without its picture starts again; a new size, a new format or a new table makes new ones; a camera gone lets go") {
    Frames frames;
    frames.Run({NeedOf(4)});
    frames.Run({NeedOf(4)}, false);
    // The frame before was not done: what it wrote has no picture yet (never drawn on at its size).
    const R::CameraTaa undone = *frames.Run({NeedOf(4)}).at(0).taa;
    CHECK_MESSAGE(undone.reset, "[taa-history-no-picture] the history read has no picture: reset (RP-3 never asserts)");
    const R::CameraHistories::Entry before = *frames.histories.Of(4);
    R::CameraHistoryNeed hdr = NeedOf(4);
    hdr.hdr = true;
    const R::CameraTaa remade = *frames.Run({hdr}).at(0).taa;
    const R::CameraHistories::Entry& now = *frames.histories.Of(4);
    const R::RenderTargetDesc* desc = frames.textures.FindTarget((*now.taa)[0]);
    REQUIRE(desc != nullptr);
    CHECK_MESSAGE((remade.reset && !((*now.taa)[0] == (*before.taa)[0]) && desc->format == R::RenderTargetFormat::Rgba16Float &&
                   frames.textures.FindTarget((*before.taa)[0]) == nullptr),
                  "[taa-history-format] Hdr: new histories of Rgba16Float, the old let go");
    R::CameraHistoryNeed other = hdr;
    other.output = frames.textures.CreateTarget(R::RenderTargetDesc{});
    const R::CameraTaa moved = *frames.Run({other}).at(0).taa;
    CHECK_MESSAGE((moved.reset && frames.histories.Of(4)->output == other.output), "[taa-history-output] another target: new histories");
    const R::CameraHistories::Entry onOther = *frames.histories.Of(4);
    frames.table = 2;
    const R::CameraTaa replaced = *frames.Run({other}).at(0).taa;
    CHECK_MESSAGE((replaced.reset && !((*frames.histories.Of(4)->taa)[0] == (*onOther.taa)[0]) &&
                   frames.textures.FindTarget((*onOther.taa)[0]) == nullptr && frames.histories.table == 2),
                  "[taa-history-table] a new source World: every history dropped, its camera's new");
    const R::CameraHistories::Entry last = *frames.histories.Of(4);
    frames.Run({});
    CHECK_MESSAGE((frames.histories.entries.empty() && frames.textures.FindTarget((*last.taa)[0]) == nullptr &&
                   frames.textures.FindTarget((*last.taa)[1]) == nullptr),
                  "[taa-history-gone] not drawn this frame: let go");
    CHECK_MESSAGE(frames.Run({NeedOf(4)}).at(0).taa->reset, "[taa-history-back] back: new histories, reset");
}

TEST_CASE("render: taa: a TAA history without its picture starts the TAA alone, the view goes on; TAA off and on again; a camera without TAA keeps its view at a new format or target") {
    Frames frames;
    frames.Run({NeedOf(4, 1.0F)});
    frames.Run({NeedOf(4, 2.0F)}, false);
    const R::SyncedCameraHistory undone = frames.Run({NeedOf(4, 3.0F)}).at(0);
    CHECK_MESSAGE((undone.taa->reset && !undone.history.reset && Same(undone.history.previousClipFromWorld, NeedOf(4, 2.0F).clipFromWorld)),
                  "[taa-history-taa-only-reset] its TAA starts again; its view goes on (its motion, its motion blur drawn)");
    // TAA off: its two histories let go, the view goes on; on again: new ones, its TAA reset (never reads one not drawn).
    const R::CameraHistories::Entry withTaa = *frames.histories.Of(4);
    R::CameraHistoryNeed off = NeedOf(4, 4.0F);
    off.taa = false;
    const R::SyncedCameraHistory offFrame = frames.Run({off}).at(0);
    CHECK_MESSAGE((!offFrame.taa && !offFrame.history.reset && !frames.histories.Of(4)->taa && frames.textures.FindTarget((*withTaa.taa)[0]) == nullptr &&
                   frames.textures.FindTarget((*withTaa.taa)[1]) == nullptr),
                  "[taa-history-taa-off] TAA off: its histories let go, its view goes on");
    const R::SyncedCameraHistory onFrame = frames.Run({NeedOf(4, 5.0F)}).at(0);
    CHECK_MESSAGE((onFrame.taa && onFrame.taa->reset && !onFrame.history.reset && frames.histories.Of(4)->taa.has_value()),
                  "[taa-history-taa-on] TAA on again: new histories, its TAA reset; its view goes on");
    // A camera with motion alone (MotionBlur): no TAA histories; another format or target keeps its view.
    Frames motion;
    R::CameraHistoryNeed blur = NeedOf(7, 1.0F);
    blur.taa = false;
    motion.Run({blur});
    blur.clipFromWorld = NeedOf(7, 2.0F).clipFromWorld;
    blur.hdr = true;
    blur.output = motion.textures.CreateTarget(R::RenderTargetDesc{});
    const R::SyncedCameraHistory kept = motion.Run({blur}).at(0);
    CHECK_MESSAGE((!kept.taa && !kept.history.reset && !motion.histories.Of(7)->taa && Same(kept.history.previousClipFromWorld, NeedOf(7, 1.0F).clipFromWorld)),
                  "[taa-history-motion-only] no TAA histories; a new format and target keep its view");
}

TEST_CASE("render: taa: the TAA pass reads the picture, its history, motion and depth, writes the next picture and history; on a reset no history") {
    R::RenderTextures textures;
    textures.SetMainSize(R::TargetSize{40, 24});
    R::RenderShaders shaders;
    R::CameraPictures pictures;
    R::CameraPictureNeed need = *R::PictureNeedOf(4, std::nullopt, true, 1, true);
    R::SyncCameraPictures(std::vector<R::CameraPictureNeed>{need}, textures, pictures);
    R::ExtractedCamera camera;
    camera.entity = 4;
    camera.is3d = true;
    camera.hdr = true;
    camera.picture = pictures.Of(4)->picture;
    camera.depth = textures.CreateTarget(R::RenderTargetDesc{});
    camera.motion = textures.CreateTarget(R::RenderTargetDesc{});
    R::CameraTaa taa;
    taa.read = textures.CreateTarget(R::RenderTargetDesc{});
    taa.write = textures.CreateTarget(R::RenderTargetDesc{});
    taa.reset = false;
    camera.taa = taa;
    R::ExtractedCamera noTaa = camera;
    noTaa.taa.reset();
    CHECK_MESSAGE(!R::CameraTaaPass(shaders, noTaa, pictures, textures).has_value(), "[taa-pass-none] no TAA, no pass");
    const R::TextureId source = camera.picture->colour;
    const std::optional<R::PassFullscreen> pass = R::CameraTaaPass(shaders, camera, pictures, textures);
    REQUIRE((pass.has_value() && camera.picture->second.has_value()));
    CHECK_MESSAGE((pass->inputs == std::vector<R::TextureId>{source, taa.read, *camera.motion, *camera.depth} && pass->moreTargets == std::vector<R::TextureId>{taa.write} &&
                   pass->target == camera.picture->second && camera.secondCurrent),
                  "[taa-pass-io] Bevy's four inputs; the next picture becomes the camera's current one, the next history beside it");
    Abi::TaaParameters parameters{};
    REQUIRE(pass->parameters.size() == sizeof(parameters));
    std::memcpy(&parameters, pass->parameters.data(), sizeof(parameters));
    CHECK_MESSAGE((parameters.lanes[0] == 0.0F && parameters.lanes[1] == 1.0F), "[taa-pass-parameters] not reset; linear light (Bevy's TONEMAP)");
    camera.taa->reset = true;
    const R::TextureId resetSource = *camera.picture->second;
    const std::optional<R::PassFullscreen> resetPass = R::CameraTaaPass(shaders, camera, pictures, textures);
    REQUIRE(resetPass.has_value());
    std::memcpy(&parameters, resetPass->parameters.data(), sizeof(parameters));
    CHECK_MESSAGE((resetPass->inputs[1] == resetSource && parameters.lanes[0] == 1.0F),
                  "[taa-pass-reset] reset: the picture in the history's slot (not sampled, Bevy's RESET); the history not read");
}
