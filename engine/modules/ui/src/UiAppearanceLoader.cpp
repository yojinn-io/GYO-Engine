#include "engine/ui/UiAppearanceLoader.hpp"

#include <string>
#include <utility>

namespace GYO::Engine::Ui {

Base::Result<UiAppearanceSettings, Asset::LoaderFailure<UiFailureCode>> UiAppearanceLoader::ParseSettings(
    const std::optional<std::string_view>) const {
    return UiAppearanceSettings{};
}

Base::Result<UiAppearancePatch, Asset::LoaderFailure<UiFailureCode>> UiAppearanceLoader::Load(
    const std::span<const std::byte> bytes, const UiAppearanceSettings&, Asset::LoadContext& context) const {
    const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    auto parsed = ParseUiAppearance(text, context.Id().Text());
    if (!parsed) {
        const UiFailure& failure = parsed.error();
        std::string detail = context.Id().Text() + " (" + context.Path() + ")";
        if (!failure.jsonPointer.empty()) detail += " at " + failure.jsonPointer;
        if (!failure.detail.empty()) detail += ": " + failure.detail;
        return Base::Err(Asset::LoaderFailure<UiFailureCode>::Make(failure.code, failure.message, std::move(detail)));
    }
    return std::move(parsed).value();
}

} // namespace GYO::Engine::Ui
