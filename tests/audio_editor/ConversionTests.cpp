// Reading WAV, resampling and quantizing (master's tests/audio_editor/AudioEditorCoreTests.cpp, the judgments kept),
// and the alignment with the audio Module: a converted clip loads through its sound loader.
#include "TestSupport.hpp"

#include "audio_editor/Conversion.hpp"
#include "audio_editor/Edit.hpp"
#include "audio_editor/Wav.hpp"

#include "engine/asset/LoadContext.hpp"
#include "engine/audio/AudioFormat.hpp"
#include "engine/audio/WavLoader.hpp"
#include "engine/json/Document.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

using namespace audio_editor;
using namespace audio_editor_tests;
namespace Engine = GYO::Engine;

TEST_CASE("Resampling matches convert_wav.py's resample() within 1e-9") {
    // The reference is the script's own output (fixtures/make_reference.py).
    const auto document = Engine::Json::Parse(ReadText(kReference / "resample.json"));
    REQUIRE(document.has_value());
    const auto cases = document->Root().AsObject();
    REQUIRE(cases.has_value());
    REQUIRE(cases->Size() == 5);
    for (const Engine::Json::Member& member : *cases) {
        const std::string name(member.key);
        CAPTURE(name);
        const auto expected = member.value.AsObject();
        REQUIRE(expected.has_value());
        const auto decoded = DecodeWav(ReadBytes(kReference / (name + ".wav")));
        REQUIRE(decoded.has_value());
        CHECK(decoded->sampleRate == expected->Find("source_rate")->AsUint64().value());
        REQUIRE(decoded->planes.size() == expected->Find("channels")->AsUint64().value());
        const auto planes = expected->Find("planes")->AsArray();
        REQUIRE(planes.has_value());
        std::size_t channel = 0;
        for (const Engine::Json::Value plane : *planes) {
            const std::vector<double> resampled =
                Resample(decoded->planes[channel], decoded->sampleRate, Engine::Audio::kSampleRate);
            const auto values = plane.AsArray();
            REQUIRE(values.has_value());
            REQUIRE(resampled.size() == values->Size());
            double worst = 0.0;
            std::size_t index = 0;
            for (const Engine::Json::Value value : *values) {
                worst = std::max(worst, std::abs(resampled[index++] - value.AsDouble().value()));
            }
            CHECK(worst <= 1e-9);
            ++channel;
        }
    }
}

TEST_CASE("Quantizing is reproducible and dithers within one step") {
    const std::vector<std::vector<double>> planes{{0.0, 0.25, -0.5, 0.999, -1.0, 0.1234}, {0.0, -0.25, 0.5, 0.0, 0.3, 0.7}};
    const QuantizedSamples first = Quantize(planes, 42);
    const QuantizedSamples again = Quantize(planes, 42);
    CHECK(first.interleaved == again.interleaved);
    CHECK(first.saturated == 0);
    for (std::size_t index = 0; index < first.interleaved.size(); ++index) {
        const double value = planes[index % 2][index / 2] * 32767.0;
        // a dither in (-1, 1), then rounding by at most a half
        CHECK(std::abs(first.interleaved[index] - value) < 1.5);
    }

    const std::vector<std::vector<double>> silence{std::vector<double>(4096, 0.0)};
    const QuantizedSamples noise = Quantize(silence, 7);
    int nonzero = 0;
    for (const std::int16_t sample : noise.interleaved) {
        CHECK((sample >= -1 && sample <= 1));
        nonzero += sample != 0 ? 1 : 0;
    }
    CHECK(nonzero > 0);
    CHECK(Quantize(silence, 8).interleaved != noise.interleaved);

    // Half a step: a dither within (-1, 1) rounds only to 0 or 1, a wider one also to -1 or 2.
    const std::vector<std::vector<double>> half{std::vector<double>(4096, 0.5 / 32767.0)};
    int ones = 0;
    for (const std::int16_t sample : Quantize(half, 9).interleaved) {
        CHECK((sample == 0 || sample == 1));
        ones += sample;
    }
    CHECK(ones > 0);
    CHECK(ones < 4096);
}

TEST_CASE("Quantizing counts and clamps saturated samples") {
    const QuantizedSamples loud = Quantize({{1.5, -1.5, 0.0, 2.0}}, 1);
    CHECK(loud.saturated == 3);
    CHECK(loud.interleaved[0] == 32767);
    CHECK(loud.interleaved[1] == -32768);
    CHECK(loud.interleaved[3] == 32767);
}

// The loader takes only 48000 Hz PCM16 of 1 or 2 channels (engine/audio/WavLoader.hpp), so loading is the check of
// the rate and the sample format.
TEST_CASE("A rendered clip loads through the audio Module's sound loader with its channels and samples") {
    for (const char* name : {"stereo_22050_pcm24", "mono_96000_float32", "stereo_48000_pcm8"}) {
        CAPTURE(name);
        const auto decoded = DecodeWav(ReadBytes(kReference / (std::string(name) + ".wav")));
        REQUIRE(decoded.has_value());
        const auto rendered = RenderClip(*decoded, {}, DitherSeed(name));
        REQUIRE(rendered.has_value());
        const ConvertedClip& clip = *rendered;
        CHECK(clip.sampleRate == Engine::Audio::kSampleRate);
        CHECK(clip.channels == decoded->planes.size());
        const std::vector<std::byte> wav = EncodePcm16Wav(clip.channels, clip.sampleRate, clip.samples);

        Engine::Asset::LoadContext context(Engine::Asset::AssetId("test.sound"), "audio/converted.wav",
                                           Engine::Audio::WavLoader::kDefaultMaxBytes);
        const auto loaded = Engine::Audio::WavLoader{}.Load(std::span<const std::byte>(wav), {}, context);
        REQUIRE(loaded.has_value());
        const Engine::Audio::ClipView view = loaded->View();
        CHECK(view.channels == clip.channels);
        CHECK(view.frames == clip.Frames());
        CHECK(std::vector<std::int16_t>(view.samples.begin(), view.samples.end()) == clip.samples);
    }
}

TEST_CASE("DecodeWav rejects what it cannot convert") {
    const auto stereo = ReadBytes(kReference / "stereo_22050_pcm24.wav");
    CHECK(DecodeWav(std::vector<std::byte>(stereo.begin(), stereo.begin() + 8)).error().code == ErrorCode::InvalidWav);
    auto threeChannels = stereo;
    threeChannels[22] = std::byte{3}; // fmt channels
    CHECK(DecodeWav(threeChannels).error().code == ErrorCode::UnsupportedFormat);
    auto twelveBits = stereo;
    twelveBits[34] = std::byte{12}; // fmt bits per sample
    CHECK(DecodeWav(twelveBits).error().code == ErrorCode::UnsupportedFormat);
}
