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
#include "EngineLogoPng.hpp"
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

namespace {

struct BootLogoTargetHereSystem final {
    static constexpr std::string_view kName = "BootLogoTargetHere";
};

using Kernel::SystemResult;

// The main target's size as the World that has the window knows it (camera's target 0); nullopt until it is known.
struct BootLogoTarget final {
    static constexpr bool kInSummary = false;
    std::optional<Detail::TargetPixels> pixels;
};

// This World's part: the Product's logo state and the picture's texture in this World's RenderTextures.
struct BootLogoDraw final {
    static constexpr bool kInSummary = false;
    Detail::BootLogoState* state = nullptr;
    std::optional<Render::TextureId> texture;
};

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
    // No picture (the author's could not be read): the background alone.
    const Image::ImageData* picture = state.Picture().get();
    if (picture != nullptr && !draw.Read().texture) {
        draw->texture = textures->Create(Render::TextureDesc{picture->Width(), picture->Height(), Render::TextureFilter::Linear},
                                         std::vector<std::uint8_t>(picture->Pixels().begin(), picture->Pixels().end()));
    }
    const std::optional<Detail::TargetPixels>& pixels = target->pixels;
    std::optional<Detail::PicturePlace> place;
    if (picture != nullptr && pixels) {
        if (const auto rect = Detail::PictureRect(pixels->width, pixels->height, picture->Width(), picture->Height(), kHeightOfShortSide)) {
            place = Detail::PicturePlace{*draw.Read().texture, *rect};
        }
    }
    commands->passes.push_back(Detail::LogoPass(state.Background(), opacity, pixels, place));
    return {};
}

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

// The engine's logo, inside the program: it decodes (when it does not, the program is wrong, not the author's picture).
Image::ImageData EngineLogo() {
    auto image = Decode(Detail::EngineLogoPng(), kEngineLogoName, "the engine's boot logo");
    GYO_ASSERT(image && "the engine's boot logo, built into the program, decodes");
    return std::move(*image);
}

// The author's PNG under the content root.
Base::Result<Image::ImageData, PictureFailure> ReadAuthorPicture(const Orchestration::ProductSetup& setup,
                                                                 const BootLogoOptions& options) {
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
    std::optional<PictureFailure> failure;
    if (options.enabled && options.image.empty()) {
        picture = std::make_shared<const Image::ImageData>(EngineLogo());
    } else if (options.enabled) {
        auto read = ReadAuthorPicture(setup, options);
        if (read) {
            picture = std::make_shared<const Image::ImageData>(std::move(*read));
        } else {
            failure.emplace(std::move(read).error());
        }
    }
    setup.Buffer().Create<BootLogoPicture>(std::move(failure));
    setup.Buffer().Create<Detail::BootLogoState>(options.enabled, std::move(picture), options.background, options.seconds,
                                                 setup.Generation());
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
        r.AddSystem<&BootLogoTargetHere>(At(std::string(BootLogoTargetHereSystem::kName), schedule, kBootLogoStage));
        queue.mounts.front().after.push_back(BootLogoTargetHereSystem{});
    }
    r.AddSystem<&QueueBootLogo>(std::move(queue));
    setup.Prepare([state](Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
        world.SetResource(BootLogoTarget{});
        world.SetResource(BootLogoDraw{state, std::nullopt});
        return {};
    });
}

} // namespace GYO::Engine::BootLogo
