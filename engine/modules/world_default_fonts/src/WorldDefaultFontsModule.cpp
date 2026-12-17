#include "engine/world_default_fonts/WorldDefaultFontsModule.hpp"

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/asset/AssetId.hpp"
#include "engine/base/Assert.hpp"
#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/kernel/World.hpp"
#include "engine/text/FontData.hpp"
#include "engine/ui/UiText.hpp"

namespace GYO::Engine::WorldDefaultFonts {

namespace {

// One font of a World's list, as read when the World was first built.
struct ReadFont final {
    std::string name;
    // Its id in UiText: an added value's id (Asset::AddedAssetId), which no document's font asset id is.
    std::string id;
    Text::TextResult<Text::FontData> data;
};

using ReadList = std::vector<ReadFont>;

// Each World's list, by the World's name, read at the World's first build and kept for the Product's life (its
// buffer): a World built again (replaced) takes the fonts read then, never the bytes of the options again.
struct ReadLists final {
    std::map<std::string, std::shared_ptr<const ReadList>, std::less<>> byWorld;
};

std::shared_ptr<const ReadList> Read(const std::vector<DefaultFonts::EmbeddedFont>& fonts) {
    auto list = std::make_shared<ReadList>();
    list->reserve(fonts.size());
    for (const DefaultFonts::EmbeddedFont& font : fonts) {
        std::string name(font.name);
        std::string id = Asset::AddedAssetId("default_fonts." + name).Text();
        list->push_back(ReadFont{std::move(name), std::move(id),
                                 Text::FontData::FromBytes(std::vector<std::byte>(font.bytes.begin(), font.bytes.end()))});
    }
    return list;
}

Ui::UiFailure Unusable(const ReadFont& font, const Text::TextFailure& failure) {
    return Ui::UiFailure(Ui::UiFailureCode::FontUnusable, "fallback font '" + font.name + "' could not be added", {}, {},
                         Base::CauseDetail(failure));
}

// Adds fonts to text's fallback order, in order; the ones that cannot be added are left out and told.
DefaultFontsState AddFallbacks(const ReadList& fonts, Ui::UiText& text) {
    DefaultFontsState state;
    for (const ReadFont& font : fonts) {
        if (!font.data) {
            state.failures.push_back(Unusable(font, font.data.error()));
            continue;
        }
        if (auto added = text.AddFallbackFont(font.id, font.data.value()); !added) {
            state.failures.push_back(Unusable(font, added.error()));
        }
    }
    return state;
}

} // namespace

void WorldDefaultFontsModule::Configure(Orchestration::ProductSetup& setup) {
    setup.Buffer().Create<ReadLists>();
}

void WorldDefaultFontsModule::Build(Orchestration::WorldSetup& setup) {
    ReadLists* lists = setup.ProductBuffer().Find<ReadLists>();
    GYO_ASSERT(lists != nullptr && "world_default_fonts' Configure makes its lists before any World is built");
    std::shared_ptr<const ReadList>& list = lists->byWorld[setup.WorldName()];
    if (!list) {
        static const DefaultFontsOptions defaults{};
        const DefaultFontsOptions* given = setup.Options<DefaultFontsOptions>();
        const DefaultFontsOptions& options = given != nullptr ? *given : defaults;
        list = Read(options.fallbacks);
    }
    setup.Registrar().Resource<DefaultFontsState>({.name = "DefaultFontsState"});
    // After world_ui's prepare function (this Module depends on it, so it comes later), which puts UiText.
    setup.Prepare([fonts = list](Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
        Ui::UiText* text = world.ResourceMut<Ui::UiText>();
        GYO_ASSERT(text != nullptr && "world_ui puts UiText before world_default_fonts' prepare function");
        world.SetResource(AddFallbacks(*fonts, *text));
        return {};
    });
}

} // namespace GYO::Engine::WorldDefaultFonts
