#include "RecordsExample.hpp"

#include "editor/assets/Assets.hpp"
#include "editor/assets/Operations.hpp"

#include "engine/asset/LoadContext.hpp"
#include "engine/audio/WavLoader.hpp"
#include "engine/image/PngLoader.hpp"
#include "engine/model/FbxLoader.hpp"

#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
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

void Put(std::string& text, const std::uint32_t value, const int bytes) {
    for (int index = 0; index < bytes; ++index) text += static_cast<char>((value >> (8 * index)) & 0xFFU);
}

// A WAV of frames of a sound that goes up and down; tag 1: whole numbers, 3: float.
std::string Wav(const std::uint32_t rate, const std::uint16_t channels, const std::uint16_t bits, const std::uint32_t frames, const std::uint16_t tag = 1) {
    std::string data;
    for (std::uint32_t at = 0; at < frames * channels; ++at) {
        const double value = static_cast<double>(at % 64) / 64.0 - 0.5;
        if (tag == 3) {
            const auto single = static_cast<float>(value);
            std::uint32_t written = 0;
            std::memcpy(&written, &single, sizeof written);
            Put(data, written, 4);
        } else if (bits == 8) {
            Put(data, static_cast<std::uint32_t>(128 + static_cast<int>(value * 127)), 1);
        } else {
            Put(data, static_cast<std::uint32_t>(static_cast<std::int32_t>(value * static_cast<double>((std::int64_t{1} << (bits - 1)) - 1))), bits / 8);
        }
    }
    std::string wav = "RIFF";
    Put(wav, static_cast<std::uint32_t>(36 + data.size()), 4);
    wav += "WAVEfmt ";
    Put(wav, 16, 4);
    Put(wav, tag, 2);
    Put(wav, channels, 2);
    Put(wav, rate, 4);
    Put(wav, rate * channels * bits / 8, 4);
    Put(wav, static_cast<std::uint32_t>(channels * bits / 8), 2);
    Put(wav, bits, 2);
    wav += "data";
    Put(wav, static_cast<std::uint32_t>(data.size()), 4);
    return wav + data;
}

std::uint32_t Crc(const std::string_view text) {
    std::uint32_t crc = 0xFFFFFFFFU;
    for (const char one : text) {
        crc ^= static_cast<unsigned char>(one);
        for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1U) ^ ((crc & 1U) != 0 ? 0xEDB88320U : 0U);
    }
    return ~crc;
}

void PutBig(std::string& text, const std::uint32_t value) {
    for (int index = 3; index >= 0; --index) text += static_cast<char>((value >> (8 * index)) & 0xFFU);
}

std::string Chunk(const std::string& name, const std::string& data) {
    std::string chunk;
    PutBig(chunk, static_cast<std::uint32_t>(data.size()));
    chunk += name + data;
    PutBig(chunk, Crc(name + data));
    return chunk;
}

// A grey picture of one shade; extra: chunks before its end.
std::string Png(const std::uint32_t width, const std::uint32_t height, const char shade, const std::string& extra = {}) {
    std::string rows;
    for (std::uint32_t row = 0; row < height; ++row) rows += '\0' + std::string(width, shade);
    std::uint32_t low = 1;
    std::uint32_t high = 0;
    for (const char one : rows) {
        low = (low + static_cast<unsigned char>(one)) % 65521U;
        high = (high + low) % 65521U;
    }
    std::string stream = "\x78\x01\x01"; // one block, not compressed
    Put(stream, static_cast<std::uint32_t>(rows.size()), 2);
    Put(stream, ~static_cast<std::uint32_t>(rows.size()), 2);
    stream += rows;
    PutBig(stream, high << 16U | low);
    std::string header;
    PutBig(header, width);
    PutBig(header, height);
    header += std::string("\x08\x00\x00\x00\x00", 5);
    return "\x89PNG\r\n\x1A\n" + Chunk("IHDR", header) + extra + Chunk("IDAT", stream) + Chunk("IEND", {});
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
