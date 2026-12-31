#pragma once

#include "TestSupport.hpp"

#include <cstdint>
#include <string>

// Sounds for a game of the tests: a kind of data that is one file, which says which sound of the catalog is played when.
namespace editor_tests {

inline const std::string kSounds = "audio/played.json";
inline constexpr std::int16_t kLoud = 1000; // every sample of the sound "sample.door"; "sample.step" has half

// 0.1 s of one value, as the Engine reads a sound: 48 kHz, one channel, 16 bits.
inline std::string WavOf(const std::int16_t value) {
    std::string wav;
    const auto number = [&](const std::uint32_t written, const int bytes) {
        for (int at = 0; at < bytes; ++at) wav += static_cast<char>((written >> (8 * at)) & 0xFF);
    };
    constexpr std::uint32_t kFrames = 4800;
    wav += "RIFF";
    number(36 + kFrames * 2, 4);
    wav += "WAVEfmt ";
    number(16, 4);
    number(1, 2);
    number(1, 2);
    number(48000, 4);
    number(96000, 4);
    number(2, 2);
    number(16, 2);
    wav += "data";
    number(kFrames * 2, 4);
    for (std::uint32_t frame = 0; frame < kFrames; ++frame) number(static_cast<std::uint16_t>(value), 2);
    return wav;
}

inline std::string PlayedText(const std::string& door, const std::string& groups = R"({"effects": 0.5})") {
    return "{\n  \"version\": 1,\n  \"door\": " + door + (groups.empty() ? "" : ",\n  \"groups\": " + groups) + "\n}\n";
}

// To a project with kinds of data: before them, as its first.
inline void AddSounds(const std::filesystem::path& description, const std::filesystem::path& content) {
    const auto after = [](const std::filesystem::path& file, const std::string& what, const std::string& added) {
        std::string text = ReadFile(file);
        const std::size_t at = text.find(what);
        REQUIRE(at != std::string::npos);
        WriteFile(file, text.insert(at + what.size(), added));
    };
    after(description, "\"lists\": {", R"("sounds": {"label": {"ja": "音", "en": "Sounds"}, "catalog_type": "sound"}, )");
    after(description, "\"records\": [", R"({"name": "played", "label": {"ja": "効果音", "en": "Sound effects"}, "files": {"file": "audio/played.json"}, "fields": [
        {"name": "door", "type": "group", "label": {"ja": "扉", "en": "Door"}, "optional": true, "fields": [
            {"name": "clip", "type": "reference", "label": {"ja": "音", "en": "Sound"}, "list": "sounds", "listen": {"volume": "volume", "group": "group"}},
            {"name": "volume", "type": "number", "label": {"ja": "音量", "en": "Volume"}, "min": 0, "max": 4, "initial": 1},
            {"name": "group", "type": "choice", "label": {"ja": "組", "en": "Group"}, "choices": [{"value": "effects", "label": {"ja": "効果", "en": "Effects"}}], "initial": "effects"}
        ]},
        {"name": "groups", "type": "group", "label": {"ja": "音量の組", "en": "Volume groups"}, "optional": true, "fields": [
            {"name": "effects", "type": "number", "label": {"ja": "効果", "en": "Effects"}, "min": 0, "max": 1, "initial": 1}
        ]}
    ]}, )");
    after(description, "{", R"("sound_groups": {"record": "played", "field": "groups"}, )");
    const std::string assets = ReadFile(content / "asset_catalog.json");
    const bool isAlone = assets.find("\"assets\": []") != std::string::npos;
    after(content / "asset_catalog.json", "\"assets\": [", R"({"id": "sample.door", "type": "sound", "path": "audio/door.wav"}, {"id": "sample.step", "type": "sound", "path": "audio/step.wav"})" +
                                                               std::string(isAlone ? "" : ", "));
    WriteFile(content / "audio/door.wav", WavOf(kLoud));
    WriteFile(content / "audio/step.wav", WavOf(kLoud / 2));
    WriteFile(content / kSounds, PlayedText(R"({"clip": "sample.door", "volume": 2.0, "group": "effects"})"));
}

} // namespace editor_tests
