// The preview and the waveform (master's tests/audio_editor/AudioEditorEditTests.cpp: the waveform judgments as they
// are; the preview's on the gyo2 mixer, which shares clips instead of loading them into slots).
#include "TestSupport.hpp"

#include "audio_editor/Conversion.hpp"
#include "audio_editor/Edit.hpp"
#include "audio_editor/SoundExport.hpp"
#include "audio_editor/Wav.hpp"
#include "audio_editor/Waveform.hpp"
#include "audio_preview/PreviewPlayer.hpp"

#include "engine/audio/AudioFormat.hpp"
#include "engine/audio/Clip.hpp"
#include "engine/audio/Mixer.hpp"
#include "engine/base/Span.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace audio_editor;
using namespace audio_editor_tests;
using audio_preview::PreviewMixerConfig;
using audio_preview::PreviewPlayer;

namespace {

namespace Audio = GYO::Engine::Audio;
namespace Time = GYO::Engine::Time;

const Time::TimePoint kAnchor = Time::TimePoint{} + std::chrono::duration_cast<Time::Duration>(std::chrono::seconds(10));

// The interleaved samples of a canonical 44-byte-header PCM16 WAV (EncodePcm16Wav).
std::vector<std::int16_t> DataChunk(const std::vector<std::byte>& wav) {
    REQUIRE(wav.size() >= 44);
    std::vector<std::int16_t> samples((wav.size() - 44) / 2);
    for (std::size_t index = 0; index < samples.size(); ++index) {
        const auto low = std::to_integer<std::uint16_t>(wav[44 + index * 2]);
        const auto high = std::to_integer<std::uint16_t>(wav[45 + index * 2]);
        samples[index] = static_cast<std::int16_t>(static_cast<std::uint16_t>(low | (high << 8)));
    }
    return samples;
}

struct PreviewRig final {
    std::unique_ptr<Audio::Mixer> mixer; // the player keeps its address
    std::optional<PreviewPlayer> player;
};

// The preview's own mixer configuration, rendered by the test's thread.
PreviewRig MakePreviewRig() {
    auto created = Audio::Mixer::Create(PreviewMixerConfig());
    REQUIRE(created.has_value());
    PreviewRig rig{std::make_unique<Audio::Mixer>(std::move(created).value()), std::nullopt};
    auto submitter = rig.mixer->CreateSubmitter();
    REQUIRE(submitter.has_value());
    rig.player.emplace(std::move(submitter).value(), rig.mixer.get());
    return rig;
}

std::vector<std::int16_t> RenderBlock(Audio::Mixer& mixer, const std::uint32_t frames, const Time::TimePoint anchor) {
    std::vector<std::int16_t> out(std::size_t{frames} * Audio::kChannels, 0x5555);
    mixer.Render(GYO::Engine::Base::Span<std::int16_t>(out.data(), out.size()), anchor);
    return out;
}

Audio::Clip Played(ConvertedClip clip) {
    auto made = Audio::Clip::Make(std::move(clip.samples), clip.channels, clip.sampleRate);
    REQUIRE(made.has_value());
    return std::move(made).value();
}

Audio::Clip Constant(const std::size_t frames, const std::int16_t value) {
    return Played({Audio::kSampleRate, 1, std::vector<std::int16_t>(frames, value), 0});
}

} // namespace

TEST_CASE("The preview plays the bytes export writes") {
    for (const char* name : {"stereo_22050_pcm24", "mono_44100_pcm16"}) {
        CAPTURE(name);
        const auto root = WorkDirectory(std::string("preview_") + name);
        ExportRequest request{Utf8(kReference / (std::string(name) + ".wav")), Utf8(root / "preview.wav"),
                              {.trimStart = 20, .trimEnd = 250, .gainDb = 3.0}};
        REQUIRE(ExportSound(request).has_value());
        const std::vector<std::int16_t> written = DataChunk(ReadBytes(root / "preview.wav"));

        auto source = DecodeWav(ReadBytes(kReference / (std::string(name) + ".wav")));
        REQUIRE(source.has_value());
        auto clip = RenderClip(*source, request.settings, SourceDitherSeed(request.sourcePath));
        REQUIRE(clip.has_value());
        CHECK(clip->samples == written);

        PreviewRig rig = MakePreviewRig();
        const std::size_t frames = clip->Frames();
        const std::uint16_t channels = clip->channels;
        rig.player->Play(Played(std::move(clip).value()), 1, kAnchor);
        REQUIRE_FALSE(rig.player->Problem().has_value());
        const std::vector<std::int16_t> out = RenderBlock(*rig.mixer, static_cast<std::uint32_t>(frames), kAnchor);
        std::vector<std::int16_t> heard;
        for (std::size_t frame = 0; frame < frames; ++frame) {
            heard.push_back(out[frame * 2]);
            if (channels == 2) {
                heard.push_back(out[frame * 2 + 1]);
            } else {
                CHECK(out[frame * 2 + 1] == out[frame * 2]);
            }
        }
        CHECK(heard == written);
    }
}

TEST_CASE("The preview volume changes what is heard, not the clip") {
    PreviewRig rig = MakePreviewRig();
    rig.player->SetVolume(0.5F);
    rig.player->Play(Constant(480, 1000), 1, kAnchor);
    const auto out = RenderBlock(*rig.mixer, 480, kAnchor);
    CHECK(out[0] == 500);
    CHECK(out[958] == 500);
}

TEST_CASE("A sound is heard as loud as it is asked for, over 1 too") {
    PreviewRig rig = MakePreviewRig();
    for (const auto& [gain, heard] : {std::pair{0.25F, 250}, std::pair{1.0F, 1000}, std::pair{2.0F, 2000}, std::pair{4.0F, 4000}}) {
        CAPTURE(gain);
        rig.player->Play(Constant(480, 1000), gain, kAnchor);
        const auto out = RenderBlock(*rig.mixer, 480, kAnchor);
        CHECK(out[0] == heard);
        CHECK(out[959] == heard);
    }
}

TEST_CASE("The preview player plays and stops sounds, and a new play stops the one before") {
    PreviewRig rig = MakePreviewRig();
    rig.player->Play(Constant(4800, 100), 1, kAnchor);
    CHECK(rig.player->Position().status == Audio::Playhead::Status::NotPlaying); // not taken yet
    (void)RenderBlock(*rig.mixer, 480, kAnchor);
    CHECK(rig.player->Position().status == Audio::Playhead::Status::Playing);
    CHECK(rig.player->Position().clipFrame == 480);
    (void)RenderBlock(*rig.mixer, 480, kAnchor);
    CHECK(rig.player->Position().clipFrame == 960);

    rig.player->Stop(kAnchor);
    const auto stopped = RenderBlock(*rig.mixer, 480, kAnchor);
    CHECK(rig.player->Position().status == Audio::Playhead::Status::NotPlaying);
    CHECK(std::all_of(stopped.begin(), stopped.end(), [](const std::int16_t sample) { return sample == 0; }));

    // Ten plays in one frame: only the last is heard, every earlier one is stopped.
    std::vector<Audio::SoundHandle> started{rig.player->Current()};
    for (int swap = 0; swap < 10; ++swap) {
        rig.player->Play(Constant(4800, static_cast<std::int16_t>(swap + 1)), 1, kAnchor);
        REQUIRE_FALSE(rig.player->Problem().has_value());
        started.push_back(rig.player->Current());
    }
    const auto last = RenderBlock(*rig.mixer, 480, kAnchor);
    CHECK(last[0] == 10);
    CHECK(last[958] == 10);
    for (std::size_t index = 0; index + 1 < started.size(); ++index) {
        CAPTURE(index);
        CHECK(rig.mixer->PlayheadOf(started[index]).status == Audio::Playhead::Status::NotPlaying);
    }
    // The editor calls Update every frame; it leaves the sound playing.
    rig.player->Update(kAnchor);
    CHECK(RenderBlock(*rig.mixer, 480, kAnchor)[0] == 10);
    CHECK(rig.player->Position().status == Audio::Playhead::Status::Playing);
    CHECK(rig.mixer->Stats().droppedNoVoice == 0);
}

TEST_CASE("A play the full queue refuses still stops the sound before it once the queue drains") {
    Audio::MixerConfig config = PreviewMixerConfig();
    config.queueCapacity = 3; // play, then stop and play, then a stop that does not fit
    auto created = Audio::Mixer::Create(config);
    REQUIRE(created.has_value());
    Audio::Mixer mixer = std::move(created).value();
    auto submitter = mixer.CreateSubmitter();
    REQUIRE(submitter.has_value());
    PreviewPlayer player(std::move(submitter).value(), &mixer);

    player.Play(Constant(48000, 1), 1, kAnchor);
    player.Play(Constant(48000, 2), 1, kAnchor);
    const Audio::SoundHandle second = player.Current();
    player.Play(Constant(48000, 3), 1, kAnchor);
    REQUIRE(player.Problem().has_value());
    (void)RenderBlock(mixer, 480, kAnchor);
    REQUIRE(mixer.PlayheadOf(second).status == Audio::Playhead::Status::Playing);

    player.Update(kAnchor);
    const auto after = RenderBlock(mixer, 480, kAnchor);
    CHECK(mixer.PlayheadOf(second).status == Audio::Playhead::Status::NotPlaying);
    CHECK(after[0] == 0);
}

TEST_CASE("Without a mixer the preview says so and plays nothing") {
    PreviewPlayer silent(std::nullopt, nullptr);
    silent.Play(Constant(480, 100), 1, kAnchor);
    REQUIRE(silent.Problem().has_value());
    CHECK_FALSE(silent.Current().Valid());
    CHECK(silent.Position().status == Audio::Playhead::Status::NotPlaying);
}

TEST_CASE("Each waveform column has the extremes of its samples") {
    std::vector<double> rising(100);
    std::vector<double> scrambled(100);
    for (std::size_t index = 0; index < 100; ++index) {
        rising[index] = static_cast<double>(index) / 100.0 - 0.5;
        scrambled[index] = static_cast<double>((index * 37) % 100) / 100.0 - 0.5;
    }
    for (const std::vector<double>* samples : {&rising, &scrambled}) {
        for (const std::size_t columns : {std::size_t{7}, std::size_t{33}}) {
            CAPTURE(columns);
            const auto result = Waveform(*samples, columns);
            REQUIRE(result.size() == columns);
            for (std::size_t column = 0; column < columns; ++column) {
                const std::size_t first = column * 100 / columns;
                const std::size_t last = (column + 1) * 100 / columns;
                double low = (*samples)[first];
                double high = (*samples)[first];
                for (std::size_t index = first; index < last; ++index) {
                    low = std::min(low, (*samples)[index]);
                    high = std::max(high, (*samples)[index]);
                }
                CAPTURE(column);
                CHECK(result[column] == WaveColumn{low, high});
            }
        }
    }
}

TEST_CASE("A waveform wider than its samples repeats them, and no samples give no columns") {
    const std::vector<double> three{-0.25, 0.5, 0.75};
    const auto wide = Waveform(three, 6);
    REQUIRE(wide.size() == 6);
    CHECK(wide[0] == WaveColumn{-0.25, -0.25});
    CHECK(wide[1] == WaveColumn{-0.25, -0.25});
    CHECK(wide[2] == WaveColumn{0.5, 0.5});
    CHECK(wide[5] == WaveColumn{0.75, 0.75});
    CHECK(Waveform({}, 4).empty());
}
