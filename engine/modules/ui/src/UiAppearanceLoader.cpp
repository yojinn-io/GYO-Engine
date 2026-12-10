#include "engine/ui/UiAppearanceLoader.hpp"

#include <string>
#include <utility>

#include "engine/ui/UiAppearance.hpp"

namespace GYO::Engine::Ui {

Base::Result<UiAppearanceSettings, Asset::LoaderFailure<UiFailureCode>> UiAppearanceLoader::ParseSettings(
    const std::optional<std::string_view>) const {
    return UiAppearanceSettings{};
}

Base::Result<UiAppearanceAsset, Asset::LoaderFailure<UiFailureCode>> UiAppearanceLoader::Load(
    const std::span<const std::byte> bytes, const UiAppearanceSettings&, Asset::LoadContext& context) const {
    const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    // An author's file: checked over any base (which fields it writes, not what they replace).
    const UiAppearance any{};
    if (auto read = ReadUiAppearance(text, context.Id().Text(), &any); !read) {
        const UiFailure& failure = read.error();
        std::string detail = context.Id().Text() + " (" + context.Path() + ")";
        if (!failure.jsonPointer.empty()) detail += " at " + failure.jsonPointer;
        return Base::Err(Asset::LoaderFailure<UiFailureCode>::Make(failure.code, failure.message, std::move(detail)));
    }
    return UiAppearanceAsset{std::string(text), context.Id().Text()};
}

} // namespace GYO::Engine::Ui
