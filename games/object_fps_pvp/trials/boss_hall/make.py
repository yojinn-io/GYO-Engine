"""Makes the trial's program from the client tests' harness: the running game, each frame drawn on a device without a
window, then the cases of cases.cpp.   make.py <ClientTests.cpp> <out.cpp>"""
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve()

s = open(sys.argv[1]).read()


def one(old, new):
    global s
    assert s.count(old) == 1, (s.count(old), old)
    s = s.replace(old, new)


one("#include <doctest/doctest.h>", f"""#include <doctest/doctest.h>
#include "{HERE.with_name("hook.hpp")}"
#include "GPUDevice.hpp"
#include "client/FrameEntities.hpp"
#include "client/SceneLight.hpp"
#include "client/SkyView.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/render/RenderMeshes.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/RenderTextures.hpp"
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fstream>""")
one("K::SystemResult KeepPicture(K::Res<R::RenderCommands> commands) {\n", """// The trial's: the frames drawn on a device without a window, the last one kept.
bool shotOn = false;
int shotRepeat = 1;
const void* shotWorld = nullptr;
GYO::Plugins::SDLGPU::CapturedImage shotImage;
GYO::Plugins::SDLGPU::FrameTally shotTally;
double shotMs = 0;
double shotMatchMs = 0;
std::vector<double> shotGpu, shotRecord;
GYO::Plugins::SDLGPU::GPUDevice& ShotDevice() {
    static std::unique_ptr<GYO::Plugins::SDLGPU::GPUDevice> device = [] {
        auto made = GYO::Plugins::SDLGPU::GPUDevice::Create(nullptr, std::getenv("SHOT_VALIDATION") != nullptr);
        REQUIRE_MESSAGE(static_cast<bool>(made), (made ? std::string() : made.error().message));
        return std::move(*made);
    }();
    return *device;
}
K::SystemResult KeepPicture(K::Res<R::RenderCommands> commands, K::Res<R::RenderTextures> textures, K::Res<R::RenderMeshes> meshes,
                            K::Res<R::RenderShaders> shaders, K::ResMut<R::RenderFrameReceipt> receipt) {
    if (shotOn) {
        if (shotWorld != static_cast<const void*>(&*textures)) {
            ShotDevice().ForgetMeshes();
            ShotDevice().ForgetTextures();
            ShotDevice().ForgetShaders();
            shotWorld = &*textures;
        }
        const auto began = std::chrono::steady_clock::now();
        // Again and again the same frame, the last one the figure: the device is not idle before it.
        for (int turn = 0; turn < shotRepeat; ++turn) {
            shotTally = {};
            auto got = ShotDevice().Capture(textures->Pending(), meshes->Pending(), *commands, *shaders, R::TargetSize{1280, 720}, shotTally, receipt.Get());
            REQUIRE_MESSAGE(static_cast<bool>(got), (got ? std::string() : got.error().message));
            shotImage = std::move(*got);
        }
        shotMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
        if (shotRepeat > 1) {
            const auto done = ShotDevice().LastFrameSeenDone();
            const auto timing = ShotDevice().LastFrameTiming();
            REQUIRE((done && timing && done->frame == timing->frame));
            shotGpu.push_back(std::chrono::duration<double, std::milli>(done->within).count());
            double record = 0;
            for (const auto& pass : timing->passes) record += std::chrono::duration<double, std::milli>(pass.cpu).count();
            shotRecord.push_back(record);
        }
    }
""")
one("            REQUIRE(static_cast<bool>(match->RunFrame()));\n            if (afterMatchFrame) afterMatchFrame();\n", """            const auto matchBegan = std::chrono::steady_clock::now();
            REQUIRE(static_cast<bool>(match->RunFrame()));
            shotMatchMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - matchBegan).count();
            if (afterMatchFrame) afterMatchFrame();
""")
one("        auto loaded = PC::LoadPresentation(PVP_CONTENT_ROOT, error);", "        auto loaded = PC::LoadPresentation(setupContentRoot.value_or(PVP_CONTENT_ROOT), error);")
one("        description.worlds.push_back(std::move(solo));\n", "        if (setupWorlds) setupWorlds(solo, game, this->content, directoryUsed);\n        description.worlds.push_back(std::move(solo));\n")
one("        start.dataDirectory = dataDirectory.empty() ? ownDirectory.Utf8() : std::move(dataDirectory);\n", "        start.dataDirectory = dataDirectory.empty() ? ownDirectory.Utf8() : std::move(dataDirectory);\n        const std::string directoryUsed = start.dataDirectory;\n")
one("std::function<PC::ClientContent::Loaded()> setupLoad;\n", """std::function<PC::ClientContent::Loaded()> setupLoad;
// The trial's: its hall hung in the Client's Worlds.
std::function<void(O::WorldDescription& solo, O::WorldDescription& frame, std::shared_ptr<PC::ClientContent>, const std::string& directory)> setupWorlds;
""")
s += HERE.with_name("cases.cpp").read_text()
open(sys.argv[2], "w").write(s)
