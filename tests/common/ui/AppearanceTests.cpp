#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <deque>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "engine/os/FileWatch.hpp"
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
constexpr std::string_view kAuthorPath = "ui/appearance.json";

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
        if (bytes) content.Add(std::string(kAuthor), "ui_appearance", std::string(kAuthorPath), *bytes);
        content.Write();
        appearance.asset = std::string(kAuthor);
        appearance.content.contentRoot = content.Root();
        appearance.content.executor = &executor;
        // The file's changes come from the test (Changed), not from the OS.
        appearance.content.watch.enabled = true;
        appearance.content.watch.source = [changes = changes] {
            const std::lock_guard guard(changes->mutex);
            GYO::Engine::OS::FileWatchDrain drain;
            if (changes->paths.empty()) return drain;
            drain.changes.push_back({changes->paths.front(), GYO::Engine::OS::FileChangeKind::Changed});
            changes->paths.pop_front();
            return drain;
        };
    }
    // The author's file rewritten with bytes (none: removed), told as changed. Each rewrite's modification time is
    // later than any before: a coarse file system clock would otherwise leave a same-size rewrite looking unchanged to
    // the store's stamp.
    void Change(const std::optional<std::string>& bytes) {
        const std::filesystem::path path = std::filesystem::path(content.Root()) / kAuthorPath;
        if (bytes) {
            std::ofstream(path, std::ios::binary | std::ios::trunc) << *bytes;
            std::filesystem::last_write_time(path, std::filesystem::last_write_time(path) + advance);
            advance += std::chrono::seconds{10};
        } else {
            std::filesystem::remove(path);
        }
        const std::lock_guard guard(changes->mutex);
        changes->paths.emplace_back(kAuthorPath);
    }
    // Frames until done(), at most eight; whether it is.
    template <class Done>
    bool Until(UiWorld& ui, Done done) {
        for (int i = 0; i < 8 && !done(); ++i) {
            executor.RunAll();
            Frame(ui);
        }
        return done();
    }
    // Frames until the author's file is read or failed, at most four.
    void Load(UiWorld& ui) {
        for (int i = 0; i < 4 && !StateOf(ui).Usable() && !StateOf(ui).failure; ++i) {
            executor.RunAll();
            Frame(ui);
        }
    }
    struct Changes final {
        std::mutex mutex;
        std::deque<std::string> paths;
    };
    WorldAssetTest::Content content;
    AssetTest::ControlledExecutor executor;
    std::shared_ptr<Changes> changes = std::make_shared<Changes>();
    UiSupport::UiWorldAppearance appearance;
    // How far the next rewrite's modification time is moved on.
    std::chrono::seconds advance{10};
};

// json read as the engine's file (every field must be there).
UiResult<UiAppearance> ReadEngine(const std::string_view json, const std::string_view source) {
    auto patch = ParseUiAppearance(json, source);
    if (!patch) return GYO::Engine::Base::Err(std::move(patch).error());
    return CompleteUiAppearance(*patch);
}

// json read as an author's file over base.
UiResult<UiAppearance> ReadAuthor(const std::string_view json, const std::string_view source, const UiAppearance& base) {
    auto patch = ParseUiAppearance(json, source);
    if (!patch) return GYO::Engine::Base::Err(std::move(patch).error());
    return ApplyUiAppearance(base, *patch);
}

} // namespace

TEST_CASE("ui_appearance: the engine's file writes every field, with the values documents were drawn with") {
    // The engine's own file, read as the engine's (every field must be there).
    auto engine = ReadEngine(UiSupport::ReadFile(GYO_UI_TEST_APPEARANCE), "engine");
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
    CHECK(StateOf(ui).Usable());
    CHECK(ui.State().shown);

    // Read as the engine's, a file without any one field is refused at that field.
    REQUIRE(ReadEngine(FileWithout(std::nullopt), "full"));
    for (std::size_t index = 0; index < kFields.size(); ++index) {
        const std::string pointer = "/" + std::string(kFields[index].section) + "/" + std::string(kFields[index].key);
        auto read = ReadEngine(FileWithout(index), "partial");
        REQUIRE_MESSAGE(!read, "[ui-appearance-engine-missing] " << pointer);
        CHECK_MESSAGE(read.error().jsonPointer == pointer, "[ui-appearance-engine-missing] " << read.error().jsonPointer);
        CHECK(read.error().source == "partial");
    }
}

TEST_CASE("ui_appearance: an author's file replaces the fields it writes and keeps the engine's for the rest") {
    UiWorld plain = World();
    const UiAppearance engine = AppearanceOf(plain);
    auto read = ReadAuthor(AuthorFile(R"("text_field": {"caret_width": 0.2})"), "author", engine);
    REQUIRE(read);
    CHECK_MESSAGE(read.value().textField.caretWidth == 0.2F, "[ui-appearance-override]");
    UiAppearance expected = engine;
    expected.textField.caretWidth = 0.2F;
    CHECK_MESSAGE(Same(read.value(), expected), "[ui-appearance-override-rest]");

    // Through the World: the author's file loaded (asset type ui_appearance) and read over the engine's.
    AuthorWorld author("ui-appearance-author", AuthorFile(R"("text": {"color": "#FF0000"})"));
    UiWorld ui = World(&author.appearance);
    author.Load(ui);
    REQUIRE_MESSAGE(StateOf(ui).Usable(), "[ui-appearance-author-world]");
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
    const std::array<Wrong, 10> wrongs{{
        {R"("button": {"caret_width": 0.1})", "/button"},
        {R"("text_field": {"caret": 0.1})", "/text_field/caret"},
        {R"("text_field": {"caret_width": "wide"})", "/text_field/caret_width"},
        {R"("text_field": {"caret_width": -0.1})", "/text_field/caret_width"},
        {R"("text_field": {"selection_alpha": 1.5})", "/text_field/selection_alpha"},
        {R"("text": {"color": 1})", "/text/color"},
        {R"("text": {"ellipsis": 1})", "/text/ellipsis"},
        {R"("slider": {"track": [0.1, 0.2, 0.3]})", "/slider/track"},
        {R"("slider": {"label": [0.1, 0.2, 0.3, 2]})", "/slider/label/3"},
        {R"("text": {"ellipsis": "a\nb"})", "/text/ellipsis"},
    }};
    for (const Wrong& wrong : wrongs) {
        auto read = ReadAuthor(AuthorFile(wrong.members), "author.json", engine);
        REQUIRE_MESSAGE(!read, "[ui-appearance-error] " << wrong.members);
        CHECK_MESSAGE(read.error().jsonPointer == wrong.pointer, "[ui-appearance-error] " << read.error().jsonPointer);
        CHECK(read.error().source == "author.json");
    }
    auto notJson = ReadAuthor("{", "author.json", engine);
    REQUIRE(!notJson);
    CHECK(notJson.error().code == UiFailureCode::InvalidJson);
    CHECK_MESSAGE(!notJson.error().detail.empty(), "[ui-appearance-error-json] the parser's detail is kept");
    CHECK(ReadAuthor(R"({"schema": "gyo.ui", "version": 1})", "author.json", engine).error().code ==
          UiFailureCode::UnsupportedSchema);
    CHECK(ReadAuthor(R"({"schema": "gyo.ui_appearance", "version": 2})", "author.json", engine).error().code ==
          UiFailureCode::UnsupportedVersion);

    // Through the World: the load fails naming the asset and the field; no root is drawn (not the engine's look).
    AuthorWorld author("ui-appearance-wrong", AuthorFile(R"("text_field": {"selection_alpha": 1.5})"));
    UiWorld ui = World(&author.appearance);
    author.Load(ui);
    REQUIRE_MESSAGE(StateOf(ui).failure.has_value(), "[ui-appearance-error-world]");
    const std::string detail = StateOf(ui).failure->detail;
    CHECK_MESSAGE(detail.find(std::string(kAuthor)) != std::string::npos, "[ui-appearance-error-world] " << detail);
    CHECK_MESSAGE(detail.find("/text_field/selection_alpha") != std::string::npos, "[ui-appearance-error-world] " << detail);
    CHECK_FALSE(StateOf(ui).Usable());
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
    CHECK_FALSE(StateOf(ui).Usable());
    CHECK_MESSAGE(!ui.State().shown, "[ui-appearance-pending]");
    CHECK_MESSAGE(ui.State().drawList.commands.empty(), "[ui-appearance-pending]");
    // Nothing is laid out (the element entities are not shown) and no input is taken: a press on the text field
    // starts no edit. Where the field is comes from a World drawn with the engine's (the look moves no box).
    auto laid = ui.Laid();
    REQUIRE(laid);
    CHECK_MESSAGE(laid.value().elements.empty(), "[ui-appearance-pending-layout]");
    UiWorld plain = World();
    auto plainLayout = plain.EvaluateLayout(kBindings);
    REQUIRE(plainLayout);
    const auto field = std::find_if(plainLayout.value().elements.begin(), plainLayout.value().elements.end(),
                                    [](const UiEvaluatedElement& element) { return element.id == "field"; });
    REQUIRE(field != plainLayout.value().elements.end());
    REQUIRE(ui.Click(field->boundsPixels.x + 1.0F, field->boundsPixels.y + 1.0F, kBindings));
    CHECK_MESSAGE(ui.Editing().empty(), "[ui-appearance-pending-input]");
    author.Load(ui);
    REQUIRE(StateOf(ui).Usable());
    REQUIRE(ui.Click(field->boundsPixels.x + 1.0F, field->boundsPixels.y + 1.0F, kBindings));
    CHECK_MESSAGE(ui.Editing() == "field", "[ui-appearance-pending-input] taken once read");

    // The keys too: a button focused by default does not act on Enter until the file is read (no picking hit can
    // reach a root not laid out, so the keys are what the gate holds).
    constexpr std::string_view kFocused = R"json({
      "schema": "gyo.ui", "version": 2,
      "design_canvas": { "size": [100, 100], "scale_mode": "fit" },
      "fonts": { "ui": "test.font" }, "default_font": "ui",
      "colors": { "background": "#000000FF", "normal": "#202020FF" },
      "actions": [ { "id": "go", "payload": "none" } ], "bindings": [],
      "canvases": [ { "id": "main", "backdrop_color": "background", "focus_order": ["go"], "children": [
        { "type": "button", "id": "go", "text": { "literal": "" }, "action": "go", "background": { "normal": "normal" } }
      ] } ]
    })json";
    AuthorWorld keys("ui-appearance-pending-keys", AuthorFile(R"("image": {"tint": "#00FF00"})"));
    UiWorld focused(UiSupport::Parse(kFocused), "main", {100.0F, 100.0F}, UiSupport::TextWithFont(), &keys.appearance);
    REQUIRE(focused.Focused() == "go");
    UiInput enter;
    enter.activatePressed = true;
    auto before = focused.Update(enter, {});
    REQUIRE(before);
    CHECK_MESSAGE(before.value().empty(), "[ui-appearance-pending-input] no key while not read");
    keys.Load(focused);
    REQUIRE(StateOf(focused).Usable());
    auto after = focused.Update(enter, {});
    REQUIRE(after);
    CHECK_MESSAGE(after.value().size() == 1, "[ui-appearance-pending-input] the key once read");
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

TEST_CASE("ui_appearance: a reload of the author's file is applied; a reload that fails keeps the look and is told") {
    const UiColor green{0.0F, 1.0F, 0.0F, 1.0F};
    const UiColor blue{0.0F, 0.0F, 1.0F, 1.0F};
    const UiColor red{1.0F, 0.0F, 0.0F, 1.0F};
    AuthorWorld author("ui-appearance-reload", AuthorFile(R"("image": {"tint": "#00FF00"})"));
    UiWorld ui = World(&author.appearance);
    author.Load(ui);
    REQUIRE(StateOf(ui).Usable());
    CHECK(AppearanceOf(ui).image.tint == green);

    author.Change(AuthorFile(R"("image": {"tint": "#0000FF"})"));
    CHECK_MESSAGE(author.Until(ui, [&] { return AppearanceOf(ui).image.tint == blue; }), "[ui-appearance-reload]");
    CHECK(StateOf(ui).Usable());
    CHECK_FALSE(StateOf(ui).failure.has_value());

    // The file gone: the reload fails; the look read before stays and is drawn, the failure is told.
    author.Change(std::nullopt);
    REQUIRE_MESSAGE(author.Until(ui, [&] { return StateOf(ui).failure.has_value(); }), "[ui-appearance-reload-failure]");
    CHECK(StateOf(ui).Usable());
    CHECK_MESSAGE(StateOf(ui).failure->detail.find(std::string(kAuthor)) != std::string::npos,
                  "[ui-appearance-reload-failure] " << StateOf(ui).failure->detail);
    CHECK(AppearanceOf(ui).image.tint == blue);
    Frame(ui);
    CHECK(ui.State().shown);
    const std::vector<UiImageDraw> images = UiSupport::All<UiImageDraw>(ui.State().drawList);
    REQUIRE(images.size() == 1);
    CHECK(images[0].tint == blue);

    // Back again: applied, the failure cleared.
    author.Change(AuthorFile(R"("image": {"tint": "#FF0000"})"));
    CHECK(author.Until(ui, [&] { return AppearanceOf(ui).image.tint == red; }));
    CHECK_MESSAGE(!StateOf(ui).failure.has_value(), "[ui-appearance-reload-failure] cleared by a reload that worked");
}

TEST_CASE("ui_world: input in composition's stage is taken before the layout of the same frame") {
    // The text field drawn pressed in another colour: a press is drawn in its own frame only when the update runs
    // before the composition (the update clears the pressed element first).
    std::string json(kDocument);
    const std::string normal = R"("background": { "normal": "normal" })";
    REQUIRE(json.find(normal) != std::string::npos);
    json.replace(json.find(normal), normal.size(), R"("background": { "normal": "normal", "pressed": "gray" })");
    const UiColor gray = UiSupport::Parse(kDocument)->colors.at("gray");
    UiWorld ui(UiSupport::Parse(json), "main", {100.0F, 100.0F}, UiSupport::TextWithFont(), nullptr, true);
    auto laid = ui.EvaluateLayout(kBindings);
    REQUIRE(laid);
    const auto field = std::find_if(laid.value().elements.begin(), laid.value().elements.end(),
                                    [](const UiEvaluatedElement& element) { return element.id == "field"; });
    REQUIRE(field != laid.value().elements.end());
    ui.Press(field->boundsPixels.x + 1.0F, field->boundsPixels.y + 1.0F);
    REQUIRE(ui.Update({}, kBindings));
    CHECK(ui.Editing() == "field");
    auto frame = ui.Frame();
    REQUIRE(frame);
    const std::vector<UiQuadDraw> quads = UiSupport::All<UiQuadDraw>(frame.value().drawList);
    const bool pressedDrawn =
        std::any_of(quads.begin(), quads.end(), [&](const UiQuadDraw& quad) { return quad.color == gray; });
    CHECK_MESSAGE(pressedDrawn, "[ui-world-one-stage] the press is drawn in its frame");
}

} // namespace GYO::Test::Ui
