// Exporting a sound to a file (master's ExportSound tests in tests/audio_editor/AudioEditorCoreTests.cpp, without the
// registration, which is AssetBuilder's import), and the clip read back by the audio Module.
#include "TestSupport.hpp"

#include "audio_editor/SoundExport.hpp"

#include "engine/asset/LoadContext.hpp"
#include "engine/audio/AudioFormat.hpp"
#include "engine/audio/WavLoader.hpp"

#include <filesystem>
#include <iterator>
#include <span>
#include <string>

using namespace audio_editor;
using namespace audio_editor_tests;
namespace Engine = GYO::Engine;

namespace {

// A source in one folder and an empty folder for the clip.
struct Workspace final {
    std::filesystem::path root;
    std::filesystem::path source;
    std::filesystem::path out;
};

Workspace MakeWorkspace(const std::string& name, const char* reference) {
    Workspace workspace;
    workspace.root = WorkDirectory(name);
    workspace.source = workspace.root / "in" / "raw.wav";
    workspace.out = workspace.root / "out";
    std::filesystem::create_directories(workspace.source.parent_path());
    std::filesystem::create_directories(workspace.out);
    std::filesystem::copy_file(kReference / reference, workspace.source);
    return workspace;
}

ExportRequest Request(const Workspace& workspace, const std::filesystem::path& output) {
    ExportRequest request;
    request.sourcePath = Utf8(workspace.source);
    request.outputPath = Utf8(output);
    return request;
}

std::size_t FilesIn(const std::filesystem::path& folder) {
    return static_cast<std::size_t>(
        std::distance(std::filesystem::directory_iterator(folder), std::filesystem::directory_iterator{}));
}

} // namespace

TEST_CASE("ExportSound writes the clip, the audio Module reads it, and the source stays") {
    const Workspace workspace = MakeWorkspace("export", "stereo_22050_pcm24.wav");
    const auto sourceBytes = ReadBytes(workspace.source);
    const ExportRequest request = Request(workspace, workspace.out / "reload.wav");
    const auto report = ExportSound(request);
    REQUIRE(report.has_value());
    CHECK(report->outputPath == request.outputPath);
    CHECK(report->outputRate == Engine::Audio::kSampleRate);
    CHECK(report->channels == 2);
    CHECK(report->frames == 653); // floor(300 * 48000 / 22050), as the script's reference has it
    CHECK(ReadBytes(workspace.source) == sourceBytes);
    // No temporary file is left beside the clip, whatever engine/io names it.
    CHECK(FilesIn(workspace.out) == 1);

    // The sound loader takes it: 48000 Hz, PCM16, the source's two channels.
    const auto clip = ReadBytes(workspace.out / "reload.wav");
    Engine::Asset::LoadContext context(Engine::Asset::AssetId("game.audio.reload"), "audio/reload.wav",
                                       Engine::Audio::WavLoader::kDefaultMaxBytes);
    const auto loaded = Engine::Audio::WavLoader{}.Load(std::span<const std::byte>(clip), {}, context);
    REQUIRE(loaded.has_value());
    CHECK(loaded->View().channels == 2);
    CHECK(loaded->View().frames == 653);

    // The same request again gives the same bytes.
    REQUIRE(ExportSound(request).has_value());
    CHECK(ReadBytes(workspace.out / "reload.wav") == clip);
}

TEST_CASE("The dither follows the source's file name, not the output or the source's folder") {
    const Workspace workspace = MakeWorkspace("dither", "stereo_22050_pcm24.wav");
    std::filesystem::create_directories(workspace.out / "other");
    REQUIRE(ExportSound(Request(workspace, workspace.out / "reload.wav")).has_value());
    REQUIRE(ExportSound(Request(workspace, workspace.out / "other" / "shot.wav")).has_value());
    CHECK(SourceDitherSeed("a/b/raw.wav") == DitherSeed("raw.wav"));
    CHECK(SourceDitherSeed("a\\b\\raw.wav") == DitherSeed("raw.wav"));
    CHECK(SourceDitherSeed("raw.wav") == DitherSeed("raw.wav"));
    const auto clip = ReadBytes(workspace.out / "reload.wav");
    CHECK(ReadBytes(workspace.out / "other" / "shot.wav") == clip);

    // The same bytes in another folder under the same name: the same noise; under another name: other noise (a
    // 24-bit source is dithered to 16 bits).
    Workspace moved = workspace;
    moved.source = workspace.root / "elsewhere" / "raw.wav";
    std::filesystem::create_directories(moved.source.parent_path());
    std::filesystem::copy_file(workspace.source, moved.source);
    REQUIRE(ExportSound(Request(moved, workspace.out / "moved.wav")).has_value());
    CHECK(ReadBytes(workspace.out / "moved.wav") == clip);
    Workspace renamed = workspace;
    renamed.source = workspace.root / "in" / "renamed.wav";
    std::filesystem::copy_file(workspace.source, renamed.source);
    REQUIRE(ExportSound(Request(renamed, workspace.out / "renamed.wav")).has_value());
    CHECK(ReadBytes(workspace.out / "renamed.wav") != clip);
}

TEST_CASE("ExportSound refuses no output and its source as output, and writes nothing for a bad source") {
    const Workspace workspace = MakeWorkspace("refuse", "mono_44100_pcm16.wav");
    const auto sourceBytes = ReadBytes(workspace.source);

    auto refused = ExportSound(Request(workspace, ""));
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == ErrorCode::InvalidOutput);

    // Not a name the sound loader takes.
    for (const char* name : {"clip.ogg", "clip", "clip.wav.txt"}) {
        CAPTURE(name);
        refused = ExportSound(Request(workspace, workspace.out / name));
        REQUIRE_FALSE(refused.has_value());
        CHECK(refused.error().code == ErrorCode::InvalidOutput);
    }
    CHECK(FilesIn(workspace.out) == 0);
    REQUIRE(ExportSound(Request(workspace, workspace.out / "CLIP.WAV")).has_value());
    std::filesystem::remove(workspace.out / "CLIP.WAV");

    refused = ExportSound(Request(workspace, workspace.source));
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == ErrorCode::InvalidOutput);
    CHECK(ReadBytes(workspace.source) == sourceBytes);
    // The same file by another spelling.
    refused = ExportSound(Request(workspace, workspace.root / "in" / ".." / "in" / "raw.wav"));
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == ErrorCode::InvalidOutput);
    CHECK(ReadBytes(workspace.source) == sourceBytes);

    WriteText(workspace.root / "bad.wav", "RIFF....WAVEjunk");
    ExportRequest bad = Request(workspace, workspace.out / "bad.wav");
    bad.sourcePath = Utf8(workspace.root / "bad.wav");
    refused = ExportSound(bad);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == ErrorCode::InvalidWav);
    CHECK(FilesIn(workspace.out) == 0);

    ExportRequest missing = Request(workspace, workspace.out / "missing.wav");
    missing.sourcePath = Utf8(workspace.root / "missing.wav");
    refused = ExportSound(missing);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == ErrorCode::ReadFailed);
    CHECK(FilesIn(workspace.out) == 0);
}
