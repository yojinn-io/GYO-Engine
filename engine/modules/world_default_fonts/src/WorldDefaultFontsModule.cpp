#include "engine/world_default_fonts/WorldDefaultFontsModule.hpp"

#include <string>
#include <utility>
#include <vector>

#include "engine/base/Assert.hpp"
#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/kernel/World.hpp"
#include "engine/text/FontData.hpp"
#include "engine/ui/UiText.hpp"

namespace GYO::Engine::WorldDefaultFonts {

namespace {

Ui::UiFailure Unusable(const DefaultFonts::EmbeddedFont& font, const Text::TextFailure& failure) {
    return Ui::UiFailure(Ui::UiFailureCode::FontUnusable,
                         "fallback font '" + std::string(font.name) + "' could not be added", {}, {},
                         Base::CauseDetail(failure));
}

// Adds fonts to text's fallback order, in order; the ones that cannot be added are left out and told.
DefaultFontsState AddFallbacks(const std::vector<DefaultFonts::EmbeddedFont>& fonts, Ui::UiText& text) {
    DefaultFontsState state;
    for (const DefaultFonts::EmbeddedFont& font : fonts) {
        auto data = Text::FontData::FromBytes(std::vector<std::byte>(font.bytes.begin(), font.bytes.end()));
        if (!data) {
            state.failures.push_back(Unusable(font, data.error()));
            continue;
        }
        if (auto added = text.AddFallbackFont(std::string(font.name), data.value()); !added) {
            state.failures.push_back(Unusable(font, added.error()));
        }
    }
    return state;
}

} // namespace

void WorldDefaultFontsModule::Build(Orchestration::WorldSetup& setup) {
    static const DefaultFontsOptions defaults{};
    const DefaultFontsOptions* given = setup.Options<DefaultFontsOptions>();
    const DefaultFontsOptions& options = given != nullptr ? *given : defaults;
    setup.Registrar().Resource<DefaultFontsState>({.name = "DefaultFontsState"});
    // After world_ui's prepare function (this Module depends on it, so it comes later), which puts UiText.
    setup.Prepare([fonts = options.fallbacks](Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
        Ui::UiText* text = world.ResourceMut<Ui::UiText>();
        GYO_ASSERT(text != nullptr && "world_ui puts UiText before world_default_fonts' prepare function");
        world.SetResource(AddFallbacks(fonts, *text));
        return {};
    });
}

} // namespace GYO::Engine::WorldDefaultFonts
