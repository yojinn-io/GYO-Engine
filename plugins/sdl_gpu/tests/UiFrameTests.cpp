// ui_render's frames on a GPU (docs/architecture/target/v2/ui.zh-Hant.md, UI-18): the triangles it makes for a border
// and round corners lie on the pixels tests/common/ui says they do, by the GPU's own rule and not the tests' copy of it.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "engine/render/RenderCommands.hpp"
#include "engine/ui/UiTypes.hpp"
#include "engine/ui_render/UiPass.hpp"
#include "engine/ui_render/UiRenderModule.hpp"

#include "GPUDevice.hpp"
#include "TestMaterials.hpp"

namespace GYO::Plugins::SDLGPU {

namespace R = GYO::Engine::Render;
namespace Ui = GYO::Engine::Ui;
namespace UR = GYO::Engine::UiRender;

namespace {

constexpr R::Color8 kBlue{0, 0, 255, 255};
constexpr R::Color8 kRed{255, 0, 0, 255};
constexpr R::Color8 kGreen{0, 255, 0, 255};

struct Picture final {
    CapturedImage image;
    [[nodiscard]] R::Color8 At(const std::uint32_t x, const std::uint32_t y) const {
        const std::size_t i = (static_cast<std::size_t>(y) * image.size.width + x) * 4;
        return R::Color8{image.pixels[i], image.pixels[i + 1], image.pixels[i + 2], image.pixels[i + 3]};
    }
};

// list drawn over blue, 32 by 24.
Picture Draw(const Ui::UiDrawList& list) {
    static const std::unique_ptr<GPUDevice> device = [] {
        auto made = GPUDevice::Create(nullptr, true);
        REQUIRE_MESSAGE(static_cast<bool>(made), (made ? std::string() : made.error().message));
        return std::move(*made);
    }();
    R::Pass2D pass;
    pass.clear = kBlue;
    UR::AppendUiDrawList(list, {}, UR::UiAtlasTextures{}, pass);
    R::RenderCommands commands;
    commands.passes.push_back(std::move(pass));
    FrameTally tally;
    R::RenderFrameReceipt receipt;
    auto captured = device->Capture({}, {}, commands, TestShaderNames(), R::TargetSize{32, 24}, tally, receipt);
    REQUIRE_MESSAGE(static_cast<bool>(captured), (captured ? std::string() : captured.error().message));
    return Picture{std::move(*captured)};
}

} // namespace

TEST_CASE("sdl_gpu pass2d: a ui box's border is one pixel on every side and its corners are round") {
    Ui::UiBoxDraw box;
    box.rect = {4.0F, 3.0F, 22.0F, 16.0F};
    box.fill = Ui::UiColor{0.0F, 1.0F, 0.0F, 1.0F};
    box.border = {1.0F, 1.0F, 1.0F, 1.0F};
    box.borderColor = Ui::UiColor{1.0F, 0.0F, 0.0F, 1.0F};
    box.radius = {6.0F, 6.0F, 0.0F, 6.0F};
    box.clip = box.rect;
    Ui::UiDrawList list;
    list.commands.emplace_back(box);
    const Picture picture = Draw(list);
    // Along the straight part of each side: background, border, fill.
    for (std::uint32_t y = 9; y < 13; ++y) {
        CHECK_MESSAGE((picture.At(3, y) == kBlue && picture.At(4, y) == kRed && picture.At(5, y) == kGreen), "[gp-ui-frame] left " << y);
        CHECK_MESSAGE((picture.At(24, y) == kGreen && picture.At(25, y) == kRed && picture.At(26, y) == kBlue), "[gp-ui-frame] right " << y);
    }
    for (std::uint32_t x = 10; x < 20; ++x) {
        CHECK_MESSAGE((picture.At(x, 2) == kBlue && picture.At(x, 3) == kRed && picture.At(x, 4) == kGreen), "[gp-ui-frame] top " << x);
        CHECK_MESSAGE((picture.At(x, 17) == kGreen && picture.At(x, 18) == kRed && picture.At(x, 19) == kBlue), "[gp-ui-frame] bottom " << x);
    }
    // Outside the curve nothing; a square corner is the border's.
    CHECK_MESSAGE(picture.At(4, 3) == kBlue, "[gp-ui-frame] top left");
    CHECK_MESSAGE(picture.At(25, 3) == kBlue, "[gp-ui-frame] top right");
    CHECK_MESSAGE(picture.At(4, 18) == kBlue, "[gp-ui-frame] bottom left");
    CHECK_MESSAGE(picture.At(25, 18) == kRed, "[gp-ui-frame] bottom right");
    // On the curve: this pixel's centre is 5.15 from the corner's centre, the border from 5 to 6; border and fill, and
    // hardly any background.
    const R::Color8 curve = picture.At(7, 4);
    CHECK_MESSAGE((curve.r > 100 && curve.g > 30 && curve.b < 30), "[gp-ui-frame] the curve " << int(curve.r) << "," << int(curve.g) << "," << int(curve.b));
}

TEST_CASE("sdl_gpu pass2d: an edge half a pixel in covers the pixels ui snaps a frame to") {
    // ui rounds such an edge up from ceil(edge - 0.5): 1.5 to 1 and 7.5 to 7.
    Ui::UiDrawList list;
    list.commands.emplace_back(Ui::UiQuadDraw{{1.5F, 1.5F, 6.0F, 6.0F}, Ui::UiColor{1.0F, 0.0F, 0.0F, 1.0F}, Ui::kNoClip});
    const Picture picture = Draw(list);
    for (std::uint32_t y = 0; y < 10; ++y) {
        for (std::uint32_t x = 0; x < 10; ++x) {
            const bool inside = x >= 1 && x < 7 && y >= 1 && y < 7;
            CHECK_MESSAGE(picture.At(x, y) == (inside ? kRed : kBlue), "[gp-ui-half-pixel] " << x << ", " << y);
        }
    }
}

} // namespace GYO::Plugins::SDLGPU
