// A document names its font and image files by paths relative to its folder, '/' separated: written from absolute
// host paths when it is saved (engine/io's NativeReferenceTo), resolved again when it is opened
// (ResolveNativeReference), so a folder moved with its files still opens. A file that is not there is told, not
// refused. A reference that names no file (absolute, a drive, a '\\', above the root) is kept as written, marked by
// its member, written back as written, and refused when saved elsewhere would make it name a file.
#include "TestSupport.hpp"

#include "ui_editor/Editor.hpp"
#include "ui_editor/References.hpp"

#include <filesystem>
#include <string>

using namespace ui_editor;
using namespace ui_editor_tests;

namespace {

// As many "../" as the folder has names: from the folder, the file system's root.
std::string UpToRoot(const std::string& folder) {
    std::string up;
    for (const char name : folder) {
        if (name == '/') up += "../";
    }
    return up;
}

} // namespace

TEST_CASE("Paths are written relative to the document's folder, with '/'") {
    const auto root = WorkDirectory("relative");
    const auto document = root / "screens" / "menu.ui_source.json";
    WriteText(document, SourceNaming("../fonts/ui.ttf", "images/logo.png", "./images/../images/icon.png"));
    Editor editor;
    REQUIRE(editor.Open(Utf8(document)));
    const std::string base = Utf8(root);
    CHECK(editor.Document().fonts.at("ui") == base + "/fonts/ui.ttf");
    CHECK(editor.Document().canvases[0].children[0].textureAsset == base + "/screens/images/logo.png");
    // A list's template holds a path too.
    CHECK(editor.Document().canvases[0].children[1].itemTemplate[0].textureAsset == base + "/screens/images/icon.png");

    REQUIRE(editor.SaveAs(Utf8(root / "deeper" / "still" / "menu.ui_source.json")));
    const std::string text = ReadText(root / "deeper" / "still" / "menu.ui_source.json");
    CHECK_MESSAGE(text.find(R"("ui": "../../fonts/ui.ttf")") != std::string::npos, "paths are written relative to the document");
    CHECK_MESSAGE(text.find(R"("texture_asset": "../../screens/images/logo.png")") != std::string::npos,
                  "paths are written relative to the document");
    CHECK_MESSAGE(text.find(R"("texture_asset": "../../screens/images/icon.png")") != std::string::npos,
                  "paths are written relative to the document");
    CHECK_MESSAGE(text.find(base) == std::string::npos, "paths are written relative to the document");
    CHECK_MESSAGE(text.find('\\') == std::string::npos, "paths are written with '/'");
}

TEST_CASE("A folder moved with its files still opens") {
    const auto root = WorkDirectory("moved");
    const auto from = root / "before";
    WriteText(from / "fonts" / "ui.ttf", ReadText(kFont));
    WriteText(from / "ui" / "images" / "logo.png", "png");
    WriteText(from / "ui" / "images" / "icon.png", "png");
    WriteText(from / "ui" / "menu.ui_source.json", SourceNaming("../fonts/ui.ttf", "images/logo.png", "images/icon.png"));
    std::filesystem::rename(from, root / "after");
    Editor editor;
    REQUIRE(editor.Open(Utf8(root / "after" / "ui" / "menu.ui_source.json")));
    CHECK(editor.MissingFiles().empty());
    CHECK(editor.BrokenReferences().empty());
    CHECK(editor.Document().fonts.at("ui") == Utf8(root / "after" / "fonts" / "ui.ttf"));
}

TEST_CASE("A file that is not there is told, and the document opens and saves") {
    const auto root = WorkDirectory("missing");
    const auto document = root / "menu.ui_source.json";
    WriteText(document, SourceNaming("fonts/ui.ttf", "images/logo.png", "images/icon.png"));
    Editor editor;
    REQUIRE(editor.Open(Utf8(document)));
    CHECK(editor.BrokenReferences().empty());
    const auto missing = editor.MissingFiles();
    REQUIRE(missing.size() == 3);
    CHECK(missing[0] == Utf8(root / "fonts" / "ui.ttf"));
    CHECK(missing[1] == Utf8(root / "images" / "logo.png"));
    CHECK(missing[2] == Utf8(root / "images" / "icon.png"));
    static_cast<void>(editor.AddCanvas());
    CHECK_MESSAGE(editor.Save(), "a file that is not there does not stop the save");
    WriteText(root / "fonts" / "ui.ttf", ReadText(kFont));
    CHECK(editor.MissingFiles().size() == 2);
}

TEST_CASE("A reference that names no file is kept as written, by its member") {
    const auto root = WorkDirectory("broken");
    const std::string folder = Utf8(root);
    const std::string up = UpToRoot(folder);
    // As many '..' as the folder has names reaches the file system's root; one more goes above it.
    for (const std::string& reference : {up + "../a.png", folder + "/a.png", std::string("/a.png"), std::string("\\a.png"),
                                         std::string("C:/a.png"), std::string("c:a.png"), std::string("images\\a.png")}) {
        const auto document = root / "menu.ui_source.json";
        WriteText(document, SourceNaming("ui.ttf", reference, "icon.png"));
        Editor editor;
        REQUIRE_MESSAGE(editor.Open(Utf8(document)), reference);
        const auto broken = editor.BrokenReferences();
        REQUIRE(broken.size() == 1);
        CHECK(broken[0].where == "canvases.main.logo.texture_asset");
        CHECK(broken[0].reference == reference);
        CHECK_FALSE(broken[0].problem.empty());
        CHECK(editor.Document().canvases[0].children[0].textureAsset == reference);
        CHECK(editor.Document().fonts.at("ui") == folder + "/ui.ttf"); // the others resolved
        CHECK(editor.MissingFiles().size() == 2);                      // a broken reference is not looked for
        // Saved where it was, it is written back as written.
        static_cast<void>(editor.AddCanvas());
        const bool saved = editor.Save().has_value();
        const auto written = ParseUiSource(ReadText(document));
        CHECK_MESSAGE((saved && written && written->canvases[0].children[0].textureAsset == reference),
                      "a broken reference is written back as written");
    }
}

TEST_CASE("A broken reference that would name a file from another folder is not saved there") {
    const auto root = WorkDirectory("broken-elsewhere");
    const std::string folder = Utf8(root);
    const std::string reference = UpToRoot(folder) + "../a.png"; // above the root from root, a file from two below it
    const auto document = root / "menu.ui_source.json";
    WriteText(document, SourceNaming("ui.ttf", reference, "icon.png"));
    Editor editor;
    REQUIRE(editor.Open(Utf8(document)));
    REQUIRE(editor.BrokenReferences().size() == 1);
    auto deeper = editor.SaveAs(Utf8(root / "a" / "b" / "menu.ui_source.json"));
    REQUIRE_FALSE(deeper);
    CHECK(deeper.error().code == ErrorCode::InvalidReference);
    CHECK_FALSE(std::filesystem::exists(root / "a" / "b" / "menu.ui_source.json"));
    // A folder from which it still names no file takes it as written.
    REQUIRE(editor.SaveAs(Utf8(root / "beside.ui_source.json")));
    // Chosen again, it is a file and goes anywhere.
    REQUIRE(editor.ChooseFile(PathField::OfTexture("main", "logo"), folder + "/images/logo.png"));
    CHECK(editor.BrokenReferences().empty());
    REQUIRE(editor.SaveAs(Utf8(root / "a" / "b" / "menu.ui_source.json")));
    CHECK(ReadText(root / "a" / "b" / "menu.ui_source.json").find(R"("texture_asset": "../../images/logo.png")") !=
          std::string::npos);
}

TEST_CASE("A broken reference goes back with Undo, and moves with its element and canvas") {
    const auto root = WorkDirectory("broken-undo");
    const auto document = root / "menu.ui_source.json";
    WriteText(document, SourceNaming("ui.ttf", "/a.png", "icon.png"));
    Editor editor;
    REQUIRE(editor.Open(Utf8(document)));
    REQUIRE(editor.ChooseFile(PathField::OfTexture("main", "logo"), Utf8(root / "logo.png")));
    CHECK(editor.BrokenReferences().empty());
    REQUIRE(editor.Undo());
    REQUIRE(editor.BrokenReferences().size() == 1);
    CHECK(editor.Document().canvases[0].children[0].textureAsset == "/a.png");

    REQUIRE(editor.RenameCanvas("main", "menu"));
    REQUIRE(editor.BrokenReferences().size() == 1);
    CHECK(editor.BrokenReferences()[0].where == "canvases.menu.logo.texture_asset");
    // A new id given with the same text keeps the mark under the new id.
    auto text = editor.ElementText("menu", "logo");
    REQUIRE(text);
    std::string renamed = *text;
    renamed.replace(renamed.find(R"("id": "logo")"), 12, R"("id": "brand")");
    REQUIRE(editor.SetElement("menu", "logo", renamed));
    REQUIRE(editor.BrokenReferences().size() == 1);
    CHECK(editor.BrokenReferences()[0].where == "canvases.menu.brand.texture_asset");
    // Removed, the mark goes with it.
    REQUIRE(editor.RemoveElement("menu", "brand"));
    CHECK(editor.BrokenReferences().empty());
}
