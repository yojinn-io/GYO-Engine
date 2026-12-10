#include <doctest/doctest.h>

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "engine/ui/UiAppearance.hpp"
#include "engine/world_ui/WorldUiModule.hpp"

#include "StoreSupport.hpp"
#include "UiTestSupport.hpp"
#include "UiWorldSupport.hpp"
#include "WorldAssetSupport.hpp"

// The appearance documents do not write (docs/architecture/target/v2/ui.zh-Hant.md, section 4.8; Design Invariant
// UI-11): the engine's file writes every field and is what documents were drawn with before it was data; an author's
// file replaces the fields it writes; an author's file that is wrong is told, not replaced by the engine's; until it is
// read no root is drawn; UiAppearance changed at run time draws from the next frame. Tags "[ui-appearance...]" are the
// mutants' expectations.
namespace GYO::Test::Ui {
using namespace GYO::Engine::Ui;
using UiSupport::UiWorld;
namespace {

// An image and a text with no colour written, a text field with a placeholder and no placeholder colour.
constexpr std::string_view kDocument = R"json({
  "schema": "gyo.ui",
  "version": 2,
  "design_canvas": { "size": [100, 100], "scale_mode": "fit" },
  "fonts": { "ui": "test.font" },
  "default_font": "ui",
  "colors": { "background": "#000000FF", "gray": "#808080FF", "normal": "#202020FF" },
  "actions": [ { "id": "submit", "payload": "string" } ],
  "bindings": [ { "id": "address", "type": "string", "preview": "" } ],
  "canvases": [
    {
      "id": "main",
      "backdrop_color": "background",
      "focus_order": [],
      "children": [
        { "type": "image", "id": "picture", "texture_asset": "tex" },
        { "type": "text", "id": "title", "text": { "literal": "AB" } },
        {
          "type": "text_field", "id": "field", "text_color": { "color": "gray" }, "action": "submit",
          "background": { "normal": "normal" }, "binding": "address", "max_length": 8, "placeholder": "ab"
        }
      ]
    }
  ]
})json";

const UiBindingTable kBindings{{"address", std::string()}};
constexpr UiColor kWhite{1.0F, 1.0F, 1.0F, 1.0F};
constexpr std::string_view kAuthor = "game.ui.appearance";

// Each field of the data contract as an engine's file writes it (the values the code had before they were data).
struct FieldText final {
    std::string_view section;
    std::string_view key;
    std::string_view value;
};
constexpr std::array<FieldText, 15> kFields{{
    {"text_field", "caret_width", "0.08"},
    {"text_field", "composition_underline", "0.06"},
    {"text_field", "selection_alpha", "0.35"},
    {"text_field", "inset", "0.04"},
    {"text_field", "placeholder_alpha", "0.6"},
    {"text", "color", "\"#FFFFFF\""},
    {"text", "ellipsis", "\"\\u2026\""},
    {"text", "ellipsis_fallback", "\"...\""},
    {"image", "tint", "\"#FFFFFF\""},
    {"slider", "label", "[0.04, 0.08, 0.92, 0.48]"},
    {"slider", "track", "[0.04, 0.72, 0.92, 0.10]"},
    {"slider", "track_min_height", "2"},
    {"slider", "thumb_width", "0.14"},
    {"slider", "thumb_min_width", "6"},
    {"slider", "thumb_height", "3"},
}};

// A "gyo.ui_appearance" file with every field of kFields but the one at skip (none: every one).
std::string FileWithout(const std::optional<std::size_t> skip) {
    std::string json = R"({"schema": "gyo.ui_appearance", "version": 1)";
    for (std::size_t index = 0; index < kFields.size(); ++index) {
        const bool opens = index == 0 || kFields[index - 1].section != kFields[index].section;
        const bool closes = index + 1 == kFields.size() || kFields[index + 1].section != kFields[index].section;
        if (opens) json += ", \"" + std::string(kFields[index].section) + "\": {";
        if (skip != index) {
            if (json.back() != '{') json += ", ";
            json += "\"" + std::string(kFields[index].key) + "\": " + std::string(kFields[index].value);
        }
        if (closes) json += "}";
    }
    return json + "}";
}

// An author's file writing what members holds.
std::string AuthorFile(std::string_view members) {
    return R"({"schema": "gyo.ui_appearance", "version": 1, )" + std::string(members) + "}";
}

bool SameRect(const GYO::Engine::Math::Rect a, const GYO::Engine::Math::Rect b) {
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}

// Every field of a equals b's.
bool Same(const UiAppearance& a, const UiAppearance& b) {
    return a.textField.caretWidth == b.textField.caretWidth &&
           a.textField.compositionUnderline == b.textField.compositionUnderline &&
           a.textField.selectionAlpha == b.textField.selectionAlpha && a.textField.inset == b.textField.inset &&
           a.textField.placeholderAlpha == b.textField.placeholderAlpha && a.text.color == b.text.color &&
           a.text.ellipsis == b.text.ellipsis && a.text.ellipsisFallback == b.text.ellipsisFallback &&
           a.image.tint == b.image.tint && SameRect(a.slider.label, b.slider.label) &&
           SameRect(a.slider.track, b.slider.track) && a.slider.trackMinHeight == b.slider.trackMinHeight &&
           a.slider.thumbWidth == b.slider.thumbWidth && a.slider.thumbMinWidth == b.slider.thumbMinWidth &&
           a.slider.thumbHeight == b.slider.thumbHeight;
}

UiWorld World(const UiSupport::UiWorldAppearance* appearance = nullptr) {
    return UiWorld(UiSupport::Parse(kDocument), "main", {100.0F, 100.0F}, UiSupport::TextWithFont(), appearance);
}

const UiAppearance& AppearanceOf(UiWorld& ui) { return *ui.World().Resource<UiAppearance>(); }
const GYO::Engine::WorldUi::UiAppearanceState& StateOf(UiWorld& ui) {
    return *ui.World().Resource<GYO::Engine::WorldUi::UiAppearanceState>();
}

// One frame with kBindings (what it drew is read from the root's state).
void Frame(UiWorld& ui) { (void)ui.Compose(kBindings); }

// How many glyphs of the frame are drawn in color.
std::size_t GlyphsIn(const UiFrame& frame, const UiColor color) {
    std::size_t count = 0;
    for (const UiGlyphDraw& glyph : UiSupport::All<UiGlyphDraw>(frame.drawList)) count += glyph.color == color ? 1 : 0;
    return count;
}

// A World whose author's appearance file (kAuthor) holds bytes (none: the catalog does not have it).
struct AuthorWorld final {
    explicit AuthorWorld(const std::string& name, const std::optional<std::string>& bytes)
        : content(name), executor(AssetTest::ControlledExecutor::Mode::Hold) {
        if (bytes) content.Add(std::string(kAuthor), "ui_appearance", "ui/appearance.json", *bytes);
        content.Write();
        appearance.asset = std::string(kAuthor);
        appearance.content.contentRoot = content.Root();
        appearance.content.executor = &executor;
    }
    // Frames until the author's file is read or failed, at most four.
    void Load(UiWorld& ui) {
        for (int i = 0; i < 4 && !StateOf(ui).ready && !StateOf(ui).failure; ++i) {
            executor.RunAll();
            Frame(ui);
        }
    }
    WorldAssetTest::Content content;
    AssetTest::ControlledExecutor executor;
    UiSupport::UiWorldAppearance appearance;
};

} // namespace

TEST_CASE("ui_appearance: the engine's file writes every field, with the values documents were drawn with") {
    // The engine's own file, read as the engine's (every field must be there).
    auto engine = ReadUiAppearance(UiSupport::ReadFile(GYO_UI_TEST_APPEARANCE), "engine", nullptr);
    REQUIRE_MESSAGE(engine, "[ui-appearance-engine-complete] " << (engine ? std::string() : engine.error().jsonPointer));
    const UiAppearance& values = engine.value();
    CHECK(values.textField.caretWidth == 0.08F);
    CHECK(values.textField.compositionUnderline == 0.06F);
    CHECK(values.textField.selectionAlpha == 0.35F);
    CHECK(values.textField.inset == 0.04F);
    CHECK(values.textField.placeholderAlpha == 0.6F);
    CHECK(values.text.color == kWhite);
    CHECK(values.text.ellipsis == "\xE2\x80\xA6");
    CHECK(values.text.ellipsisFallback == "...");
    CHECK(values.image.tint == kWhite);
    CHECK(SameRect(values.slider.label, {0.04F, 0.08F, 0.92F, 0.48F}));
    CHECK(SameRect(values.slider.track, {0.04F, 0.72F, 0.92F, 0.10F}));
    CHECK(values.slider.trackMinHeight == 2.0F);
    CHECK(values.slider.thumbWidth == 0.14F);
    CHECK(values.slider.thumbMinWidth == 6.0F);
    CHECK(values.slider.thumbHeight == 3.0F);

    // Without an author's file the World draws with the engine's from the first frame.
    UiWorld ui = World();
    CHECK_MESSAGE(Same(AppearanceOf(ui), values), "[ui-appearance-engine-world]");
    CHECK(StateOf(ui).ready);
    CHECK(ui.State().shown);

    // Read as the engine's, a file without any one field is refused at that field.
    REQUIRE(ReadUiAppearance(FileWithout(std::nullopt), "full", nullptr));
    for (std::size_t index = 0; index < kFields.size(); ++index) {
        const std::string pointer = "/" + std::string(kFields[index].section) + "/" + std::string(kFields[index].key);
        auto read = ReadUiAppearance(FileWithout(index), "partial", nullptr);
        REQUIRE_MESSAGE(!read, "[ui-appearance-engine-missing] " << pointer);
        CHECK_MESSAGE(read.error().jsonPointer == pointer, "[ui-appearance-engine-missing] " << read.error().jsonPointer);
        CHECK(read.error().source == "partial");
    }
}

TEST_CASE("ui_appearance: an author's file replaces the fields it writes and keeps the engine's for the rest") {
    UiWorld plain = World();
    const UiAppearance engine = AppearanceOf(plain);
    auto read = ReadUiAppearance(AuthorFile(R"("text_field": {"caret_width": 0.2})"), "author", &engine);
    REQUIRE(read);
    CHECK_MESSAGE(read.value().textField.caretWidth == 0.2F, "[ui-appearance-override]");
    UiAppearance expected = engine;
    expected.textField.caretWidth = 0.2F;
    CHECK_MESSAGE(Same(read.value(), expected), "[ui-appearance-override-rest]");

    // Through the World: the author's file loaded (asset type ui_appearance) and read over the engine's.
    AuthorWorld author("ui-appearance-author", AuthorFile(R"("text": {"color": "#FF0000"})"));
    UiWorld ui = World(&author.appearance);
    author.Load(ui);
    REQUIRE_MESSAGE(StateOf(ui).ready, "[ui-appearance-author-world]");
    CHECK_FALSE(StateOf(ui).failure.has_value());
    expected = engine;
    expected.text.color = UiColor{1.0F, 0.0F, 0.0F, 1.0F};
    CHECK_MESSAGE(Same(AppearanceOf(ui), expected), "[ui-appearance-author-world]");
    auto frame = ui.Compose(kBindings);
    REQUIRE(frame);
    CHECK_MESSAGE(GlyphsIn(frame.value(), expected.text.color) == 2, "[ui-appearance-author-world] the title is red");
}

TEST_CASE("ui_appearance: an author's file that is wrong is refused at the field, not replaced by the engine's") {
    UiWorld plain = World();
    const UiAppearance engine = AppearanceOf(plain);
    struct Wrong final {
        std::string_view members;
        std::string_view pointer;
    };
    const std::array<Wrong, 9> wrongs{{
        {R"("button": {"caret_width": 0.1})", "/button"},
        {R"("text_field": {"caret": 0.1})", "/text_field/caret"},
        {R"("text_field": {"caret_width": "wide"})", "/text_field/caret_width"},
        {R"("text_field": {"caret_width": -0.1})", "/text_field/caret_width"},
        {R"("text_field": {"selection_alpha": 1.5})", "/text_field/selection_alpha"},
        {R"("text": {"color": 1})", "/text/color"},
        {R"("text": {"ellipsis": 1})", "/text/ellipsis"},
        {R"("slider": {"track": [0.1, 0.2, 0.3]})", "/slider/track"},
        {R"("slider": {"label": [0.1, 0.2, 0.3, 2]})", "/slider/label/3"},
    }};
    for (const Wrong& wrong : wrongs) {
        auto read = ReadUiAppearance(AuthorFile(wrong.members), "author.json", &engine);
        REQUIRE_MESSAGE(!read, "[ui-appearance-error] " << wrong.members);
        CHECK_MESSAGE(read.error().jsonPointer == wrong.pointer, "[ui-appearance-error] " << read.error().jsonPointer);
        CHECK(read.error().source == "author.json");
    }
    CHECK(ReadUiAppearance(R"({"schema": "gyo.ui", "version": 1})", "author.json", &engine).error().code ==
          UiFailureCode::UnsupportedSchema);
    CHECK(ReadUiAppearance(R"({"schema": "gyo.ui_appearance", "version": 2})", "author.json", &engine).error().code ==
          UiFailureCode::UnsupportedVersion);

    // Through the World: the load fails naming the asset and the field; no root is drawn (not the engine's look).
    AuthorWorld author("ui-appearance-wrong", AuthorFile(R"("text_field": {"selection_alpha": 1.5})"));
    UiWorld ui = World(&author.appearance);
    author.Load(ui);
    REQUIRE_MESSAGE(StateOf(ui).failure.has_value(), "[ui-appearance-error-world]");
    const std::string detail = StateOf(ui).failure->detail;
    CHECK_MESSAGE(detail.find(std::string(kAuthor)) != std::string::npos, "[ui-appearance-error-world] " << detail);
    CHECK_MESSAGE(detail.find("/text_field/selection_alpha") != std::string::npos, "[ui-appearance-error-world] " << detail);
    CHECK_FALSE(StateOf(ui).ready);
    Frame(ui);
    CHECK_MESSAGE(!ui.State().shown, "[ui-appearance-no-fallback]");
    CHECK_MESSAGE(ui.State().drawList.commands.empty(), "[ui-appearance-no-fallback]");

    // A file the catalog does not have: the same.
    AuthorWorld missing("ui-appearance-missing", std::nullopt);
    UiWorld none = World(&missing.appearance);
    missing.Load(none);
    CHECK_MESSAGE(StateOf(none).failure.has_value(), "[ui-appearance-error-world] not in the catalog");
    CHECK(!none.State().shown);
}

TEST_CASE("ui_appearance: no root is drawn until the author's file is read") {
    AuthorWorld author("ui-appearance-pending", AuthorFile(R"("image": {"tint": "#00FF00"})"));
    UiWorld ui = World(&author.appearance);
    // The file is not loaded yet (the executor holds its job).
    Frame(ui);
    CHECK_FALSE(StateOf(ui).ready);
    CHECK_MESSAGE(!ui.State().shown, "[ui-appearance-pending]");
    CHECK_MESSAGE(ui.State().drawList.commands.empty(), "[ui-appearance-pending]");
    author.Load(ui);
    REQUIRE(StateOf(ui).ready);
    Frame(ui);
    CHECK_MESSAGE(ui.State().shown, "[ui-appearance-pending] drawn once read");
    const std::vector<UiImageDraw> images = UiSupport::All<UiImageDraw>(ui.State().drawList);
    REQUIRE(images.size() == 1);
    CHECK((images[0].tint == UiColor{0.0F, 1.0F, 0.0F, 1.0F}));
}

TEST_CASE("ui_appearance: UiAppearance changed at run time draws from the next frame") {
    UiWorld ui = World();
    auto before = ui.Compose(kBindings);
    REQUIRE(before);
    CHECK(GlyphsIn(before.value(), kWhite) == 2);
    UiAppearance& appearance = *ui.World().ResourceMut<UiAppearance>();
    const UiColor blue{0.0F, 0.0F, 1.0F, 1.0F};
    const UiColor green{0.0F, 1.0F, 0.0F, 1.0F};
    appearance.text.color = blue;
    appearance.image.tint = green;
    appearance.textField.placeholderAlpha = 0.25F;
    auto after = ui.Compose(kBindings);
    REQUIRE(after);
    CHECK_MESSAGE(GlyphsIn(after.value(), blue) == 2, "[ui-appearance-runtime] the title's colour");
    const std::vector<UiImageDraw> images = UiSupport::All<UiImageDraw>(after.value().drawList);
    REQUIRE(images.size() == 1);
    CHECK_MESSAGE(images[0].tint == green, "[ui-appearance-runtime] the image's tint");
    UiColor placeholder{};
    REQUIRE(UiSupport::Parse(kDocument)->colors.count("gray") == 1);
    placeholder = UiSupport::Parse(kDocument)->colors.at("gray");
    placeholder.alpha *= 0.25F;
    CHECK_MESSAGE(GlyphsIn(after.value(), placeholder) == 2, "[ui-appearance-runtime] the placeholder's alpha");
}

} // namespace GYO::Test::Ui
