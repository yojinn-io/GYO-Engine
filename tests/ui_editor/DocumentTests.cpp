// gyo.ui_source, the editor's own document: an outer object of exactly schema, version and document, the document a
// gyo.ui read and written by the ui Module's codec. A game's gyo.ui opens as an import and is saved as a gyo.ui_source
// only. A save writes that one file and nothing else, refuses a file changed on disk, and lets the codec check the
// whole document.
#include "TestSupport.hpp"

#include "ui_editor/Editor.hpp"
#include "ui_editor/ElementKinds.hpp"
#include "ui_editor/References.hpp"
#include "ui_editor/UiSource.hpp"

#include <algorithm>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

using namespace ui_editor;
using namespace ui_editor_tests;
namespace Ui = GYO::Engine::Ui;

namespace {

// The files of a folder and below, with their bytes.
std::vector<std::pair<std::string, std::string>> Files(const std::filesystem::path& folder) {
    std::vector<std::pair<std::string, std::string>> files;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(folder)) {
        if (entry.is_regular_file()) files.emplace_back(Utf8(entry.path()), ReadText(entry.path()));
    }
    std::sort(files.begin(), files.end());
    return files;
}

// The source text with its outer object's members replaced by outer (the text before "document").
std::string WithOuter(const std::string& outer) {
    const std::string text = SourceNaming("ui.ttf", "logo.png", "icon.png");
    return "{" + outer + text.substr(text.find("\"document\""));
}

} // namespace

TEST_CASE("A document read, written and read again is a fixed point") {
    auto first = ParseUiSource(SourceNaming("fonts/ui.ttf", "images/logo.png", "images/icon.png"));
    REQUIRE(first);
    auto written = UiSourceText(*first);
    REQUIRE(written);
    CHECK(written->starts_with("{\n  \"schema\": \"gyo.ui_source\",\n  \"version\": 1,\n  \"document\": {\n"));
    CHECK(written->ends_with("}\n"));
    auto again = ParseUiSource(*written);
    REQUIRE(again);
    CHECK(CodecText(*again) == CodecText(*first));
    auto rewritten = UiSourceText(*again);
    REQUIRE(rewritten);
    CHECK(*rewritten == *written);
    // The fixture made by the editor is in that form.
    const std::string fixture = ReadText(kPvpMenuSource);
    auto pvp = ParseUiSource(fixture);
    REQUIRE(pvp);
    CHECK(UiSourceText(*pvp).value() == fixture);
}

TEST_CASE("The outer object has exactly schema, version and document") {
    CHECK(ParseUiSource(WithOuter(R"("schema": "gyo.ui_source", "version": 1, )")));
    const auto refused = [](const std::string& text) {
        auto read = ParseUiSource(text);
        return !read && read.error().code == ErrorCode::InvalidDocument;
    };
    CHECK_MESSAGE(refused(WithOuter(R"("schema": "gyo.ui_source", "version": 1, "note": "x", )")),
                  "an unknown outer member is refused");
    CHECK_MESSAGE(refused(WithOuter(R"("schema": "gyo.ui_source", "version": 2, )")), "another version is refused");
    CHECK_MESSAGE(refused(WithOuter(R"("schema": "gyo.ui_source", "version": 0, )")), "another version is refused");
    CHECK(refused(WithOuter(R"("schema": "gyo.ui_source", )")));
    CHECK(refused(WithOuter(R"("schema": "gyo.ui", "version": 1, )")));
    CHECK(refused(R"({"schema": "gyo.ui_source", "version": 1})"));
    CHECK(refused("[1]"));
    CHECK(refused("not json"));
    // The document inside is the codec's to refuse.
    std::string unknownColor = SourceNaming("ui.ttf", "logo.png", "icon.png");
    unknownColor.replace(unknownColor.find(R"("backdrop_color": "white")"), 25, R"("backdrop_color": "black")");
    auto read = ParseUiSource(unknownColor);
    REQUIRE_FALSE(read);
    CHECK(read.error().code == ErrorCode::InvalidDocument);
    CHECK(read.error().detail.find("document/canvases/0/backdrop_color") != std::string::npos);
}

TEST_CASE("A file is told by its schema member, not by its name") {
    auto source = ParseDocument(SourceNaming("ui.ttf", "logo.png", "icon.png"));
    REQUIRE(source);
    CHECK(source->kind == DocumentKind::Source);
    auto game = ParseDocument(ReadText(kPvpMenu));
    REQUIRE(game);
    CHECK(game->kind == DocumentKind::GameUi);
    CHECK_FALSE(ParseDocument(R"({"schema": "gyo.model_events", "version": 1})"));
}

TEST_CASE("A game's gyo.ui opens as an import: no file, unsaved, its asset ids marked") {
    const auto folder = WorkDirectory("import");
    const auto copy = folder / "pvp_menu.json";
    WriteText(copy, ReadText(kPvpMenu));
    Editor editor;
    REQUIRE(editor.Open(Utf8(copy)));
    CHECK(editor.DocumentPath().empty());
    CHECK(editor.ImportedFrom() == Utf8(copy));
    CHECK(editor.Unsaved());
    auto game = Ui::UiDocumentCodec::Parse(ReadText(kPvpMenu));
    REQUIRE(game);
    CHECK(CodecText(editor.Document()) == CodecText(*game));
    const auto broken = editor.BrokenReferences();
    REQUIRE(broken.size() == 1);
    CHECK(broken[0].where == "fonts.ui");
    CHECK(broken[0].reference == "object_fps_pvp.font.ui");
    CHECK(broken[0].problem == kGameIdProblem);
    // It has no file to save to; it is not written back over the game's file.
    auto savedBack = editor.Save();
    REQUIRE_FALSE(savedBack);
    CHECK(savedBack.error().code == ErrorCode::InvalidDocument);
    // Its asset ids do not keep it from being saved: written as they are, they are files not found when it is opened.
    const auto saved = folder / "pvp_menu.ui_source.json";
    REQUIRE_MESSAGE(editor.SaveAs(Utf8(saved)), "an asset id not chosen as a file yet does not keep the import from being saved");
    CHECK(ReadText(copy) == ReadText(kPvpMenu));
    auto written = ParseUiSource(ReadText(saved));
    REQUIRE(written);
    CHECK_MESSAGE(written->fonts.at("ui") == "object_fps_pvp.font.ui", "an asset id is written as it is");
    Editor reopened;
    REQUIRE(reopened.Open(Utf8(saved)));
    CHECK(reopened.BrokenReferences().empty());
    REQUIRE(reopened.MissingFiles().size() == 1);
    CHECK(reopened.MissingFiles()[0] == Utf8(folder / "object_fps_pvp.font.ui"));
}

TEST_CASE("An import, its font chosen and saved, opens again as the game's document but for the font") {
    const auto folder = WorkDirectory("import-save");
    Editor editor;
    REQUIRE(editor.Open(Utf8(kPvpMenu)));
    REQUIRE(editor.ChooseFile(PathField::OfFont("ui"), Utf8(kFont)));
    CHECK(editor.BrokenReferences().empty());
    const auto saved = folder / "pvp_menu.ui_source.json";
    REQUIRE(editor.SaveAs(Utf8(saved)));
    CHECK(editor.DocumentPath() == Utf8(saved));
    CHECK(editor.ImportedFrom().empty());
    CHECK_FALSE(editor.Unsaved());

    const std::string text = ReadText(saved);
    auto kind = ParseDocument(text);
    REQUIRE(kind);
    CHECK_MESSAGE(kind->kind == DocumentKind::Source, "an import is saved as a gyo.ui_source");
    Editor reopened;
    REQUIRE(reopened.Open(Utf8(saved)));
    CHECK(reopened.BrokenReferences().empty());
    CHECK(reopened.MissingFiles().empty());
    UiDocument document = reopened.Document();
    CHECK(document.fonts.at("ui") == AbsolutePath(Utf8(kFont)).value());
    document.fonts["ui"] = "object_fps_pvp.font.ui";
    auto game = Ui::UiDocumentCodec::Parse(ReadText(kPvpMenu));
    REQUIRE(game);
    CHECK(CodecText(document) == CodecText(*game));
}

TEST_CASE("A save writes the document's file only, and reads no content.json beside it") {
    const auto folder = WorkDirectory("one-file");
    WriteText(folder / "content.json", "not even JSON: the editor does not read it");
    WriteText(folder / "other" / "asset_catalog.json", "{}");
    WriteText(folder / "fonts" / "ui.ttf", ReadText(kFont));
    const auto document = folder / "menu.ui_source.json";
    const std::string original = SourceNaming("fonts/ui.ttf", "logo.png", "icon.png");
    WriteText(document, original);
    auto before = Files(folder);

    Editor editor;
    REQUIRE(editor.Open(Utf8(document)));
    REQUIRE(editor.AddCanvas() == "canvas.1");
    REQUIRE(editor.Save());
    auto after = Files(folder);
    REQUIRE(after.size() == before.size());
    for (std::size_t i = 0; i < before.size(); ++i) {
        CHECK(after[i].first == before[i].first);
        if (after[i].first != Utf8(document)) CHECK_MESSAGE(after[i].second == before[i].second, after[i].first);
    }
    CHECK(ReadText(document) != original);
    Editor reopened;
    REQUIRE(reopened.Open(Utf8(document)));
    CHECK(reopened.Document().canvases.size() == 2);
}

TEST_CASE("A save refuses a file changed on disk since it was opened or saved") {
    const auto folder = WorkDirectory("changed");
    const auto document = folder / "menu.ui_source.json";
    WriteText(document, SourceNaming("ui.ttf", "logo.png", "icon.png"));
    Editor editor;
    REQUIRE(editor.Open(Utf8(document)));
    static_cast<void>(editor.AddCanvas());
    const std::string elsewhere = SourceNaming("other.ttf", "logo.png", "icon.png");
    WriteText(document, elsewhere);
    auto saved = editor.Save();
    REQUIRE_FALSE(saved);
    CHECK(saved.error().code == ErrorCode::ChangedOnDisk);
    // Its own file under another name is a save too.
    auto again = editor.SaveAs(Utf8(folder / "." / "menu.ui_source.json"));
    REQUIRE_FALSE(again);
    CHECK(again.error().code == ErrorCode::ChangedOnDisk);
    CHECK(ReadText(document) == elsewhere);
    // Saved elsewhere, the new file is the document's.
    REQUIRE(editor.SaveAs(Utf8(folder / "copy.ui_source.json")));
    REQUIRE(editor.Save());
}

TEST_CASE("A document's name ends in .ui_source.json") {
    const auto folder = WorkDirectory("suffix");
    Editor editor;
    REQUIRE(editor.ChooseFile(PathField::OfFont("default"), Utf8(kFont)));
    auto refused = editor.SaveAs(Utf8(folder / "menu.json"));
    REQUIRE_FALSE(refused);
    CHECK(refused.error().code == ErrorCode::InvalidDocument);
    CHECK(editor.SaveAs(Utf8(folder / "MENU.UI_SOURCE.JSON")));
}

TEST_CASE("The codec checks the whole document when it is saved") {
    const auto folder = WorkDirectory("checked");
    Editor editor;
    REQUIRE(editor.ChooseFile(PathField::OfFont("default"), Utf8(kFont)));
    REQUIRE(editor.RemoveCanvas("main"));
    auto saved = editor.SaveAs(Utf8(folder / "menu.ui_source.json"));
    REQUIRE_FALSE(saved);
    CHECK(saved.error().code == ErrorCode::InvalidDocument);
    CHECK_FALSE(std::filesystem::exists(folder / "menu.ui_source.json"));
    REQUIRE(editor.Undo());
    CHECK(editor.SaveAs(Utf8(folder / "menu.ui_source.json")));
}

TEST_CASE("A new document has nothing to lose, and is saved with its font not chosen yet") {
    const auto folder = WorkDirectory("new");
    Editor editor;
    CHECK_FALSE(editor.Unsaved());
    CHECK(editor.DocumentPath().empty());
    REQUIRE(editor.BrokenReferences().size() == 1);
    CHECK(editor.BrokenReferences()[0].problem == kNotChosenProblem);
    CHECK(editor.BrokenReferences()[0].kind == BrokenKind::NotChosen);
    // The file not chosen yet does not keep it from being saved: written as it is, it is a file not found when opened.
    REQUIRE(editor.SaveAs(Utf8(folder / "menu.ui_source.json")));
    CHECK_FALSE(editor.Unsaved());
    auto written = ParseUiSource(ReadText(folder / "menu.ui_source.json"));
    REQUIRE(written);
    CHECK(written->fonts.at("default") == kFontPlaceholder);
    Editor reopened;
    REQUIRE(reopened.Open(Utf8(folder / "menu.ui_source.json")));
    CHECK(reopened.BrokenReferences().empty());
    CHECK(reopened.MissingFiles() == std::vector<std::string>{Utf8(folder / kFontPlaceholder)});
    REQUIRE(editor.ChooseFile(PathField::OfFont("default"), Utf8(kFont)));
    CHECK(editor.Unsaved());
    REQUIRE(editor.SaveAs(Utf8(folder / "menu.ui_source.json")));
    CHECK_FALSE(editor.Unsaved());
}

TEST_CASE("A file not chosen yet is saved as written even where its text names a file") {
    // Only a path that did not resolve when the document was read is refused there (ReferenceTests): the author never
    // chose what it would name. A file not chosen yet is the author's to choose, whatever its text names.
    const auto folder = WorkDirectory("new-beside-a-file");
    WriteText(folder / kFontPlaceholder, ReadText(kFont));
    Editor editor;
    REQUIRE_MESSAGE(editor.SaveAs(Utf8(folder / "menu.ui_source.json")), "a file not chosen yet is not refused");
    auto written = ParseUiSource(ReadText(folder / "menu.ui_source.json"));
    REQUIRE(written);
    CHECK(written->fonts.at("default") == kFontPlaceholder);
}

TEST_CASE("A document opens and saves under a path outside ASCII") {
    const auto folder = WorkDirectory("non-ascii") / std::filesystem::path(u8"画面") / std::filesystem::path(u8"Ümlaut ü");
    const auto document = folder / std::filesystem::path(u8"メニュー.ui_source.json");
    WriteText(folder / std::filesystem::path(u8"字体.ttf"), ReadText(kFont));
    WriteText(document, SourceNaming("字体.ttf", "logo.png", "icon.png"));
    Editor editor;
    REQUIRE(editor.Open(Utf8(document)));
    CHECK(editor.Document().fonts.at("ui") == Utf8(folder / std::filesystem::path(u8"字体.ttf")));
    CHECK(editor.MissingFiles().size() == 2); // the images only
    static_cast<void>(editor.AddCanvas());
    REQUIRE(editor.Save());
    CHECK(ReadText(document).find(R"("ui": "字体.ttf")") != std::string::npos);
}
