#include "object_fps_pvp/client/Settings.hpp"

#include "object_fps_pvp/client/LocalFiles.hpp"
#include "object_fps_pvp/data/Utf8.hpp"

#include "data/JsonFields.hpp"

#include "engine/json/Writer.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;
namespace J = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;

namespace {

// A switch a file of an earlier Client does not have: off.
bool SwitchOf(const J::ObjectView& root, const std::string& name) {
    if (!data::HasMember(root, name)) return false;
    const auto on = data::Member(root, name).AsBool();
    if (!on) throw std::runtime_error(name + " is not true or false");
    return *on;
}

// A number a file of an earlier Client does not have: absent, what it played with. Judged as what takes it does (a float, as
// data::Positive does): 1e39 or 1e-50 is none.
double PositiveOr(const J::ObjectView& root, const std::string& name, const double absent) {
    if (!data::HasMember(root, name)) return absent;
    const double value = data::Number(data::Member(root, name), name);
    const auto taken = static_cast<float>(value);
    if (!std::isfinite(taken) || taken <= 0) throw std::runtime_error(name + " is not a positive number");
    return value;
}

// The choice beside now (direction 1: the next, -1: the one before), round; the first when now is none of them.
template <class Choices>
typename Choices::value_type ChoiceBeside(const Choices& choices, const typename Choices::value_type& now, const int direction) {
    const auto at = std::find(choices.begin(), choices.end(), now);
    if (at == choices.end()) return choices.front();
    const auto index = static_cast<std::size_t>(at - choices.begin());
    return choices[(index + choices.size() + static_cast<std::size_t>(direction)) % choices.size()];
}

} // namespace

Base::Result<std::string, GYO::Engine::IO::IOError> EncodeSettings(const ClientSettings& settings) {
    std::string out;
    J::Writer writer(out);
    writer.BeginObject();
    writer.Key("version");
    writer.Uint(kSettingsVersion);
    writer.Key("resolution");
    writer.BeginArray();
    writer.Int(settings.resolution.x);
    writer.Int(settings.resolution.y);
    writer.EndArray();
    writer.Key("windowMode");
    writer.String(settings.window == GYO::Engine::Window::WindowMode::BorderlessFullscreen ? "borderless" : "windowed");
    writer.Key("vsync");
    writer.Bool(settings.vsync);
    if (settings.name) {
        writer.Key("name");
        writer.String(*settings.name);
    }
    writer.Key("performanceOverlay");
    writer.Bool(settings.performanceOverlay);
    writer.Key("mouseSensitivity");
    writer.Double(settings.mouseSensitivity);
    writer.Key("mouseVerticalScale");
    writer.Double(settings.mouseVerticalScale);
    writer.Key("mouseInvertY");
    writer.Bool(settings.mouseInvertY);
    writer.Key("antiAliasing");
    writer.Int(settings.antiAliasing);
    writer.Key("brightness");
    writer.Double(settings.brightness);
    writer.Key("masterVolume");
    writer.Double(settings.masterVolume);
    writer.Key("developerMode");
    writer.Bool(settings.developerMode);
    writer.Key("showHitShapes");
    writer.Bool(settings.showHitShapes);
    writer.Key("showInteractables");
    writer.Bool(settings.showInteractables);
    writer.EndObject();
    // A failed Finish leaves out empty: written, it would replace the settings with nothing.
    if (auto finished = writer.Finish(); !finished) {
        return Base::Err(GYO::Engine::IO::IOError::Make(GYO::Engine::IO::IOErrorCode::WriteFailed, "the settings cannot be written as text",
                                                        Base::Describe(finished.error())));
    }
    return out;
}

std::optional<ClientSettings> DecodeSettings(const std::string& text, std::string& error) {
    try {
        const J::Document document = data::ParseDocument(text);
        const J::ObjectView root = data::AsObject(document.Root(), "the settings");
        if (data::Unsigned(data::Member(root, "version"), "version") != kSettingsVersion) throw std::runtime_error("another settings version");
        ClientSettings settings;
        const auto size = data::Member(root, "resolution").AsArray();
        if (!size || size->Size() != 2) throw std::runtime_error("resolution is not [width, height]");
        auto at = size->begin();
        settings.resolution.x = static_cast<std::int32_t>(data::Integer(*at, "the width"));
        ++at;
        settings.resolution.y = static_cast<std::int32_t>(data::Integer(*at, "the height"));
        if (std::find(kResolutions.begin(), kResolutions.end(), settings.resolution) == kResolutions.end()) {
            throw std::runtime_error("resolution is not one of the sizes offered");
        }
        const std::string mode = data::String(data::Member(root, "windowMode"), "windowMode");
        if (mode == "windowed") settings.window = GYO::Engine::Window::WindowMode::Windowed;
        else if (mode == "borderless") settings.window = GYO::Engine::Window::WindowMode::BorderlessFullscreen;
        else throw std::runtime_error("windowMode is neither windowed nor borderless");
        const auto vsync = data::Member(root, "vsync").AsBool();
        if (!vsync) throw std::runtime_error("vsync is not true or false");
        settings.vsync = *vsync;
        if (data::HasMember(root, "name")) settings.name = data::String(data::Member(root, "name"), "name");
        settings.performanceOverlay = SwitchOf(root, "performanceOverlay");
        settings.developerMode = SwitchOf(root, "developerMode");
        settings.showHitShapes = SwitchOf(root, "showHitShapes");
        settings.showInteractables = SwitchOf(root, "showInteractables");
        settings.mouseSensitivity = PositiveOr(root, "mouseSensitivity", settings.mouseSensitivity);
        settings.mouseVerticalScale = PositiveOr(root, "mouseVerticalScale", settings.mouseVerticalScale);
        settings.mouseInvertY = SwitchOf(root, "mouseInvertY");
        settings.brightness = PositiveOr(root, "brightness", settings.brightness);
        if (data::HasMember(root, "antiAliasing")) {
            const std::int64_t samples = data::Integer(data::Member(root, "antiAliasing"), "antiAliasing");
            if (std::find(kAntiAliasing.begin(), kAntiAliasing.end(), samples) == kAntiAliasing.end()) {
                throw std::runtime_error("antiAliasing is not one of the samples offered");
            }
            settings.antiAliasing = static_cast<std::int32_t>(samples);
        }
        if (data::HasMember(root, "masterVolume")) {
            settings.masterVolume = data::Number(data::Member(root, "masterVolume"), "masterVolume");
            if (!(settings.masterVolume >= 0 && settings.masterVolume <= 1)) throw std::runtime_error("masterVolume is not from 0 to 1");
        }
        return settings;
    } catch (const std::runtime_error& failure) {
        error = failure.what();
        return std::nullopt;
    }
}

LoadedSettings LoadSettings(const std::string& path) {
    LoadedSettings loaded;
    if (path.empty()) return loaded;
    auto text = ReadLocalText(path);
    if (!text) {
        loaded.problem = path + ": " + Base::Describe(text.error());
        return loaded;
    }
    if (!*text) return loaded;
    std::string error;
    if (auto settings = DecodeSettings(**text, error)) {
        loaded.settings = *settings;
    } else {
        loaded.problem = path + ": " + error;
    }
    return loaded;
}

Base::Result<void, GYO::Engine::IO::IOError> SaveSettings(const std::string& path, const ClientSettings& settings) {
    const auto text = EncodeSettings(settings);
    if (!text) return Base::Err(text.error());
    return WriteLocalText(path, *text);
}

std::string PlayerNameCandidate(const ClientSettings& settings, const std::function<std::optional<std::string>()>& hostName) {
    std::string name;
    if (settings.name) {
        name = *settings.name;
    } else if (const std::optional<std::string> host = hostName()) {
        name = host->substr(0, host->find('.'));
    }
    return std::string(data::Utf8Prefix(name, kNameCandidateBytes));
}

Math::Vec2i WindowSizeFor(const Math::Vec2i physical, const float scale) {
    const float by = scale > 0.0F ? scale : 1.0F;
    return {static_cast<int>(std::lround(static_cast<float>(physical.x) / by)), static_cast<int>(std::lround(static_cast<float>(physical.y) / by))};
}

Math::Vec2i NextResolution(const Math::Vec2i now, const int direction) {
    return ChoiceBeside(kResolutions, now, direction);
}

std::int32_t NextAntiAliasing(const std::int32_t now, const int direction) { return ChoiceBeside(kAntiAliasing, now, direction); }

std::string ResolutionText(const Math::Vec2i size) { return std::to_string(size.x) + " × " + std::to_string(size.y); }

} // namespace object_fps_pvp::client
