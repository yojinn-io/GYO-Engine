// Tests of default_fonts and world_default_fonts (docs/architecture/target/v2/default-fonts.zh-Hant.md): the engine's
// fonts inside the program, and the World that carries world_default_fonts laying out what its document's font lacks
// with them. The Product's units come from the real register (gyo_product_units: config/modules.csv). Tags
// "[df-...]" are the mutants' expectations (default_fonts_mutations.json).
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/asset/AssetId.hpp"
#include "engine/default_fonts/DefaultFonts.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/text/FontData.hpp"
#include "engine/text/TextLayout.hpp"
#include "engine/ui/UiText.hpp"
#include "engine/ui/UiTypes.hpp"
#include "engine/world_default_fonts/WorldDefaultFontsModule.hpp"

namespace {

namespace DF = GYO::Engine::DefaultFonts;
namespace WDF = GYO::Engine::WorldDefaultFonts;
namespace O = GYO::Engine::Orchestration;
namespace Text = GYO::Engine::Text;
namespace Ui = GYO::Engine::Ui;

// BIZ UDPGothic has 確認ボタン and none of 說啟內戶她 (Big5 characters it lacks); Noto Sans CJK TC has them all.
constexpr std::string_view kText = "確認ボタン說啟內戶她";
constexpr std::size_t kCharacters = 10;
constexpr std::size_t kFirstNotInBiz = 5;

constexpr std::size_t kBizBytes = 4'515'260;
constexpr std::size_t kNotoBytes = 5'683'368;

std::vector<std::byte> ReadBytes(const char* path) {
    std::ifstream file(path, std::ios::binary);
    REQUIRE_MESSAGE(file.good(), path);
    const std::vector<char> chars{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    std::vector<std::byte> bytes(chars.size());
    for (std::size_t i = 0; i < chars.size(); ++i) bytes[i] = static_cast<std::byte>(chars[i]);
    return bytes;
}

// A Product whose one World carries world_ui and, when withFonts, world_default_fonts (options when given).
std::unique_ptr<O::Product> Make(const bool withFonts, const WDF::DefaultFontsOptions* options = nullptr) {
    O::ProductDescription description;
    description.name = "default_fonts";
    O::WorldDescription game;
    game.name = "Game";
    game.units = {"entity_ids", "world_asset", "transform", "camera", "input", "window", "world_picking", "world_ui"};
    if (withFonts) game.units.push_back("world_default_fonts");
    if (options != nullptr) game.options.Set(*options);
    description.worlds.push_back(std::move(game));
    auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
    REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
    return std::move(*built);
}

GYO::Kernel::World& GameOf(O::Product& product) { return product.World("Game").GetWorld(); }

// The World's UiText with the Latin test font (ASCII only) added as a document's font would be, and kText laid out
// in it.
struct Laid final {
    const Text::TextLayout* layout = nullptr;
    // How many glyphs are the Latin font's .notdef.
    std::size_t notdef = 0;
};

Laid LayOut(GYO::Kernel::World& world) {
    Ui::UiText* text = world.ResourceMut<Ui::UiText>();
    REQUIRE(text != nullptr);
    auto latin = Text::FontData::FromBytes(ReadBytes(GYO_DEFAULT_FONTS_TEST_LATIN_FONT));
    REQUIRE(static_cast<bool>(latin));
    REQUIRE(static_cast<bool>(text->AddFont("document.latin", latin.value())));
    Laid laid;
    laid.layout = text->Layout("document.latin", 16.0F, kText);
    REQUIRE(laid.layout != nullptr);
    REQUIRE(laid.layout->glyphs.size() == kCharacters);
    for (const Text::PositionedGlyph& glyph : laid.layout->glyphs) {
        if (glyph.glyph == 0) ++laid.notdef;
    }
    return laid;
}

// The id world_default_fonts adds a font of its list under: an added value's id (Asset::AddedAssetId), which no
// document's asset id is.
std::string FallbackId(const std::string_view name) {
    return GYO::Engine::Asset::AddedAssetId("default_fonts." + std::string(name)).Text();
}

// The FontId UiText gave the font world_default_fonts added under name: the font of a layout in it.
Text::FontId FontOf(GYO::Kernel::World& world, const std::string_view name) {
    const Text::TextLayout* layout = world.ResourceMut<Ui::UiText>()->Layout(FallbackId(name), 16.0F, "確");
    REQUIRE(layout != nullptr);
    REQUIRE(!layout->glyphs.empty());
    return layout->glyphs.front().font;
}

} // namespace

TEST_CASE("default_fonts: two fonts, BIZ UDPGothic then Noto Sans CJK TC, each a font the text Module reads") {
    const std::span<const DF::EmbeddedFont> fonts = DF::Fonts();
    REQUIRE(fonts.size() == 2);
    CHECK_MESSAGE((fonts[0].name == "BIZUDPGothic-Regular" && fonts[0].bytes.size() == kBizBytes &&
                   fonts[1].name == "NotoSansTC-Regular" && fonts[1].bytes.size() == kNotoBytes),
                  "[df-fonts-order] [0] BIZ UDPGothic (" << fonts[0].bytes.size() << " bytes), [1] Noto Sans TC ("
                                                         << fonts[1].bytes.size() << " bytes)");
    for (const DF::EmbeddedFont& font : fonts) {
        auto data = Text::FontData::FromBytes(std::vector<std::byte>(font.bytes.begin(), font.bytes.end()));
        CHECK_MESSAGE(static_cast<bool>(data), "[df-fonts-valid] " << font.name << " is a font the text Module reads");
    }
    // Noto Sans CJK TC is the OpenType CFF file as distributed ("OTTO"), not converted.
    CHECK(fonts[1].bytes.size() > 4);
    CHECK(std::string_view(reinterpret_cast<const char*>(fonts[1].bytes.data()), 4) == "OTTO");
}

TEST_CASE("default_fonts: the register carries world_default_fonts with world_ui") {
    const O::RegisteredUnits units = O::MakeRegisteredUnits();
    bool carried = false;
    for (const auto& entry : units.modules) carried = carried || entry.row == "world_default_fonts";
    CHECK_MESSAGE(carried, "[df-follow] world_default_fonts follows world_ui (config/modules.csv default=follow)");
}

TEST_CASE("default_fonts: a World with world_default_fonts lays out what its document's font lacks") {
    auto without = Make(false);
    const Laid bare = LayOut(GameOf(*without));
    CHECK_MESSAGE(bare.notdef == kCharacters, "[df-world-fallback] without the Module every character is .notdef: "
                                                  << bare.notdef);

    auto with = Make(true);
    GYO::Kernel::World& world = GameOf(*with);
    const Laid laid = LayOut(world);
    CHECK_MESSAGE(laid.notdef == 0, "[df-world-fallback] with the Module no character of 確認ボタン說啟內戶她 is "
                                    ".notdef: " << laid.notdef);
    const WDF::DefaultFontsState* state = world.Resource<WDF::DefaultFontsState>();
    REQUIRE(state != nullptr);
    CHECK_MESSAGE(state->failures.empty(), "[df-world-state] every engine font is added");
    // In the engine's order: 確 from BIZ UDPGothic, 說 (which it lacks) from Noto Sans CJK TC.
    const Text::FontId biz = FontOf(world, "BIZUDPGothic-Regular");
    const Text::FontId noto = FontOf(world, "NotoSansTC-Regular");
    CHECK(biz != noto);
    CHECK_MESSAGE((laid.layout->glyphs[0].font == biz && laid.layout->glyphs[kFirstNotInBiz].font == noto),
                  "[df-world-order] 確 from BIZ UDPGothic, 說 from Noto Sans CJK TC");
}

TEST_CASE("default_fonts: DefaultFontsOptions gives the list") {
    SUBCASE("Noto Sans CJK TC alone") {
        WDF::DefaultFontsOptions options;
        options.fallbacks = {DF::Fonts()[1]};
        auto product = Make(true, &options);
        GYO::Kernel::World& world = GameOf(*product);
        const Laid laid = LayOut(world);
        const Text::FontId noto = FontOf(world, "NotoSansTC-Regular");
        CHECK_MESSAGE((!world.ResourceMut<Ui::UiText>()->HasFont(FallbackId("BIZUDPGothic-Regular")) && laid.notdef == 0 &&
                       laid.layout->glyphs[0].font == noto),
                      "[df-world-options] only the options' font: 確 from Noto Sans CJK TC, no BIZ UDPGothic");
    }
    SUBCASE("none") {
        WDF::DefaultFontsOptions options;
        options.fallbacks.clear();
        auto product = Make(true, &options);
        const Laid laid = LayOut(GameOf(*product));
        CHECK_MESSAGE(laid.notdef == kCharacters, "[df-world-options] an empty list adds none: " << laid.notdef);
    }
}

TEST_CASE("default_fonts: a font of the list that cannot be added is told, and the others are added") {
    static const std::string kNotAFont = "not a font";
    WDF::DefaultFontsOptions options;
    options.fallbacks = {
        DF::EmbeddedFont{"broken", std::as_bytes(std::span<const char>(kNotAFont.data(), kNotAFont.size()))},
        DF::Fonts()[1]};
    auto product = Make(true, &options);
    GYO::Kernel::World& world = GameOf(*product);
    const WDF::DefaultFontsState* state = world.Resource<WDF::DefaultFontsState>();
    REQUIRE(state != nullptr);
    REQUIRE_MESSAGE(state->failures.size() == 1, "[df-world-failure] the font that is not one is told");
    const Ui::UiFailure& failure = state->failures.front();
    CHECK_MESSAGE((failure.code == Ui::UiFailureCode::FontUnusable &&
                   failure.message.find("'broken'") != std::string::npos && !failure.detail.empty()),
                  "[df-world-failure] FontUnusable naming the font, the text Module's failure in detail: "
                      << failure.message << " / " << failure.detail);
    CHECK_MESSAGE(LayOut(world).notdef == 0, "[df-world-failure-goes-on] the font after it is added all the same");
}

TEST_CASE("default_fonts: the author's bytes are read when the Product is built, and a World replaced keeps the fonts") {
    // The author's copy of Noto Sans CJK TC, overwritten once the Product is built: what the World replaced gets is
    // what was read then, not the bytes the options still point at.
    const std::span<const std::byte> noto = DF::Fonts()[1].bytes;
    std::vector<std::byte> bytes(noto.begin(), noto.end());
    WDF::DefaultFontsOptions options;
    options.fallbacks = {DF::EmbeddedFont{"author-noto", bytes}};
    auto product = Make(true, &options);
    REQUIRE(LayOut(GameOf(*product)).notdef == 0);
    std::fill(bytes.begin(), bytes.end(), std::byte{0});

    auto replaced = product->ReplaceWorld("Game", {});
    REQUIRE_MESSAGE(static_cast<bool>(replaced), (replaced ? std::string() : replaced.error().message));
    GYO::Kernel::World& world = GameOf(*product);
    const WDF::DefaultFontsState* state = world.Resource<WDF::DefaultFontsState>();
    REQUIRE(state != nullptr);
    CHECK_MESSAGE(state->failures.empty(), "[df-world-replace] the World replaced adds the font read at the build: "
                                               << (state->failures.empty() ? std::string() : state->failures.front().detail));
    CHECK_MESSAGE(LayOut(world).notdef == 0, "[df-world-replace] no character is .notdef in the World replaced");
}

TEST_CASE("default_fonts: a document's font under a fallback's name is the document's") {
    // A document's font asset id that is a font's name of the list: the id is the author's, the engine's font is
    // still a fallback. "A說": A is the Latin font's; 說 only Noto Sans CJK TC's.
    auto product = Make(true);
    GYO::Kernel::World& world = GameOf(*product);
    Ui::UiText* text = world.ResourceMut<Ui::UiText>();
    REQUIRE(text != nullptr);
    auto latin = Text::FontData::FromBytes(ReadBytes(GYO_DEFAULT_FONTS_TEST_LATIN_FONT));
    REQUIRE(static_cast<bool>(latin));
    REQUIRE(static_cast<bool>(text->AddFont("NotoSansTC-Regular", latin.value())));
    const Text::TextLayout* layout = text->Layout("NotoSansTC-Regular", 16.0F, "A說");
    REQUIRE(layout != nullptr);
    REQUIRE(layout->glyphs.size() == 2);
    CHECK_MESSAGE((layout->glyphs[0].glyph != 0 && layout->glyphs[0].font != layout->glyphs[1].font &&
                   layout->glyphs[1].glyph != 0),
                  "[df-world-id] A from the document's font under NotoSansTC-Regular, 說 from the engine's fallback");
}
