#include "AssetsExample.hpp"
#include "RecordsExample.hpp"

#include "editor/assets/Assets.hpp"
#include "editor/assets/FbxPaths.hpp"
#include "editor/assets/Motion.hpp"
#include "editor/assets/Operations.hpp"
#include "editor/assets/Shown.hpp"
#include "editor/assets/Soundings.hpp"
#include "editor/data/SaveAll.hpp"

#include "engine/asset/LoadContext.hpp"
#include "engine/audio/WavLoader.hpp"
#include "engine/image/PngLoader.hpp"
#include "engine/model/FbxLoader.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

// The assets of a game (tools/editor/assets): what a file from outside has to be, and bringing it in, exchanging it and
// taking it out, each with its way back.
namespace {

using namespace editor;
using namespace editor_tests;
using assets::Assets;
using assets::Credit;
using assets::Incoming;

namespace Asset = GYO::Engine::Asset;
namespace Audio = GYO::Engine::Audio;

const Credit kMine{"Mika", {}, {}};

// None of one that was done.
std::optional<ErrorCode> CodeOf(const auto& result) {
    return result ? std::nullopt : std::optional(result.error().code);
}

std::vector<std::string> WordsOf(const Problems& problems) {
    std::vector<std::string> words;
    for (const Problem& one : problems) words.push_back(std::get<Phrase>(one.message).word);
    return words;
}
using Said = std::vector<std::string>;

template <class Loader>
auto AsTheGameReads(const std::string& bytes) {
    Asset::LoadContext context(Asset::AssetId("test"), "test", Loader::kDefaultMaxBytes);
    return Loader().Load(std::as_bytes(std::span(bytes.data(), bytes.size())), typename Loader::Settings{}, context);
}

// The example with a sound that a record names, and two weapons whose pictures are the same.
struct Content final {
    explicit Content(const std::string& name) : example(name), outside(WorkFolder(name + "-outside")), user(Utf8(WorkFolder(name + "-user"))) {
        example.Write("audio/click.wav", Wav(48000, 1, 16, 480));
        example.Write("audio/sounds.json", R"({"door": [{"sound": "example.audio.click"}]})");
        for (const std::string owner : {"bow", "axe"}) example.Write("weapons/" + owner + "/held/pictures/Sheet.png", Png(4, 2, 'a'));
        example.Write("asset_catalog.json", R"({"version": 1, "assets": [
  {"id": "example.audio.click", "type": "sound", "path": "audio/click.wav"},
  {"id": "example.audio.sounds", "type": "text", "path": "audio/sounds.json"},
  {"id": "example.picture.bow", "type": "image", "path": "weapons/bow/held/pictures/Sheet.png"},
  {"id": "example.picture.axe.sheet", "type": "image", "path": "weapons/axe/held/pictures/Sheet.png"}
]}
)");
    }

    std::shared_ptr<const Project> Game() const { return std::make_shared<const Project>(Need(OpenProject(Utf8(example.root)))); }
    Workspace Mine() const { return Workspace(user, "example", Utf8(example.root), Game()->content); }
    Assets Open() const { return Need(Assets::Open(Game(), Mine())); }
    std::string Outside(const std::string& name, const std::string& bytes) const {
        WriteFile(outside / name, bytes);
        return Utf8(outside / name);
    }
    std::string At(const std::string& path) const { return ReadFile(example.root / "content" / path); }
    bool Has(const std::string& path) const { return fs::exists(example.root / "content" / path); }

    Example example;
    fs::path outside;
    std::string user;
};

Result<void> ImportOne(Assets& all, Incoming incoming, const Credit& credit = kMine) {
    std::vector<Incoming> one;
    one.push_back(std::move(incoming));
    return all.Import("noise", std::move(one), credit);
}

} // namespace

TEST_CASE("[assets] a WAV of any rate and depth goes in as the clip the game plays, as long as it was") {
    struct Source {
        std::uint32_t rate;
        std::uint16_t channels;
        std::uint16_t bits;
        std::uint16_t tag;
    };
    for (const Source one : {Source{44100, 1, 16, 1}, Source{22050, 2, 8, 1}, Source{96000, 2, 24, 1}, Source{48000, 1, 32, 1}, Source{48000, 2, 32, 3}}) {
        CAPTURE(one.rate);
        CAPTURE(one.bits);
        const std::string wav = Wav(one.rate, one.channels, one.bits, one.rate / 10, one.tag);
        const auto checked = assets::CheckSound(wav, "a.wav");
        REQUIRE(checked.problems.empty());
        CHECK(checked.sound->seconds == doctest::Approx(0.1).epsilon(0.001));
        CHECK(checked.sound->channels == one.channels);
        const auto clip = AsTheGameReads<Audio::WavLoader>(checked.bytes);
        REQUIRE(clip);
        CHECK(clip->View().frames == doctest::Approx(4800).epsilon(0.001));
        CHECK(assets::CheckSound(wav, "a.wav").bytes == checked.bytes);
    }
    // A clip already is not changed by coming in again, but for what is written beside its samples.
    const std::string clip = Wav(48000, 2, 16, 100);
    CHECK(assets::CheckSound(clip, "a.wav").bytes == clip);
    std::string named = clip + "LIST";
    Put(named, 4, 4);
    CHECK(assets::CheckSound(named + "Mika", "a.wav").bytes == clip);
}

TEST_CASE("[assets] what is no sound the game can play does not go in") {
    std::string endless = Wav(48000, 1, 32, 4, 3);
    endless.replace(endless.size() - 4, 4, std::string("\x00\x00\x80\x7F", 4));
    for (const std::string& wav : {std::string("RIFF"), Wav(48000, 3, 16, 10), Wav(48000, 1, 16, 0), endless}) {
        const auto checked = assets::CheckSound(wav, "a.wav");
        CHECK(WordsOf(checked.problems) == Said{"asset.not_wav"});
        CHECK(checked.bytes.empty());
    }
    // A tiny file that says it is hours long is not made into hours.
    CHECK(WordsOf(assets::CheckSound(Wav(1, 1, 16, 48000), "a.wav").problems) == Said{"asset.too_big"});
    std::string loud = Wav(48000, 1, 32, 4, 3);
    loud.replace(loud.size() - 4, 4, std::string("\x00\x00\x00\x40", 4)); // 2.0
    CHECK(WordsOf(assets::CheckSound(loud, "a.wav").problems) == Said{"asset.too_loud"});
}

TEST_CASE("[assets] a file is as large as the game reads at most, and one that is hard to share is said") {
    constexpr std::size_t kMega = std::size_t{1024} * 1024U;
    const std::size_t sound = assets::MostBytesOf(AssetHolds::Sound, false);
    CHECK(sound == Audio::WavLoader::kDefaultMaxBytes);
    CHECK(assets::MostBytesOf(AssetHolds::Model, true) == GYO::Engine::Image::PngLoader::kDefaultMaxBytes);
    CHECK(assets::CheckSize(50 * kMega - 1, sound).empty());
    CHECK(WordsOf(assets::CheckSize(50 * kMega, sound)) == Said{"asset.big"});
    CHECK(WordsOf(assets::CheckSize(sound, sound)) == Said{"asset.big"});
    CHECK(WordsOf(assets::CheckSize(sound + 1, sound)) == Said{"asset.too_big"});
    CHECK(assets::MostBytesOf(AssetHolds::Model, false) == GYO::Engine::Model::FbxLoader::kDefaultMaxBytes);
}

TEST_CASE("[assets] files are there before a catalog has them, and go after it has not") {
    const std::vector<SavePlan::Write> files{{"goes.wav", {}}, {"comes.wav", "a"}};
    std::vector<std::string> paths;
    for (const SavePlan::Write& one : assets::InOrder(files, {{"catalog.json", "b"}})) paths.push_back(one.path);
    CHECK(paths == Said{"comes.wav", "catalog.json", "goes.wav"});
}

TEST_CASE("[assets] a PNG goes in with its picture alone") {
    const std::string plain = Png(3, 2, 'z');
    const std::string gamma = Chunk("gAMA", std::string("\x00\x00\xB1\x8F", 4));
    const std::string full = Png(3, 2, 'z', gamma + Chunk("tEXt", std::string("Source\0/Users/mika/Desktop/a.blend", 34)) + Chunk("eXIf", "MM") + Chunk("tIME", "1234567"));
    const auto checked = assets::CheckPicture(full + "and more");
    REQUIRE(checked.problems.empty());
    CHECK(checked.bytes == Png(3, 2, 'z', gamma));
    CHECK(checked.picture->width == 3);
    CHECK(checked.picture->height == 2);
    CHECK(*AsTheGameReads<GYO::Engine::Image::PngLoader>(checked.bytes) == *AsTheGameReads<GYO::Engine::Image::PngLoader>(full));

    CHECK(WordsOf(assets::CheckPicture("\xFF\xD8\xFF\xE0 and so on").problems) == Said{"asset.is_jpeg"});
    CHECK(WordsOf(assets::CheckPicture("GIF89a").problems) == Said{"asset.not_png"});
    CHECK(WordsOf(assets::CheckPicture(std::string_view(plain).substr(0, plain.size() - 12)).problems) == Said{"asset.not_png"}); // no end
    std::string wide = plain;
    wide.replace(16, 4, std::string("\x00\x00\x40\x01", 4)); // 16385
    CHECK(WordsOf(assets::CheckPicture(wide).problems) == Said{"asset.too_wide"});
}

TEST_CASE("[assets] the list has what is at its kind's place and registered as one") {
    const Content content("assets-list");
    content.example.Change("asset_catalog.json", R"("version": 1, "assets": [)", R"("version": 1, "assets": [
  {"id": "other.click", "type": "sound", "path": "audio/other.wav"},
  {"id": "example.model.bow", "type": "model", "path": "weapons/bow/held/models/Bow.fbx"},
  {"id": "example.model.axe", "type": "model", "path": "weapons/bow/held/models/Axe.fbx"},)");
    const Assets all = content.Open();
    std::vector<std::string> said;
    for (const assets::Asset& one : all.All()) said.push_back(one.kind->name + (one.isPicture ? " picture " : " ") + one.owner + " " + one.id);
    CHECK(said == Said{"held_model bow example.model.bow", "noise  example.audio.click", "held_model picture bow example.picture.bow",
                       "held_model picture axe example.picture.axe.sheet"});
    CHECK(CodeOf(all.Find("example.audio.sounds")) == ErrorCode::Unknown);
}

TEST_CASE("[assets] a sound comes in with its registration and who made it, and goes again by one step back") {
    const Content content("assets-import");
    const std::string before = content.At("asset_catalog.json");
    Assets all = content.Open();
    const std::string source = Wav(44100, 1, 16, 4410);
    const std::string file = content.Outside("Rack Slide.WAV", source);
    const Incoming incoming = Need(all.LookAt("noise", file));
    CHECK(incoming.checked.problems.empty());
    CHECK(incoming.id == "example.audio.rack_slide");
    CHECK(incoming.path == "audio/Rack_Slide.wav");
    CHECK_FALSE(content.Has("audio/Rack_Slide.wav"));
    WriteFile(file, "another file by now");

    REQUIRE(ImportOne(all, incoming, {"Aki", "CC0", "https://example.com/rack"}));
    CHECK(content.At("audio/Rack_Slide.wav") == assets::CheckSound(source, "Rack Slide.WAV").bytes);
    const Assets again = content.Open();
    CHECK(Need(again.Find("example.audio.rack_slide")).path == "audio/Rack_Slide.wav");
    CHECK(again.CreditOf("example.audio.rack_slide") == Credit{"Aki", "CC0", "https://example.com/rack"});
    CHECK(Need(OpenProject(Utf8(content.example.root))).catalogs.has_value());

    // What was saved in the meantime stays.
    content.example.Change("asset_catalog.json", R"("assets": [)", R"("assets": [
  {"id": "example.later", "type": "text", "path": "later.json"},)");
    REQUIRE(all.CanUndo());
    REQUIRE(all.Undo());
    CHECK_FALSE(all.CanUndo());
    CHECK_FALSE(content.Has("audio/Rack_Slide.wav"));
    CHECK(content.At("asset_catalog.json").find("rack_slide") == std::string::npos);
    CHECK(content.At("asset_catalog.json").find("example.later") != std::string::npos);
    CHECK_FALSE(all.CreditOf("example.audio.rack_slide"));
    REQUIRE(all.Redo());
    CHECK_FALSE(all.CanRedo());
    CHECK(all.Find("example.audio.rack_slide"));

    // Not once something uses it, though that is only a draft or open.
    REQUIRE(content.Mine().Keep(KeptKind::Draft, "audio/sounds.json", {R"({"door": [{"sound": "example.audio.rack_slide"}]})", {}}));
    CHECK(all.UsesOf("example.audio.rack_slide") == std::vector<assets::Use>{{"audio/sounds.json", "door[0].sound"}});
    CHECK(CodeOf(all.Undo()) == ErrorCode::CannotPlace);
    REQUIRE(content.Mine().Drop(KeptKind::Draft, "audio/sounds.json"));
    const std::vector<Candidate> open{{"new.json", R"({"a": "example.audio.rack_slide"})"}};
    CHECK(CodeOf(all.Undo(open)) == ErrorCode::CannotPlace);
    CHECK(content.Has("audio/Rack_Slide.wav"));
    // Or a file that was saved and registered after this was opened.
    content.example.Write("latest.json", R"({"a": "example.audio.rack_slide"})");
    content.example.Change("asset_catalog.json", R"("assets": [)", R"("assets": [
  {"id": "example.latest", "type": "text", "path": "latest.json"},)");
    CHECK(CodeOf(all.Undo()) == ErrorCode::CannotPlace);
    CHECK(CodeOf(all.Remove(Need(all.Find("example.audio.rack_slide")))) == ErrorCode::CannotPlace);
    CHECK(content.Has("audio/Rack_Slide.wav"));
    content.example.Write("latest.json", "{}");
    REQUIRE(all.Follow(content.Game())); // the steps stay
    CHECK(all.Undo());
    CHECK_FALSE(content.Has("audio/Rack_Slide.wav"));
}

TEST_CASE("[assets] a name that cannot be used, is taken, or comes twice is said and brings nothing in") {
    const Content content("assets-names");
    Assets all = content.Open();
    const std::string wav = Wav(48000, 1, 16, 10);
    const std::string monster = content.Outside("怪物.wav", wav);
    CHECK(WordsOf(Need(all.LookAt("noise", monster)).checked.problems) == Said{"asset.needs_name"});
    CHECK(Need(all.LookAt("noise", monster, "growl")).path == "audio/growl.wav");
    CHECK(WordsOf(Need(all.LookAt("noise", monster, "../growl")).checked.problems) == Said{"asset.needs_name"});
    CHECK(WordsOf(Need(all.LookAt("noise", monster, std::string(200, 'a'))).checked.problems) == Said{"asset.id_too_long"});
    const Incoming taken = Need(all.LookAt("noise", content.Outside("CLICK.wav", wav)));
    CHECK(WordsOf(taken.checked.problems) == Said{"asset.name_taken"});
    CHECK(CodeOf(ImportOne(all, taken)) == ErrorCode::CannotPlace);

    // A file nobody registered: another one is not written over, the same is registered.
    content.example.Write("audio/lost.wav", wav);
    CHECK(WordsOf(Need(all.LookAt("noise", content.Outside("lost.wav", Wav(48000, 1, 16, 11)))).checked.problems) == Said{"asset.name_taken"});
    CHECK(WordsOf(Need(all.LookAt("noise", content.Outside("Lost.wav", wav))).checked.problems) == Said{"asset.name_taken"});
    CHECK(WordsOf(all.Check()) == Said{"asset.not_registered"});
    CHECK(ImportOne(all, Need(all.LookAt("noise", content.Outside("lost.wav", wav)))));
    CHECK(all.Check().empty());
    REQUIRE(all.Undo());
    CHECK(content.Has("audio/lost.wav")); // it was there before
    CHECK_FALSE(all.Find("example.audio.lost"));

    // Its name was free when it was looked at.
    const Incoming late = Need(all.LookAt("noise", monster, "late"));
    REQUIRE(ImportOne(all, late));
    CHECK(CodeOf(ImportOne(all, late)) == ErrorCode::CannotPlace);
    for (const std::string device : {"con", "PRN.wav", "aux", "COM1.old", "nul"}) {
        CHECK(WordsOf(Need(all.LookAt("noise", monster, device)).checked.problems) == Said{"asset.needs_name"});
    }

    std::vector<Incoming> two;
    for (const std::string name : {"Run", "run"}) two.push_back(Need(all.LookAt("noise", monster, name)));
    CHECK(CodeOf(all.Import("noise", two, kMine)) == ErrorCode::CannotPlace);
    two[1] = Need(all.LookAt("noise", monster, "walk"));
    for (const Credit& less : {Credit{}, Credit{"Aki", "CC0", {}}, Credit{"Aki", {}, "https://example.com"}}) {
        CHECK(CodeOf(all.Import("noise", two, less)) == ErrorCode::CannotPlace);
    }
    CHECK_FALSE(content.Has("audio/Run.wav"));
    CHECK(all.Import("noise", two, kMine));
    REQUIRE(all.Undo()); // both
    CHECK_FALSE(content.Has("audio/Run.wav"));
    CHECK_FALSE(content.Has("audio/walk.wav"));
    CHECK(CodeOf(all.LookAt("held_model", monster)) == ErrorCode::Unknown);
}

TEST_CASE("[assets] a picture is exchanged under its id, with those that are the same when that is asked for") {
    const Content content("assets-replace");
    const std::string catalog = content.At("asset_catalog.json");
    Assets all = content.Open();
    const assets::Asset bow = Need(all.Find("example.picture.bow"));
    const auto same = Need(all.SameAs(bow));
    REQUIRE(same.size() == 1);
    CHECK(same.front().id == "example.picture.axe.sheet");

    const Incoming larger = Need(all.LookAt(bow, content.Outside("new.png", Png(8, 2, 'b', Chunk("tEXt", "a")))));
    CHECK(WordsOf(larger.checked.problems) == Said{"asset.new_size"});
    REQUIRE(all.Replace(bow, larger));
    CHECK(content.At(bow.path) == Png(8, 2, 'b'));
    CHECK(content.At(same.front().path) == Png(4, 2, 'a'));
    CHECK(all.Replace(bow, larger)); // it is that one already
    REQUIRE(all.Undo());
    CHECK_FALSE(all.CanUndo());
    CHECK(content.At(bow.path) == Png(4, 2, 'a'));

    REQUIRE(all.Replace(bow, larger, same, kMine));
    CHECK(content.At(same.front().path) == Png(8, 2, 'b'));
    CHECK(all.CreditOf(same.front().id) == kMine);
    REQUIRE(all.Undo());
    CHECK(content.At(same.front().path) == Png(4, 2, 'a'));
    CHECK_FALSE(all.CreditOf(bow.id));
    CHECK(content.At("asset_catalog.json") == catalog);

    content.example.Write(same.front().path, Png(4, 2, 'c'));
    CHECK(CodeOf(all.Replace(bow, larger, same)) == ErrorCode::CannotPlace); // not the same any more
    REQUIRE(all.Replace(bow, larger));
    content.example.Write(bow.path, Png(4, 2, 'd'));
    CHECK(CodeOf(all.Undo()) == ErrorCode::ChangedOutside);
    CHECK(content.At(bow.path) == Png(4, 2, 'd'));
}

TEST_CASE("[assets] only what nothing uses is taken out, and it comes back as it was") {
    const Content content("assets-remove");
    content.example.Change("asset_catalog.json", R"("path": "audio/click.wav")", R"("path": "audio/click.wav", "settings": {"a": 1})");
    Assets all = content.Open();
    const assets::Asset click = Need(all.Find("example.audio.click"));
    CHECK(all.UsesOf(click.id) == std::vector<assets::Use>{{"audio/sounds.json", "door[0].sound"}});
    CHECK(CodeOf(all.Remove(click)) == ErrorCode::CannotPlace);
    content.example.Write("audio/sounds.json", R"({"door": ["example.audio.click)"); // it cannot be read, so it may use it
    CHECK(all.UsesOf(click.id) == std::vector<assets::Use>{{"audio/sounds.json", ""}});
    content.example.Write("audio/sounds.json", R"({"door": ["example.audio.click_2"]})");
    CHECK(all.UsesOf(click.id).empty());

    const std::string bytes = content.At(click.path);
    REQUIRE(all.Remove(click));
    CHECK_FALSE(content.Has(click.path));
    CHECK_FALSE(all.Find(click.id));
    REQUIRE(all.Undo());
    CHECK(content.At(click.path) == bytes);
    CHECK(content.At("asset_catalog.json").find(R"("settings": {"a": 1})") != std::string::npos);
    CHECK(CodeOf(all.Remove(Need(all.Find("example.picture.bow")))) == ErrorCode::Unknown); // its model has it

    // What is written beside it could not be put back.
    content.example.Change("asset_catalog.json", R"("settings": {"a": 1})", R"("settings": {"a": 1}, "note": "b")");
    REQUIRE(all.Follow(content.Game()));
    CHECK(CodeOf(all.Remove(click)) == ErrorCode::CannotPlace);
    CHECK(content.Has(click.path));
}

TEST_CASE("[assets] one whose file is gone can be replaced and taken out") {
    const Content content("assets-gone");
    content.example.Write("audio/sounds.json", "{}");
    Assets all = content.Open();
    const assets::Asset click = Need(all.Find("example.audio.click"));
    fs::remove(content.example.root / "content/audio/click.wav");
    CHECK(WordsOf(all.Check()) == Said{"asset.no_file"});
    const std::string wav = Wav(48000, 1, 16, 7);
    REQUIRE(all.Replace(click, Need(all.LookAt(click, content.Outside("click.wav", wav)))));
    CHECK(content.At(click.path) == wav);
    REQUIRE(all.Undo());
    CHECK_FALSE(content.Has(click.path));
    REQUIRE(all.Remove(click));
    CHECK_FALSE(all.Find(click.id));
}

TEST_CASE("[assets] a copy goes outside of the game, and over no file") {
    const Content content("assets-export");
    const Assets all = content.Open();
    const assets::Asset click = Need(all.Find("example.audio.click"));
    REQUIRE(all.Export(click, Utf8(content.outside / "mine.wav")));
    CHECK(ReadFile(content.outside / "mine.wav") == content.At(click.path));
    CHECK(CodeOf(all.Export(click, Utf8(content.outside / "mine.wav"))) == ErrorCode::CannotPlace);
    CHECK(CodeOf(all.Export(click, Utf8(content.example.root / "content/audio/copy.wav"))) == ErrorCode::CannotPlace);
    CHECK_FALSE(content.Has("audio/copy.wav"));
}

TEST_CASE("[assets] what is wrong with the files there is said, and with a base only of those that are new") {
    const Content content("assets-check");
    const fs::path base = WorkFolder("assets-check-base");
    fs::copy(content.example.root / "content", base, fs::copy_options::recursive);
    CHECK(content.Open().Check().empty());
    CHECK(content.Open().CheckAll(Utf8(base)).empty());
    CHECK(content.Open().CheckAll({}).size() >= 3); // nobody made them

    content.example.Write("audio/click.wav", Wav(44100, 1, 16, 10));
    content.example.Write("weapons/bow/held/pictures/Sheet.png", Png(4, 2, 'a', Chunk("tEXt", "a")));
    content.example.Write("weapons/bow/held/bow.blend", "with its animation");
    content.example.Write("_editor/drafts/audio/click.wav", "a draft");
    content.example.Write("maps-src/town.json", "{}");
    fs::remove(content.example.root / "content/weapons/axe/held/pictures/Sheet.png");
    std::string named = Wav(48000, 1, 16, 10) + "LIST"; // the game goes past it
    Put(named, 4, 4);
    content.example.Write("audio/named.wav", named + "Mika");
    content.example.Change("asset_catalog.json", R"("assets": [)", R"("assets": [
  {"id": "example.audio.named", "type": "sound", "path": "audio/named.wav"},)");
    std::vector<std::string> said;
    for (const Problem& one : content.Open().CheckAll(Utf8(base))) said.push_back(one.path + " " + std::get<Phrase>(one.message).word);
    CHECK(said == Said{"weapons/axe/held/pictures/Sheet.png asset.no_file", "weapons/bow/held/bow.blend asset.not_registered",
                       "audio/named.wav asset.no_credit", "audio/named.wav asset.has_extras", "audio/click.wav asset.no_credit", "audio/click.wav asset.not_as_played",
                       "weapons/bow/held/pictures/Sheet.png asset.no_credit", "weapons/bow/held/pictures/Sheet.png asset.has_extras"});
}

TEST_CASE("[assets] of files that are right only who made them is asked, and one that is broken is said once") {
    const Content content("assets-check-each");
    const auto said = [&] {
        std::vector<std::string> all;
        for (const Problem& one : content.Open().CheckAll({})) {
            const std::string word = std::get<Phrase>(one.message).word;
            if (word != "asset.not_registered") all.push_back(one.path + " " + word); // the example registers none of its data
        }
        return all;
    };
    const std::string bow = "weapons/bow/held/pictures/Sheet.png";
    const std::string axe = "weapons/axe/held/pictures/Sheet.png";
    CHECK(said() == Said{"audio/click.wav asset.no_credit", bow + " asset.no_credit", axe + " asset.no_credit"});
    content.example.Write(bow, "\xFF\xD8\xFF\xE0 and so on");
    CHECK(said() == Said{"audio/click.wav asset.no_credit", bow + " asset.no_credit", bow + " asset.is_jpeg", axe + " asset.no_credit"});
}

TEST_CASE("[assets] the game that is followed is the one that was read last, and one that cannot be read changes nothing") {
    const Content content("assets-follow");
    const fs::path description = content.example.root / "editor/description.json";
    const std::string written = ReadFile(description);
    const std::string file = content.Outside("rack.wav", Wav(48000, 1, 16, 10));
    Assets all = content.Open();
    std::string changed = written;
    WriteFile(description, changed.replace(changed.find(R"("name": "noise")"), 15, R"("name": "din")"));
    const auto later = content.Game();
    const std::string catalog = content.At("asset_catalog.json");
    content.example.Write("asset_catalog.json", "{");
    CHECK_FALSE(all.Follow(later));
    CHECK(all.LookAt("noise", file));
    CHECK(CodeOf(all.LookAt("din", file)) == ErrorCode::Unknown);
    content.example.Write("asset_catalog.json", catalog);
    REQUIRE(all.Follow(later));
    CHECK(all.LookAt("din", file));
    CHECK(CodeOf(all.LookAt("noise", file)) == ErrorCode::Unknown);
}

TEST_CASE("[assets] none comes in or goes out of a kind nothing can be added to") {
    const Content content("assets-fixed-kind");
    const fs::path description = content.example.root / "editor/description.json";
    std::string text = ReadFile(description);
    WriteFile(description, text.replace(text.find(R"("name": "noise",)"), 16, R"("name": "noise", "new": false,)"));
    content.example.Write("audio/sounds.json", "{}"); // nothing uses it
    Assets all = content.Open();
    CHECK(CodeOf(all.LookAt("noise", content.Outside("rack.wav", Wav(48000, 1, 16, 10)))) == ErrorCode::Unknown);
    CHECK(CodeOf(all.Remove(Need(all.Find("example.audio.click")))) == ErrorCode::Unknown);
    CHECK(content.Has("audio/click.wav"));
}

TEST_CASE("[assets] an id is taken wherever its file is, a place under whatever id, and a picture's place has pictures only") {
    const Content content("assets-taken");
    content.example.Change("asset_catalog.json", R"("version": 1, "assets": [)", R"("version": 1, "assets": [
  {"id": "example.audio.horn", "type": "sound", "path": "old/horn.wav"},
  {"id": "example.other", "type": "text", "path": "audio/rack.wav"},
  {"id": "example.picture.note", "type": "text", "path": "weapons/bow/held/pictures/note.png"},)");
    const Assets all = content.Open();
    for (const std::string name : {"horn.wav", "rack.wav"}) {
        CHECK(WordsOf(Need(all.LookAt("noise", content.Outside(name, Wav(48000, 1, 16, 10)))).checked.problems) == Said{"asset.name_taken"});
    }
    CHECK(CodeOf(all.Find("example.picture.note")) == ErrorCode::Unknown);
}

TEST_CASE("[assets] what is put in a picture's place is right and for that place, and who made it stays when nobody is said") {
    const Content content("assets-replace-right");
    Assets all = content.Open();
    const assets::Asset bow = Need(all.Find("example.picture.bow"));
    const assets::Asset axe = Need(all.Find("example.picture.axe.sheet"));
    const Incoming right = Need(all.LookAt(bow, content.Outside("b.png", Png(4, 2, 'b'))));
    CHECK(CodeOf(all.Replace(axe, right)) == ErrorCode::CannotPlace);
    CHECK(CodeOf(all.Replace(bow, Need(all.LookAt(bow, content.Outside("c.png", "\xFF\xD8\xFF\xE0 and so on"))))) == ErrorCode::CannotPlace);
    CHECK((content.At(bow.path) == Png(4, 2, 'a') && content.At(axe.path) == Png(4, 2, 'a')));

    REQUIRE(all.Replace(bow, right, {}, kMine));
    REQUIRE(all.Replace(bow, Need(all.LookAt(bow, content.Outside("d.png", Png(4, 2, 'd'))))));
    CHECK(content.At(bow.path) == Png(4, 2, 'd'));
    CHECK(all.CreditOf(bow.id) == kMine);

    fs::remove(content.example.root / "content" / bow.path);
    const Incoming again = Need(all.LookAt(bow, content.Outside("e.png", Png(8, 2, 'e')))); // no size to tell it from
    CHECK(again.checked.problems.empty());
    REQUIRE(all.Replace(bow, again));
    CHECK(content.At(bow.path) == Png(8, 2, 'e'));
}

TEST_CASE("[assets] a draft that cannot be read uses what it names") {
    const Content content("assets-broken-draft");
    content.example.Write("audio/sounds.json", "{}");
    Assets all = content.Open();
    REQUIRE(content.Mine().Keep(KeptKind::Draft, "audio/sounds.json", {"{}", {}}));
    CHECK(all.UsesOf("example.audio.click").empty());
    WriteFile(content.Mine().PathOf(KeptKind::Draft, "audio/sounds.json"), R"({"door": "example.audio.click")");
    CHECK(all.UsesOf("example.audio.click") == std::vector<assets::Use>{{"audio/sounds.json", ""}});
    CHECK(CodeOf(all.Remove(Need(all.Find("example.audio.click")))) == ErrorCode::CannotPlace);
}

TEST_CASE("[assets] the command line does each, and its exit status says how it went") {
    const Content content("assets-commands");
    const auto run = [&](std::vector<std::string> words) {
        words.insert(words.begin() + 1, Utf8(content.example.root));
        std::ostringstream out;
        std::ostringstream err;
        const int status = assets::RunCommand(words, content.user, out, err);
        return std::pair(status, out.str() + err.str());
    };
    const std::string file = content.Outside("step.wav", Wav(48000, 1, 16, 10));
    CHECK(run({"assets.import", "noise", file}).first == 2); // who made it?
    CHECK(run({"assets.import", "noise", file, "--made-by", "Mika"}).first == 0);
    CHECK(run({"assets.list", "--kind", "noise"}).second == "example.audio.click noise audio/click.wav\nexample.audio.step noise audio/step.wav\n");
    CHECK(run({"assets.import", "noise", file, "--made-by", "Mika"}).first == 5);
    CHECK(run({"assets.uses", "example.audio.click"}).second == "audio/sounds.json door[0].sound\n");
    CHECK(run({"assets.delete", "example.audio.click"}).first == 4);
    CHECK(run({"assets.export", "example.audio.step", Utf8(content.outside / "copy.wav")}).first == 0);
    CHECK(run({"assets.delete", "example.audio.step"}).first == 0);
    CHECK(run({"assets.replace", "example.picture.bow", content.Outside("b.png", Png(4, 2, 'b')), "--same"}).first == 0);
    CHECK(content.At("weapons/axe/held/pictures/Sheet.png") == Png(4, 2, 'b'));
    CHECK(run({"assets.check", "--base", Utf8(content.example.root / "content")}).first == 0);
}

TEST_CASE("[assets] a model is measured as it stands, and its pictures are found from its place") {
    const auto model = Need(assets::ReadModel(Fbx("../pictures/Sheet.png"), "weapons/bow/held/models/Bow.fbx"));
    CHECK(model.bounds.maximum.y - model.bounds.minimum.y == doctest::Approx(2));
    CHECK(model.bounds.maximum.x - model.bounds.minimum.x == doctest::Approx(1));
    CHECK(model.triangles == 1);
    CHECK(model.bones == 0);
    CHECK(model.pictures == Said{"weapons/bow/held/pictures/Sheet.png"});
    CHECK(CodeOf(assets::ReadModel("no model", "a.fbx")) == ErrorCode::InvalidFormat);
    CHECK(Need(assets::ReadPicture(Png(3, 2, 'z')))->Width() == 3);
    CHECK(CodeOf(assets::ReadPicture("GIF89a")) == ErrorCode::InvalidFormat);
}

TEST_CASE("[assets] the wave of a sound has the least and the most of each part, also of one shorter than the parts") {
    const auto wave = assets::WaveOf(Need(assets::ReadSound(Wav(48000, 1, 16, 128))), 2); // twice from -0.5 to nearly 0.5
    REQUIRE(wave.size() == 2);
    for (const assets::WavePart& part : wave) {
        CHECK(part.low == doctest::Approx(-0.5).epsilon(0.01));
        CHECK(part.high == doctest::Approx(0.484).epsilon(0.01));
    }
    // A part of it alone.
    const auto sound = Need(assets::ReadSound(Wav(48000, 1, 16, 128)));
    const auto low = assets::WaveOf(sound, 1, 0, 0.25);
    const auto high = assets::WaveOf(sound, 1, 0.25, 0.5);
    REQUIRE((low.size() == 1 && high.size() == 1));
    CHECK((low[0].low == doctest::Approx(-0.5).epsilon(0.01) && low[0].high < 0.01));
    CHECK((high[0].low > -0.01 && high[0].high == doctest::Approx(0.484).epsilon(0.01)));
    const auto brief = assets::WaveOf(Need(assets::ReadSound(Wav(48000, 1, 16, 2))), 5);
    REQUIRE(brief.size() == 5);
    CHECK(brief.front().low == brief.front().high);
}

TEST_CASE("[assets] a clip moves the nodes of its names; on a model that has none of them it is not seen") {
    const auto clips = Need(assets::ReadClips(FbxClip("Load", "Face", 2)));
    REQUIRE(clips->clips.size() == 1);
    CHECK(clips->clips[0].duration == doctest::Approx(2));
    const auto model = Need(assets::ReadModel(Fbx("a.png"), "b.fbx"));
    const auto on = assets::ClipOn(*clips, clips->clips[0], *model.model);
    REQUIRE(on);
    const auto rightAt = [&](const double seconds) {
        return -assets::BoundsOf(*model.model, assets::PoseOf(*model.model, &*on, seconds, GYO::Engine::Model::Wrap::Clamp)).maximum.x; // the file's right is -X
    };
    CHECK(rightAt(0) == doctest::Approx(0));
    CHECK(rightAt(1.5) == doctest::Approx(1.5));
    // A part that the clip does not name hangs on one that it does.
    auto parts = *model.model;
    parts.nodes.push_back({.name = "Part", .parent = parts.meshes[0].node});
    parts.meshes[0].node = static_cast<std::uint32_t>(parts.nodes.size() - 1);
    const auto onParts = assets::ClipOn(*clips, clips->clips[0], parts);
    REQUIRE(onParts);
    CHECK(assets::BoundsOf(parts, assets::PoseOf(parts, &*onParts, 1.5, GYO::Engine::Model::Wrap::Clamp)).maximum.x == doctest::Approx(-1.5));
    // One that stands elsewhere goes on from there; with others it is where the clip's file has it, also when it is not moved.
    auto apart = *model.model;
    apart.nodes[apart.meshes[0].node].rest.translation.x += 5;
    auto still = clips->clips[0];
    still.tracks.clear();
    const auto placeOf = [&](const GYO::Engine::Model::AnimationClip& clip, const bool isTogether) {
        const auto laid = assets::ClipOn(*clips, clip, apart, isTogether);
        REQUIRE(laid);
        return assets::BoundsOf(apart, assets::PoseOf(apart, &*laid, 1.5, GYO::Engine::Model::Wrap::Clamp)).maximum.x;
    };
    CHECK(placeOf(clips->clips[0], false) == doctest::Approx(3.5));
    CHECK(placeOf(clips->clips[0], true) == doctest::Approx(-1.5));
    CHECK(placeOf(still, false) == doctest::Approx(5));
    CHECK(placeOf(still, true) == doctest::Approx(0));
    const auto other = Need(assets::ReadClips(FbxClip("Load", "Another", 2)));
    CHECK_FALSE(assets::ClipOn(*other, other->clips[0], *model.model));
    CHECK(CodeOf(assets::ReadClips(Fbx("a.png"))) == ErrorCode::InvalidFormat);
}

TEST_CASE("[assets] the moments of a clip are in the order they come, after those of no clip that the game has it for") {
    AssetKind kind;
    kind.markers.emplace().events.emplace_back().event = "load";
    AssetEvent& fire = kind.sounds.emplace().events.emplace_back();
    fire.event = "fire";
    fire.at = "Shoot";
    const assets::SoundingTexts texts{
        R"({"clips": [{"model_asset_id": "b", "clip": "Load", "events": [{"seconds": 9, "event": "load"}]},
                      {"model_asset_id": "a", "clip": "Load", "events": [{"seconds": 2, "event": "load"}, {"seconds": 1.5, "event": "slide"}]}]})",
        R"({"events": {"slide": {"sound_asset_id": "s", "sync_seconds": 0.25, "gain": 2, "group": "effects"}}})", "{}"};
    const auto moments = assets::MomentsOf(kind, texts, "a", "Load", {"clips.Reload.model"});
    REQUIRE(moments.size() == 2);
    CHECK((moments[0].event == "slide" && moments[0].place == "clips[1].events[1]" && moments[0].known == nullptr));
    REQUIRE(moments[0].sound);
    CHECK((moments[0].sound->id == "s" && moments[0].sound->sync == 0.25 && moments[0].sound->gain == 2 && moments[0].sound->group == "effects"));
    CHECK((moments[1].seconds == 2 && moments[1].known == &kind.markers->events[0] && !moments[1].sound));
    const auto shot = assets::MomentsOf(kind, texts, "a", "Another", {"clips.Shoot[1].model"});
    REQUIRE(shot.size() == 1);
    CHECK((shot[0].event == "fire" && shot[0].place.empty()));
    CHECK(assets::MomentsOf(kind, {"{", "[]", ""}, "a", "Load", {}).empty());
}

namespace {

const std::string kAxe = "weapons/axe/held/";
const std::string kAxeHeld = R"({"clips": {"Shoot": "example.clip.axe.swing"}})";

// The axe has a clip of two seconds, and nothing that sounds.
struct Silent final {
    explicit Silent(const std::string& name) : content(name) {
        content.example.Write(kAxe + "axe_held.json", kAxeHeld);
        content.example.Write(kAxe + "clips/Swing.fbx", FbxClip("Swing", "Face", 2));
        content.example.Change("asset_catalog.json", R"("assets": [)", R"("assets": [
  {"id": "example.held.axe", "type": "text", "path": "weapons/axe/held/axe_held.json"},
  {"id": "example.clip.axe.swing", "type": "model", "path": "weapons/axe/held/clips/Swing.fbx"},)");
        project = content.Game();
        files = project->description.SoundingWith(kAxe + "axe_held.json");
        REQUIRE(files);
        const auto kind = std::ranges::find(project->description.assets, "held_clip", &AssetKind::name);
        of.emplace(assets::ClipPlace{&*kind, *files, "example.clip.axe.swing", "Swing"});
    }
    [[nodiscard]] std::vector<assets::Moment> Moments(const assets::SoundingTexts& texts) const {
        return assets::MomentsOf(*of->kind, texts, of->model, of->clip, {"clips.Shoot"});
    }
    // All of it goes to the end; the game says that it does not read these files.
    void Save(assets::Soundings& all) const {
        SharedSave save(project, content.Mine(), [](const std::shared_ptr<const Project>& of, const Workspace& mine, const std::vector<SaveRequest>& requests, const PendingSave::Ask& ask) {
            return data::PlanSave(of, mine, requests, assets::Checking(of, ask));
        });
        const std::array<Savable*, 1> parts{&all};
        const auto ask = [](const std::vector<Candidate>& candidates) {
            CheckAnswer answer;
            for (const Candidate& one : candidates) answer.unlisted.push_back(one.path);
            return Result<CheckAnswer>(std::move(answer));
        };
        REQUIRE(save.Begin(parts, ask, SharedSave::Clock::now()));
        while (!save.Poll(parts, SharedSave::Clock::now())) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    Content content;
    std::shared_ptr<const Project> project;
    std::optional<SoundingFiles> files;
    std::optional<assets::ClipPlace> of;
};

} // namespace

TEST_CASE("[assets] one sound at two moments is two that are changed each alone; what the game knows keeps its moment") {
    const Silent axe("sounding-edits");
    const assets::SoundAt click{"example.audio.click", 0.25, 1, "effects"};
    const auto edited = [&](assets::SoundingTexts from, const auto& change) {
        assets::SoundingEdit edit(*axe.of, std::move(from));
        change(edit);
        return Need(std::move(edit).Done());
    };
    auto texts = edited({{}, {}, kAxeHeld}, [&](auto& edit) { edit.AddSound(1.5, click).AddSound(0.5, click).AddMarker(1, "load").SetSound("load", click).SetSound("fire", click); });
    auto moments = axe.Moments(texts);
    REQUIRE(moments.size() == 4);
    CHECK((moments[0].event == "fire" && moments[1].event == "click_2" && moments[2].event == "load" && moments[3].event == "click"));
    const assets::SoundAt louder{"example.audio.click", 0.1, 2.5, "effects"};
    texts = edited(texts, [&](auto& edit) { edit.SetSound("click_2", louder).MoveTo(moments[1], 0.75125); });
    moments = axe.Moments(texts);
    CHECK((moments[1].seconds == doctest::Approx(0.751) && moments[1].sound->gain == 2.5 && moments[1].sound->sync == doctest::Approx(0.1)));
    CHECK((moments[3].seconds == 1.5 && moments[3].sound->gain == 1 && moments[3].sound->sync == 0.25));
    // One's own moment goes with its sound; one of the game stays, until it is taken itself.
    texts = edited(texts, [&](auto& edit) { edit.TakeSound(moments[2]); });
    texts = edited(texts, [&](auto& edit) { edit.TakeSound(axe.Moments(texts)[1]); });
    texts = edited(texts, [&](auto& edit) { edit.TakeSound(axe.Moments(texts)[0]); });
    moments = axe.Moments(texts);
    REQUIRE(moments.size() == 3);
    CHECK((moments[0].event == "fire" && !moments[0].sound && moments[1].event == "load" && !moments[1].sound && moments[2].event == "click" && moments[2].sound));
    texts = edited(texts, [&](auto& edit) { edit.TakeMarker(moments[1]); });
    CHECK(axe.Moments(texts).size() == 2);

    assets::SoundingEdit broken(*axe.of, {"{", {}, kAxeHeld});
    broken.AddSound(1, click);
    CHECK_FALSE(std::move(broken).Done());
}

TEST_CASE("[assets] the first sound of a set brings its files, their registrations and their names; a step back takes all of them again") {
    const Silent axe("sounding-first");
    const std::string catalog = axe.content.At("asset_catalog.json");
    assets::Soundings all(axe.project, axe.content.Mine());
    auto texts = Need(all.Read(*axe.files));
    CHECK_FALSE((texts.markers || texts.sounds));
    CHECK(all.WhereKept() == KeptIn::File);
    all.Change(*axe.files, Need(std::move(assets::SoundingEdit(*axe.of, texts).AddSound(1.5, {"example.audio.click", 0, 1, "effects"})).Done()));
    CHECK(all.WhereKept() == KeptIn::Nowhere);
    CHECK(all.Changed().size() == 3);
    axe.Save(all);
    CHECK(all.Wrong().empty());
    CHECK(all.WhereKept() == KeptIn::File);
    CHECK(axe.content.At(kAxe + "events.json").find("\"example.clip.axe.swing\"") != std::string::npos);
    CHECK(axe.content.At(kAxe + "sounds.json").find("\"example.audio.click\"") != std::string::npos);
    for (const std::string id : {"example.events.axe", "example.sounds.axe"}) {
        CHECK(axe.content.At("asset_catalog.json").find('"' + id + '"') != std::string::npos);
        CHECK(axe.content.At(kAxe + "axe_held.json").find('"' + id + '"') != std::string::npos);
    }
    const auto content = Need(Asset::ReadContent(axe.project->content));
    assets::ClipLengths lengths;
    CHECK(assets::CheckSounding(*axe.project, content, *axe.files, {}, lengths).empty());
    // A clip that has become shorter is read again.
    const std::string swing = axe.content.At(kAxe + "clips/Swing.fbx");
    axe.content.example.Write(kAxe + "clips/Swing.fbx", FbxClip("Swing", "Face", 1));
    CHECK(WordsOf(assets::CheckSounding(*axe.project, content, *axe.files, {}, lengths)) == Said{"sounding.beyond"});
    axe.content.example.Write(kAxe + "clips/Swing.fbx", swing);

    REQUIRE(all.CanUndo(axe.files->from));
    all.Undo(axe.files->from);
    CHECK_FALSE(all.CanUndo(axe.files->from));
    CHECK(all.WhereKept() == KeptIn::Nowhere);
    axe.Save(all);
    CHECK(all.WhereKept() == KeptIn::File);
    CHECK_FALSE(axe.content.Has(kAxe + "events.json"));
    CHECK_FALSE(axe.content.Has(kAxe + "sounds.json"));
    CHECK(axe.content.At(kAxe + "axe_held.json") == kAxeHeld);
    CHECK(axe.content.At("asset_catalog.json").find("example.events.axe") == std::string::npos);
    CHECK(Need(Asset::ReadContent(axe.project->content)).catalogs.front().assets.size() == 6);

    all.Redo(axe.files->from);
    axe.Save(all);
    CHECK(axe.content.Has(kAxe + "sounds.json"));
}

TEST_CASE("[assets] what the game would stop at stays a draft, all three files of it, and is taken up again") {
    const Silent axe("sounding-wrong");
    {
        assets::Soundings all(axe.project, axe.content.Mine());
        const auto texts = Need(all.Read(*axe.files));
        all.Change(*axe.files, Need(std::move(assets::SoundingEdit(*axe.of, texts).AddSound(2.5, {"example.audio.click", 0, 1, "effects"})).Done()));
        axe.Save(all);
        CHECK(all.WhereKept() == KeptIn::Draft);
        const auto wrong = all.Wrong();
        CHECK(std::ranges::any_of(wrong, [](const Problem& one) { return std::get<Phrase>(one.message).word == "sounding.beyond"; }));
        CHECK_FALSE(axe.content.Has(kAxe + "events.json"));
        CHECK(axe.content.At(kAxe + "axe_held.json") == kAxeHeld);
    }
    assets::Soundings all(axe.project, axe.content.Mine());
    CHECK(all.WhereKept() == KeptIn::Draft);
    CHECK(axe.Moments(Need(all.Read(*axe.files))).back().seconds == 2.5);

    const auto content = Need(Asset::ReadContent(axe.project->content));
    const std::string clip = R"({"model_asset_id": "example.clip.axe.swing", "clip": )";
    assets::ClipLengths lengths;
    const std::vector<Candidate> both{
        {kAxe + "events.json", R"({"version": 2, "clips": [)" + clip + R"("Other", "events": []}, )" + clip + R"("Swing", "events": [{"seconds": -1, "event": "a"}, {"seconds": 2, "event": "b"}, {"seconds": 1}]}]})"},
        {kAxe + "sounds.json", R"({"version": 2, "events": {
            "a": {"sound_asset_id": "example.held.axe", "gain": 1, "group": "effects"}, "b": {"sound_asset_id": "example.audio.click", "gain": 4.5, "group": "effects"},
            "c": {"sound_asset_id": "example.audio.click", "gain": 4, "group": "music"}, "d": {"sound_asset_id": "example.audio.click", "sync_seconds": -0.1, "gain": 0, "group": "effects"}, "e": 1}})"}};
    CHECK(WordsOf(assets::CheckSounding(*axe.project, content, *axe.files, both, lengths)) ==
          Said{"sounding.no_clip", "sounding.beyond", "sounding.unread", "sounding.no_sound", "sounding.bad_gain", "sounding.no_group", "sounding.bad_sync", "sounding.unread"});
    CHECK(WordsOf(assets::CheckSounding(*axe.project, content, *axe.files, {{kAxe + "events.json", R"({"version": 1})"}, {kAxe + "sounds.json", "{"}}, lengths)) ==
          Said{"sounding.unread", "sounding.unread"});

    // As when the save stopped after the first of them: what is written already is no other's.
    axe.content.example.Write(kAxe + "sounds.json", Need(all.Read(*axe.files)).sounds.value());
    CHECK(assets::Soundings(axe.project, axe.content.Mine()).WhereKept() == KeptIn::Draft);
    fs::remove(axe.content.example.root / (kAxe + "sounds.json"));

    // Of a file that others have changed since, all three are put aside; one that cannot be read stays where it is.
    const Workspace mine = axe.content.Mine();
    axe.content.example.Write(kAxe + "axe_held.json", std::string(kAxeHeld) + "\n");
    assets::Soundings later(axe.project, mine);
    CHECK(later.WhereKept() == KeptIn::File);
    CHECK(later.Wrong().size() == 3);
    CHECK(mine.AllOf(KeptKind::Draft).empty());
    CHECK(mine.AllOf(KeptKind::SetAside).size() == 3);
    axe.content.example.Write("_editor/drafts/" + kAxe + "sounds.json", "{");
    assets::Soundings last(axe.project, mine);
    CHECK_FALSE(last.Read(*axe.files));
    CHECK(last.BeginSave());
    CHECK(mine.AllOf(KeptKind::Draft).size() == 1);
}

TEST_CASE("[assets] a save that stopped before it registered what it wrote goes to its end the next time") {
    const Silent axe("sounding-stopped");
    const assets::SoundingTexts texts = Need(std::move(assets::SoundingEdit(*axe.of, {{}, {}, kAxeHeld}).AddSound(1.5, {"example.audio.click", 0, 1, "effects"})).Done());
    axe.content.example.Write(kAxe + "events.json", *texts.markers);
    axe.content.example.Write(kAxe + "sounds.json", *texts.sounds);
    REQUIRE(axe.content.Mine().Keep(KeptKind::Draft, axe.files->from, {texts.from, VersionOf(kAxeHeld)}));
    assets::Soundings all(axe.project, axe.content.Mine());
    REQUIRE(all.WhereKept() == KeptIn::Draft);
    axe.Save(all);
    CHECK(all.WhereKept() == KeptIn::File);
    CHECK(axe.content.At(axe.files->from) == texts.from);
    for (const std::string id : {"example.events.axe", "example.sounds.axe"}) CHECK(axe.content.At("asset_catalog.json").find('"' + id + '"') != std::string::npos);
}

TEST_CASE("[assets] a sound is loudest where it is farthest from nothing, whichever way") {
    CHECK(assets::LoudestOf(Need(assets::ReadSound(Wav(48000, 1, 16, 128)))) == 0);
    std::vector<std::int16_t> samples(9600);
    samples[2 * 1200] = 900;
    samples[2 * 2400 + 1] = -901;
    CHECK(assets::LoudestOf(Need(Audio::Clip::Make(std::move(samples), 2, 48000))) == doctest::Approx(0.05));
}

// ---- models

namespace {

const std::string kSkin = "../pictures/Skin.png";
const std::string kMawModel = "beasts/maw/models/Maw.fbx";
const std::string kMawSkin = "beasts/maw/pictures/Skin.png";

// The content with a kind of models that are brought in, and a folder outside with one and its picture.
struct Beasts final {
    explicit Beasts(const std::string& name) : content(name) {
        const fs::path description = content.example.root / "editor/description.json";
        WriteFile(description, WithBeasts(ReadFile(description)));
        file = content.Outside("Maw/models/Maw.fbx", Fbx(kSkin));
        content.Outside("Maw/pictures/Skin.png", Png(4, 2, 's'));
    }
    AssetKind Kind() const { return *std::ranges::find(content.Game()->description.assets, "beast_model", &AssetKind::name); }
    Said Wrong(const std::string& fbx) const { return WordsOf(assets::CheckModel(fbx, Kind(), "maw", kMawModel).problems); }
    void Bring(Assets& all) const {
        std::vector<Incoming> one{Need(all.LookAt("beast_model", file, "maw"))};
        REQUIRE(all.Import("beast_model", std::move(one), kMine));
    }

    Content content;
    std::string file;
};

// The phrase of the only problem there is.
Phrase OnlyOf(const Problems& problems) {
    REQUIRE(problems.size() == 1);
    return std::get<Phrase>(problems.front().message);
}

} // namespace

TEST_CASE("[assets] what is wrong with a model is said in the words of its kind's rules, and a good one names its pictures") {
    const Beasts beasts("assets-model-rules");
    const auto good = assets::CheckModel(Fbx(kSkin), beasts.Kind(), "maw", kMawModel);
    CHECK(WordsOf(good.problems).empty());
    CHECK(good.bytes == Fbx(kSkin));
    REQUIRE(good.pictures.size() == 1);
    CHECK((good.pictures[0].written == kSkin && good.pictures[0].path == kMawSkin && good.model->paths == 0));
    CHECK(beasts.Wrong("RIFF") == Said{"asset.not_fbx"});

    const auto with = [&](const std::string& from, const std::string& to) { return Swapped(Fbx(kSkin), from, to); };
    const std::string scaled = with("Model: 2, \"Model::Face\", \"Mesh\" {", R"(Model: 2, "Model::Face", "Mesh" {
		Properties70:  {
			P: "Lcl Scaling", "Lcl Scaling", "", "A",1.5,1.5,1.5
		})");
    CHECK(OnlyOf(assets::CheckModel(scaled, beasts.Kind(), "maw", kMawModel).problems) == Phrase{"asset.scaled", {{"node", "Face"}, {"scale", "1.5"}, {"more", "0"}}});
    // A camera beside it is not what has to be put right.
    const std::string filmed = Swapped(Swapped(scaled, "Model: 2,", R"(Model: 7, "Model::Camera", "Null" {
		Properties70:  {
			P: "Lcl Scaling", "Lcl Scaling", "", "A",100,100,100
		}
	}
	Model: 2,)"), "C: \"OO\",2,0", "C: \"OO\",7,0\n\tC: \"OO\",2,0");
    CHECK(OnlyOf(assets::CheckModel(filmed, beasts.Kind(), "maw", kMawModel).problems) == Phrase{"asset.scaled_more", {{"node", "Face"}, {"scale", "1.5"}, {"more", "1"}}});
    AssetKind loose = beasts.Kind();
    loose.rules = {};
    CHECK(WordsOf(assets::CheckModel(scaled, loose, "maw", kMawModel).problems).empty());
    loose.rules.hasBones = true;
    loose.rules.nodes = {{"tail", LocalText{"尾", "No tail"}}, {"Face", LocalText{"顔", "No face"}}};
    const auto bare = assets::CheckModel(Fbx(kSkin), loose, "maw", kMawModel).problems;
    REQUIRE(bare.size() == 2);
    CHECK(std::get<Phrase>(bare[0].message).word == "asset.no_bones");
    CHECK((std::get<LocalText>(bare[1].message).en == "No tail" && bare[1].severity == Severity::Warning));

    const Said moving = WordsOf(assets::CheckModel(FbxClip("Walk", "Face", 1), AssetKind{}, {}, kMawModel).problems);
    CHECK(moving == Said{"asset.animated"});
    CHECK(OnlyOf(assets::CheckModel(Fbx("tex/Skin.png"), beasts.Kind(), "maw", kMawModel).problems) == Phrase{"asset.picture_place", {{"at", "tex/Skin.png"}, {"model", "models/Maw.fbx"}, {"to", "pictures/Skin.png"}}});
    CHECK(beasts.Wrong(FbxOfTwo("tex/Skin.png", "tex/Skin.png")) == Said{"asset.picture_place"}); // once
    const auto windows = assets::CheckModel(Fbx("..\\pictures\\Skin.png"), beasts.Kind(), "maw", kMawModel);
    CHECK(WordsOf(windows.problems).empty());
    CHECK((windows.model && windows.pictures.size() == 1 && windows.pictures[0].path == kMawSkin));
    const std::string normals = Swapped(with("Texture: 4,", "Texture: 5, \"Texture::Bumps\", \"\" {\n\t\tRelativeFilename: \"../pictures/Bumps.png\"\n\t}\n\tTexture: 4,"),
                                        "C: \"OP\",4,3, \"DiffuseColor\"", "C: \"OP\",4,3, \"DiffuseColor\"\n\tC: \"OP\",5,3, \"NormalMap\"");
    CHECK(OnlyOf(assets::CheckModel(normals, beasts.Kind(), "maw", kMawModel).problems) == Phrase{"asset.other_picture", {{"file", "Bumps.png"}}});
    const std::string inside = Swapped(with("Texture: 4,", "Video: 6, \"Video::Sheet\", \"Clip\" {\n\t\tType: \"Clip\"\n\t\tRelativeFilename: \"" + kSkin + "\"\n\t\tContent: , \"iVBORw0KGgo=\"\n\t}\n\tTexture: 4,"),
                                       "C: \"OP\",4,3, \"DiffuseColor\"", "C: \"OP\",4,3, \"DiffuseColor\"\n\tC: \"OO\",6,4");
    CHECK(OnlyOf(assets::CheckModel(inside, beasts.Kind(), "maw", kMawModel).problems) == Phrase{"asset.embedded", {{"file", "Skin.png"}}});
    CHECK(beasts.Wrong(Swapped(FbxOfTwo(kSkin, kSkin), "OtherFace\", \"Mesh\" {\n\t\tVersion", "Face\", \"Mesh\" {\n\t\tVersion")) == Said{"asset.node_twice"});
    const auto high = assets::CheckModel(with("a: 0,0,0,1,0,0,0,2,0", "a: 0,0.5,0,1,0.5,0,0,2,0"), beasts.Kind(), "maw", kMawModel).problems;
    CHECK((OnlyOf(high) == Phrase{"asset.off_ground", {{"height", "0.5"}}} && high[0].severity == Severity::Warning));
}

TEST_CASE("[assets] the places on a computer go from a model, which is as long and the same after it; a name with the user's is for the author to change") {
    const Beasts beasts("assets-model-paths");
    const std::string made = Swapped(Fbx(kSkin), "FileName: \"" + kSkin, "FileName: \"C:\\Users\\mika\\Maw\\Skin.png");
    const auto checked = assets::CheckModel(Swapped(made, "FBXHeaderExtension:", "; by mika\nFBXHeaderExtension:"), beasts.Kind(), "maw", kMawModel);
    CHECK(WordsOf(checked.problems).empty());
    CHECK(checked.model->paths == 2);
    CHECK(checked.bytes.size() == made.size() + 10);
    CHECK(checked.bytes.find("mika") == std::string::npos);
    CHECK(checked.bytes.find("RelativeFilename: \"" + kSkin) != std::string::npos);
    CHECK(OnlyOf(assets::CheckModel(Swapped(made, "Model::Face", "Model::mika_face"), beasts.Kind(), "maw", kMawModel).problems) ==
          Phrase{"asset.account_name", {{"name", "mika_face"}}});
    const std::string named = Swapped(made, "RelativeFilename: \"" + kSkin, "RelativeFilename: \"../pictures/mika_skin.png");
    CHECK(OnlyOf(assets::CheckModel(named, beasts.Kind(), "maw", kMawModel).problems) == Phrase{"asset.account_name", {{"name", "../pictures/mika_skin.png"}}});

    for (const std::uint32_t version : {7400U, 7500U}) {
        CAPTURE(version);
        const std::string hand("mika's hand\0\1Model", 18);
        const std::string fbx = BinaryFbx(version, {{"FileName", "/Users/mika/Skin.png"}, {"Model", hand}, {"Comment", "mikado, mika"}, {"RelativeFilename", "../home/a.png"}});
        const auto without = assets::BlankPaths(fbx);
        REQUIRE(without.has_value());
        CHECK(without->bytes == BinaryFbx(version, {{"FileName", std::string(20, '_')}, {"Model", hand}, {"Comment", "mikado, ____"}, {"RelativeFilename", "../home/a.png"}}));
        CHECK(without->count == 2);
        CHECK(without->named == Said{"mika's hand"});
        for (const std::size_t size : {std::size_t{25}, std::size_t{60}, fbx.size() - 40}) CHECK_FALSE(assets::BlankPaths(fbx.substr(0, size)).has_value());
    }
    for (const std::string path : {"C:\\Users\\美香\\a.png", "/home/美香/a.png", "D:/Work/a.png", "\\\\server\\art\\a.png", "file:///a.png"}) {
        CAPTURE(path);
        const auto without = assets::BlankPaths(BinaryFbx(7400, {{"FileName", path}}));
        REQUIRE(without.has_value());
        CHECK(without->bytes == BinaryFbx(7400, {{"FileName", std::string(path.size(), '_')}}));
    }
    const auto everyones = assets::BlankPaths(BinaryFbx(7400, {{"FileName", "/Users/Shared/a.png"}, {"Model", std::string("Shared_Arm\0\1Model", 17)}}));
    REQUIRE(everyones.has_value());
    CHECK((everyones->count == 1 && everyones->named.empty()));
    CHECK_FALSE(assets::BlankPaths("no model").has_value());
}

TEST_CASE("[assets] a model comes in with its pictures as one step, into the set that is said, and goes with those only it has") {
    const Beasts beasts("assets-model-import");
    const Content& content = beasts.content;
    Assets all = content.Open();
    // The editor writes the catalog in lines of its own, which going back leaves.
    beasts.Bring(all);
    REQUIRE(all.Undo());
    const std::string catalog = content.At("asset_catalog.json");
    CHECK(catalog.find("beast") == std::string::npos);
    const Incoming maw = Need(all.LookAt("beast_model", beasts.file));
    CHECK(WordsOf(maw.checked.problems).empty());
    CHECK((maw.id == "example.model.beast.maw" && maw.path == kMawModel && maw.owner == "maw"));
    REQUIRE(maw.pictures.size() == 1);
    CHECK((maw.pictures[0].id == "example.picture.beast.maw.skin" && maw.pictures[0].path == kMawSkin && maw.pictures[0].goesIn));
    REQUIRE(all.Import("beast_model", {maw}, kMine));
    CHECK(content.At(kMawModel) == Fbx(kSkin));
    CHECK(content.At(kMawSkin) == Png(4, 2, 's'));
    CHECK(all.CreditOf("example.picture.beast.maw.skin") == kMine);
    CHECK(Need(all.Find("example.picture.beast.maw.skin")).isPicture);
    CHECK(content.Open().SourceOf("example.model.beast.maw") == beasts.file);
    CHECK(all.Check().empty());
    CHECK(WordsOf(Need(all.LookAt("beast_model", beasts.file)).checked.problems) == Said{"asset.name_taken"});

    REQUIRE(all.Undo());
    CHECK((!content.Has(kMawModel) && !content.Has(kMawSkin) && content.At("asset_catalog.json") == catalog));
    REQUIRE(all.Redo());
    REQUIRE(all.Remove(Need(all.Find("example.model.beast.maw"))));
    CHECK((!content.Has(kMawModel) && !content.Has(kMawSkin)));
    REQUIRE(all.Undo());
    // One that data names is in use, whoever's picture it is.
    content.example.Write("audio/sounds.json", R"({"door": "example.picture.beast.maw.skin"})");
    REQUIRE(all.Remove(Need(all.Find("example.model.beast.maw"))));
    CHECK((!content.Has(kMawModel) && content.Has(kMawSkin)));

    for (const auto& [set, word] : {std::pair{"pet", "asset.set_taken"}, std::pair{"../maw", "asset.needs_name"}}) {
        CHECK(WordsOf(Need(all.LookAt("beast_model", beasts.file, set)).checked.problems) == Said{word});
    }
}

TEST_CASE("[assets] a picture that is not there, is none, or is another than the set's keeps a model out; the same is shared") {
    const Beasts beasts("assets-model-pictures");
    const Content& content = beasts.content;
    Assets all = content.Open();
    beasts.Bring(all);
    const auto look = [&](const std::string& folder, const std::string& picture) {
        const std::string file = content.Outside(folder + "/models/Jaw.fbx", Fbx(kSkin));
        if (!picture.empty()) content.Outside(folder + "/pictures/Skin.png", picture);
        return Need(all.LookAt("beast_model", file, folder));
    };
    CHECK(OnlyOf(look("gone", "").checked.problems) == Phrase{"asset.no_picture", {{"file", "Skin.png"}, {"at", kSkin}}});
    const std::string catalog = content.At("asset_catalog.json");
    CHECK(CodeOf(all.Import("beast_model", {look("gone", "")}, kMine)) == ErrorCode::CannotPlace);
    CHECK((!content.Has("beasts/gone/models/Jaw.fbx") && content.At("asset_catalog.json") == catalog));
    CHECK(WordsOf(look("photo", "\xFF\xD8\xFF\xE0 and so on").checked.problems) == Said{"asset.picture_wrong", "asset.is_jpeg"});
    CHECK(WordsOf(look("jaw", Png(4, 2, 'j')).checked.problems).empty()); // of another set
    // All that is wrong is said at once, of a picture where it is now.
    const auto parts = [&](const std::string& written) {
        const std::string scaled = Swapped(Fbx(written), "Model: 2, \"Model::Face\", \"Mesh\" {", "Model: 2, \"Model::Face\", \"Mesh\" {\n\t\tProperties70:  {\n\t\t\tP: \"Lcl Scaling\", \"Lcl Scaling\", \"\", \"A\",2,2,2\n\t\t}");
        return Need(all.LookAt("beast_model", content.Outside("parts/Door.fbx", scaled), "door")).checked.problems;
    };
    CHECK(WordsOf(parts("Wood.png")) == Said{"asset.scaled", "asset.picture_place", "asset.no_picture"});
    const std::string jpeg = content.Outside("parts/Wood.jpg", "\xFF\xD8\xFF\xE0 and so on");
    for (const std::string& written : {std::string("Wood.jpg"), jpeg}) {
        const Problems problems = parts(written);
        CHECK(WordsOf(problems) == Said{"asset.scaled", "asset.picture_place", "asset.picture_wrong", "asset.is_jpeg"});
        CHECK(std::ranges::find(problems, decltype(Problem::message)(Phrase{"asset.picture_place", {{"at", written}, {"model", "models/Door.fbx"}, {"to", "pictures/Wood.png"}}}), &Problem::message) != problems.end());
    }
    content.Outside("parts/Wood.png", Png(4, 2, 'w'));
    CHECK(WordsOf(parts("Wood.png")) == Said{"asset.scaled", "asset.picture_place"});
    // One that has no name at all: FBX has it by a clip that says nothing of a file.
    const std::string nameless = Swapped(Swapped(Fbx(""), "\tTexture: 4,", "\tVideo: 6, \"Video::Sheet\", \"Clip\" {\n\t\tType: \"Clip\"\n\t}\n\tTexture: 4,"),
                                         "\tC: \"OP\",4,3,", "\tC: \"OO\",6,4\n\tC: \"OP\",4,3,");
    const auto unnamed = Need(all.LookAt("beast_model", content.Outside("parts/Door.fbx", nameless), "door"));
    CHECK(WordsOf(unnamed.checked.problems) == Said{"asset.picture_place"});
    CHECK(unnamed.pictures.empty());

    // The set's model is gone, and its picture is there.
    content.example.Write("audio/sounds.json", R"({"door": "example.picture.beast.maw.skin"})");
    REQUIRE(all.Remove(Need(all.Find("example.model.beast.maw"))));
    CHECK(WordsOf(look("maw", Png(4, 2, 'j')).checked.problems) == Said{"asset.picture_taken"});
    const Incoming same = look("maw", Png(4, 2, 's'));
    CHECK(WordsOf(same.checked.problems).empty());
    CHECK_FALSE(same.pictures[0].goesIn);
    REQUIRE(all.Import("beast_model", {same}, kMine));

    // Its picture is registered, and the file is gone.
    REQUIRE(all.Undo());
    REQUIRE(fs::remove(content.example.root / "content" / kMawSkin));
    const std::string registered = content.At("asset_catalog.json");
    const Incoming back = look("maw", Png(4, 2, 'j'));
    CHECK(WordsOf(back.checked.problems).empty());
    REQUIRE(all.Import("beast_model", {back}, kMine));
    CHECK(content.At(kMawSkin) == Png(4, 2, 'j'));
    CHECK(Need(all.Find("example.picture.beast.maw.skin")).path == kMawSkin);
    REQUIRE(all.Undo());
    CHECK((!content.Has(kMawSkin) && content.At("asset_catalog.json") == registered));
}

TEST_CASE("[assets] a model is exchanged under its id: a picture there stays unless it is asked for, one it has no more goes, and one step brings all back") {
    const Beasts beasts("assets-model-replace");
    const Content& content = beasts.content;
    Assets all = content.Open();
    beasts.Bring(all);
    assets::Asset maw = Need(all.Find("example.model.beast.maw"));
    const std::string file = content.Outside("New/models/Other.fbx", FbxOfTwo(kSkin, "../pictures/Eye.png"));
    content.Outside("New/pictures/Skin.png", Png(4, 2, 'n'));
    content.Outside("New/pictures/Eye.png", Png(4, 2, 'e'));
    Incoming incoming = Need(all.LookAt(maw, file));
    CHECK(WordsOf(incoming.checked.problems).empty());
    REQUIRE(incoming.pictures.size() == 2);
    CHECK((incoming.pictures[0].isOther && !incoming.pictures[0].goesIn && !incoming.pictures[1].isOther && incoming.pictures[1].goesIn));
    REQUIRE(all.Replace(maw, incoming));
    CHECK(content.At(kMawModel) == FbxOfTwo(kSkin, "../pictures/Eye.png"));
    CHECK(content.At(kMawSkin) == Png(4, 2, 's'));
    CHECK(content.At("beasts/maw/pictures/Eye.png") == Png(4, 2, 'e'));
    CHECK(all.CreditOf("example.picture.beast.maw.eye") == kMine);
    CHECK(content.Open().SourceOf(maw.id) == file);

    incoming = Need(all.LookAt(maw, file));
    incoming.pictures[0].goesIn = true;
    REQUIRE(all.Replace(maw, incoming));
    CHECK(content.At(kMawSkin) == Png(4, 2, 'n'));
    // One that is named in what is open, and saved nowhere, is in use.
    const std::vector<Candidate> open{{"audio/sounds.json", R"({"door": "example.picture.beast.maw.eye"})"}};
    REQUIRE(all.Replace(maw, Need(all.LookAt(maw, beasts.file)), {}, {}, open));
    CHECK(content.Has("beasts/maw/pictures/Eye.png"));
    REQUIRE(all.Undo());
    REQUIRE(all.Replace(maw, Need(all.LookAt(maw, beasts.file))));
    CHECK_FALSE(content.Has("beasts/maw/pictures/Eye.png"));
    CHECK_FALSE(all.Find("example.picture.beast.maw.eye"));
    REQUIRE(all.Undo());
    CHECK((content.At("beasts/maw/pictures/Eye.png") == Png(4, 2, 'e') && content.At(kMawSkin) == Png(4, 2, 'n')));
    CHECK(all.Check().empty());

    // A picture that another model has too stays.
    content.example.Write("beasts/pet/models/Twin.fbx", Fbx("../../maw/pictures/Eye.png"));
    content.example.Change("asset_catalog.json", R"("assets": [)", R"("assets": [{"id": "example.model.pet.twin", "type": "model", "path": "beasts/pet/models/Twin.fbx"},)");
    REQUIRE(all.Follow(content.Game()));
    maw = Need(all.Find(maw.id)); // its kind is the project's
    CHECK(all.ModelsWith("beasts/maw/pictures/Eye.png").size() == 2);
    REQUIRE(all.Replace(maw, Need(all.LookAt(maw, beasts.file))));
    CHECK(content.Has("beasts/maw/pictures/Eye.png"));
    REQUIRE(all.Undo());
    content.example.Write("beasts/pet/models/Twin.fbx", "no model"); // nobody knows which it has
    REQUIRE(all.Replace(maw, Need(all.LookAt(maw, beasts.file))));
    CHECK(content.Has("beasts/maw/pictures/Eye.png"));
    CHECK(WordsOf(Need(all.LookAt(maw, content.Outside("New/models/Moves.fbx", FbxClip("Walk", "Face", 1)))).checked.problems) == Said{"asset.animated"});
}

TEST_CASE("[assets] a model that its animations no longer fit does not go in its place; what only stops moving is said") {
    const Beasts beasts("assets-model-moves");
    const Content& content = beasts.content;
    Assets all = content.Open();
    beasts.Bring(all);
    content.example.Write("beasts/maw/clips/Bite.fbx", FbxClip("Bite", "Face", 1));
    content.example.Change("asset_catalog.json", R"("assets": [)", R"("assets": [{"id": "example.clip.beast.maw.bite", "type": "model", "path": "beasts/maw/clips/Bite.fbx"},)");
    REQUIRE(all.Follow(content.Game()));
    const assets::Asset maw = Need(all.Find("example.model.beast.maw"));
    CHECK(Need(all.LookAt(maw, beasts.file)).checked.problems.empty());
    content.Outside("Maw/models/Head.fbx", Swapped(Fbx(kSkin), "Model::Face", "Model::Head"));
    const auto gone = Need(all.LookAt(maw, Utf8(content.outside / "Maw/models/Head.fbx"))).checked.problems;
    CHECK((OnlyOf(gone) == Phrase{"asset.node_gone", {{"node", "Face"}, {"clips", "Bite"}}} && gone[0].severity == Severity::Warning));

    namespace Model = GYO::Engine::Model;
    const auto model = [](const std::uint32_t parentOfHand, const std::string& finger) {
        Model::ModelData data;
        data.nodes = {{"root", Model::kNoParent, {}}, {"arm", 0, {}}, {"hand", parentOfHand, {}}, {finger, 2, {}}};
        data.skins.push_back({{1, 2, 3}, std::vector<GYO::Engine::Math::Matrix4>(3)});
        return data;
    };
    const auto clips = std::make_shared<const Model::ModelData>(model(1, "finger"));
    const auto wrong = [&](const Model::ModelData& before, const Model::ModelData& after) { return assets::CheckMoves(before, after, {{"Bite", clips}}); };
    CHECK(wrong(model(1, "finger"), model(1, "finger")).empty());
    CHECK(OnlyOf(wrong(model(1, "finger"), model(0, "finger"))) == Phrase{"asset.hangs_elsewhere", {{"node", "hand"}, {"clips", "Bite"}}});
    CHECK(OnlyOf(wrong(model(1, "finger"), model(1, "claw"))) == Phrase{"asset.bone_unknown", {{"node", "claw"}, {"clips", "Bite"}}});
    CHECK(wrong(model(0, "finger"), model(0, "claw")).empty()); // it did not fit before either
}

TEST_CASE("[assets] the game keeps out what it would newly stop at, and nothing for what was wrong before") {
    const Problem old{.path = "a.json", .message = Phrase{"old", {}}, .detail = "old"};
    const Problem added{.path = "b.json", .message = Phrase{"new", {}}, .detail = "new"};
    const auto newly = [&](const CheckAnswer& now, const CheckAnswer& then) {
        return assets::NewlyWrong([&](const std::vector<Candidate>& given) -> Result<CheckAnswer> { return given.empty() ? now : then; }, {kMawModel, "bytes"});
    };
    CHECK(Need(newly({.problems = {old}}, {.problems = {old}})).empty());
    const Problems said = Need(newly({.problems = {old}}, {.problems = {old, added}}));
    REQUIRE(said.size() == 1);
    CHECK(said[0].path == "b.json");
    // Something else keeps it from coming to the model.
    CHECK(OnlyOf(Need(newly({.problems = {old}}, {.problems = {old}, .unread = {{kMawModel, {}, "a.json"}}}))) == Phrase{"asset.game_waits", {{"file", "a.json"}}});
    CHECK_FALSE(assets::NewlyWrong([](const std::vector<Candidate>&) -> Result<CheckAnswer> { return GYO::Engine::Base::Err(Error::Make(ErrorCode::NotBuilt, "no build")); }, {kMawModel, ""}));
}

TEST_CASE("[assets] of the models there it is said what is wrong in them and which picture is gone, and the command line has the game asked") {
    const Beasts beasts("assets-model-check");
    const Content& content = beasts.content;
    Assets all = content.Open();
    beasts.Bring(all);
    const auto of = [&](const Problems& problems) {
        Said words;
        for (const Problem& one : problems) {
            if (one.path == kMawModel) words.push_back(std::get<Phrase>(one.message).word);
        }
        return words;
    };
    CHECK(of(all.CheckAll({})).empty());
    content.example.Write(kMawModel, Swapped(Fbx(kSkin), "FileName: \"" + kSkin, "FileName: \"/Users/mika/Skin.png"));
    CHECK(of(all.CheckAll({})) == Said{"asset.has_paths"});
    content.example.Write(kMawModel, Fbx("../pictures/Later.png"));
    CHECK(of(all.Check()) == Said{"asset.no_picture"});
    content.example.Write(kMawModel, FbxClip("Walk", "Face", 1));
    CHECK(of(all.CheckAll({})) == Said{"asset.animated"});

    const auto run = [&](std::vector<std::string> words) {
        words.insert(words.begin() + 1, Utf8(content.example.root));
        std::ostringstream out;
        return assets::RunCommand(words, content.user, out, out);
    };
    CHECK(run({"assets.import", "beast_model", beasts.file, "--name", "jaw", "--made-by", "Mika"}) == 0);
    CHECK(content.Has("beasts/jaw/pictures/Skin.png"));
    CHECK(run({"assets.replace", "example.model.beast.jaw", beasts.file}) == 4); // there is no build to ask
    CHECK(run({"assets.delete", "example.model.beast.jaw"}) == 0);
    CHECK_FALSE(content.Has("beasts/jaw/pictures/Skin.png"));
}
