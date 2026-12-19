#include "engine/animation_model/BoneMasksLoader.hpp"

#include <string>
#include <utility>

namespace GYO::Engine::AnimationModel {

Base::Result<BoneMasksSettings, Asset::LoaderFailure<BoneMasksFileCode>> BoneMasksLoader::ParseSettings(
    const std::optional<std::string_view>) const {
    return BoneMasksSettings{};
}

Base::Result<BoneMasks, Asset::LoaderFailure<BoneMasksFileCode>> BoneMasksLoader::Load(
    const std::span<const std::byte> bytes, const BoneMasksSettings&, Asset::LoadContext& context) const {
    auto parsed = ParseBoneMasks({reinterpret_cast<const char*>(bytes.data()), bytes.size()});
    if (!parsed) {
        const BoneMasksFileFailure& failure = parsed.error();
        std::string detail = context.Id().Text() + " (" + context.Path() + ")";
        if (!failure.detail.empty()) detail += ": " + failure.detail;
        return Base::Err(Asset::LoaderFailure<BoneMasksFileCode>::Make(failure.code, failure.message, std::move(detail)));
    }
    return std::move(parsed).value();
}

} // namespace GYO::Engine::AnimationModel
