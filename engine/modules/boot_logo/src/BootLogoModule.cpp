#include "engine/boot_logo/BootLogoModule.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "BootLogoPass.hpp"
#include "BootLogoState.hpp"
#include "engine/asset/AssetId.hpp"
#include "engine/asset/ContentPath.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/asset/ReadWholeFile.hpp"
#include "engine/base/Assert.hpp"
#include "engine/base/Error.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/image/PngLoader.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"
#include "engine/world_time/TimeTypes.hpp"

namespace GYO::Engine::BootLogo {

namespace Detail {

namespace {

constexpr std::int64_t kNanosecondsPerSecond = 1'000'000'000;

constexpr std::int64_t ToNanoseconds(const double seconds) {
    return static_cast<std::int64_t>((seconds > 0.0 ? seconds : 0.0) * static_cast<double>(kNanosecondsPerSecond));
}

constexpr std::int64_t kFadeNanoseconds = ToNanoseconds(kFadeSeconds);

} // namespace

BootLogoState::BootLogoState(std::shared_ptr<const Image::ImageData> picture, const Render::Color8 background, const double seconds,
                             Orchestration::GenerationGate& gate)
    : picture_(std::move(picture)), background_(background), minimum_(ToNanoseconds(seconds)), gate_(&gate) {}

void BootLogoState::Join() noexcept {
    if (phase_ != Phase::Off || picture_ == nullptr) return;
    phase_ = Phase::Waiting;
    gate_->Hold();
}

float BootLogoState::Advance(const std::int64_t realDeltaNanoseconds) noexcept {
    const std::int64_t delta = std::max<std::int64_t>(realDeltaNanoseconds, 0);
    switch (phase_) {
    case Phase::Off:
    case Phase::Done: return 0.0F;
    case Phase::Waiting:
        // The first frame drawn: the minimum time counts from here.
        phase_ = Phase::Shown;
        return 1.0F;
    case Phase::Shown:
        shown_ += delta;
        if (shown_ < minimum_ || gate_->WorldsLoading() > 0) return 1.0F;
        phase_ = Phase::Fading;
        return 1.0F;
    case Phase::Fading:
        fading_ += delta;
        if (fading_ >= kFadeNanoseconds) {
            phase_ = Phase::Done;
            picture_.reset();
            gate_->Release();
            return 0.0F;
        }
        return 1.0F - static_cast<float>(fading_) / static_cast<float>(kFadeNanoseconds);
    }
    return 0.0F;
}

} // namespace Detail

namespace {

using Kernel::SystemResult;

// The main target's size as the World that has the window knows it (camera's target 0); nullopt until it is known.
struct BootLogoTarget final {
    std::optional<Detail::TargetPixels> pixels;
};
void HashValue(Kernel::Hasher&, const BootLogoTarget&) {}

// This World's part: the Product's logo state and the picture's texture in this World's RenderTextures.
struct BootLogoDraw final {
    Detail::BootLogoState* state = nullptr;
    std::optional<Render::TextureId> texture;
};
void HashValue(Kernel::Hasher&, const BootLogoDraw&) {}

std::optional<Detail::TargetPixels> PixelsOf(const Camera::CameraTargetSizes& sizes) {
    const Camera::TargetSize* size = sizes.Find(Camera::CameraTarget{});
    if (size == nullptr || size->physicalSize.x <= 0 || size->physicalSize.y <= 0) return std::nullopt;
    return Detail::TargetPixels{static_cast<std::uint32_t>(size->physicalSize.x), static_cast<std::uint32_t>(size->physicalSize.y)};
}

void SetIfChanged(Kernel::ResMut<BootLogoTarget>& target, const std::optional<Detail::TargetPixels>& pixels) {
    if (target.Read().pixels != pixels) target->pixels = pixels;
}

SystemResult BootLogoTargetFromSource(Kernel::ExtractRes<Camera::CameraTargetSizes> sizes, Kernel::ResMut<BootLogoTarget> target) {
    SetIfChanged(target, sizes.Present() ? PixelsOf(*sizes) : std::nullopt);
    return {};
}

SystemResult BootLogoTargetHere(Kernel::Res<Camera::CameraTargetSizes> sizes, Kernel::ResMut<BootLogoTarget> target) {
    SetIfChanged(target, PixelsOf(*sizes));
    return {};
}

SystemResult QueueBootLogo(Kernel::Res<WorldTime::RealTime> time, Kernel::Res<BootLogoTarget> target, Kernel::ResMut<BootLogoDraw> draw,
                           Kernel::ResMut<Render::RenderCommands> commands, Kernel::ResMut<Render::RenderTextures> textures) {
    Detail::BootLogoState& state = *draw.Read().state;
    const float opacity = state.Advance(time->delta);
    if (opacity <= 0.0F) {
        if (draw.Read().texture) {
            textures->Release(*draw.Read().texture);
            draw->texture.reset();
        }
        return {};
    }
    const Image::ImageData& picture = *state.Picture();
    if (!draw.Read().texture) {
        draw->texture = textures->Create(Render::TextureDesc{picture.Width(), picture.Height(), Render::TextureFilter::Linear},
                                         std::vector<std::uint8_t>(picture.Pixels().begin(), picture.Pixels().end()));
    }
    const std::optional<Detail::TargetPixels>& pixels = target->pixels;
    const std::optional<Math::Rect> rect =
        pixels ? Detail::PictureRect(pixels->width, pixels->height, picture.Width(), picture.Height(), kHeightOfShortSide) : std::nullopt;
    commands->passes.push_back(Detail::LogoPass(state.Background(), opacity, pixels, *draw.Read().texture, rect));
    return {};
}

// Why the picture is not there; its code is what Configure reports.
enum class PictureFailureCode : std::uint8_t {
    // BL-E1: the author's path is not a relative content path, or the product gives no content root.
    BadPath = 1,
    // BL-E2: the file cannot be read.
    Unreadable,
    // BL-E3: not a PNG the image Module decodes.
    NotPng,
};
[[nodiscard]] constexpr const char* ToString(const PictureFailureCode code) noexcept {
    switch (code) {
    case PictureFailureCode::BadPath: return "BL-E1";
    case PictureFailureCode::Unreadable: return "BL-E2";
    case PictureFailureCode::NotPng: return "BL-E3";
    }
    return "Unknown";
}
using PictureFailure = Base::Error<PictureFailureCode>;

constexpr std::string_view kEngineLogoName = "gyo_boot_logo.png";

Base::Result<Image::ImageData, PictureFailure> Decode(const std::span<const std::byte> bytes, const std::string_view path,
                                                      const std::string& what) {
    const Image::PngLoader loader;
    Asset::LoadContext context(Asset::AssetId("gyo.boot_logo"), std::string(path), Image::PngLoader::kDefaultMaxBytes);
    auto image = loader.Load(bytes, Image::PngSettings{}, context);
    if (!image) {
        return Base::Err(PictureFailure::Make(PictureFailureCode::NotPng, what + " is not a PNG it can draw: " + Base::Describe(image.error())));
    }
    return std::move(*image);
}

// The engine's logo, or the author's PNG under the content root.
Base::Result<Image::ImageData, PictureFailure> ReadPicture(const Orchestration::ProductSetup& setup, const BootLogoOptions& options) {
    if (options.image.empty()) return Decode(Detail::EngineLogoPng(), kEngineLogoName, "the engine's boot logo");
    const std::string what = "BootLogoOptions::image '" + options.image + "'";
    const auto* assets = setup.Options<WorldAsset::AssetOptions>();
    if (assets == nullptr || assets->contentRoot.empty()) {
        return Base::Err(PictureFailure::Make(PictureFailureCode::BadPath,
                                              what + ": the product gives no content root (world_asset's AssetOptions::contentRoot)"));
    }
    if (!Asset::IsRelativeContentPath(options.image)) {
        return Base::Err(PictureFailure::Make(PictureFailureCode::BadPath, what + " is not a relative content path"));
    }
    const std::string path = Asset::JoinContentRoot(assets->contentRoot, options.image);
    auto bytes = Asset::ReadWholeFile(path, Image::PngLoader::kDefaultMaxBytes);
    if (!bytes) {
        return Base::Err(PictureFailure::Make(PictureFailureCode::Unreadable,
                                              what + " cannot be read (" + path + "): " + Base::Describe(bytes.error())));
    }
    return Decode(*bytes, options.image, what);
}

Kernel::SystemOptions At(std::string name, std::string schedule, std::string_view stage) {
    Kernel::SystemOptions options;
    options.name = std::move(name);
    Kernel::Mount mount;
    mount.schedule = std::move(schedule);
    mount.stage = std::string(stage);
    options.mounts.push_back(std::move(mount));
    return options;
}

} // namespace

void BootLogoModule::Configure(Orchestration::ProductSetup& setup) {
    const BootLogoOptions* given = setup.Options<BootLogoOptions>();
    const BootLogoOptions options = given != nullptr ? *given : BootLogoOptions{};
    std::shared_ptr<const Image::ImageData> picture;
    if (options.enabled) {
        auto read = ReadPicture(setup, options);
        if (!read) {
            setup.Report(ToString(read.error().code), read.error().message);
            return;
        }
        picture = std::make_shared<const Image::ImageData>(std::move(*read));
    }
    setup.Buffer().Create<Detail::BootLogoState>(std::move(picture), options.background, options.seconds, setup.Generation());
}

void BootLogoModule::Build(Orchestration::WorldSetup& setup) {
    auto* state = setup.ProductBuffer().Find<Detail::BootLogoState>();
    GYO_ASSERT(state != nullptr && "boot_logo's Configure makes its state before any World is built");
    state->Join();
    const auto* given = setup.Options<RenderWorld::RenderWorldOptions>();
    const std::string schedule = given != nullptr ? given->schedule : RenderWorld::RenderWorldOptions{}.schedule;
    Kernel::Registrar& r = setup.Registrar();
    r.InsertStage(schedule, RenderWorld::kSubmitStage, Kernel::StagePlace::Before, std::string(kBootLogoStage));
    r.Resource<BootLogoTarget>({.name = "BootLogoTarget"});
    r.Resource<BootLogoDraw>({.name = "BootLogoDraw"});
    Kernel::SystemOptions queue = At("QueueBootLogo", schedule, kBootLogoStage);
    if (!setup.ExtractFrom().empty()) {
        r.AddSystem<&BootLogoTargetFromSource>(
            At("BootLogoTargetFromSource", std::string(RenderWorld::kExtractSchedule), RenderWorld::kExtractSchedule));
    } else {
        r.AddSystem<&BootLogoTargetHere>(At("BootLogoTargetHere", schedule, kBootLogoStage));
        queue.mounts.front().after.push_back("BootLogoTargetHere");
    }
    r.AddSystem<&QueueBootLogo>(std::move(queue));
    setup.Prepare([state](Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
        world.SetResource(BootLogoTarget{});
        world.SetResource(BootLogoDraw{state, std::nullopt});
        return {};
    });
}

} // namespace GYO::Engine::BootLogo
