#pragma once

#include "editor/assets/Motion.hpp"
#include "editor/assets/Shown.hpp"
#include "editor/foundation/gui/Look.hpp"

#include "audio_preview/PreviewPlayer.hpp"
#include "engine/audio/Clip.hpp"
#include "engine/time/MonotonicClock.hpp"
#include "model_viewer/Playback.hpp"
#include "model_viewer/Sounds.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

// A clip over its time, with what happens at its moments; it plays the clip, and the sounds when the game would.
namespace editor::assets::gui {

struct Strip final {
    Moment moment;
    std::string name{};               // of the sound; empty: none is there
    GYO::Engine::Audio::Clip sound{}; // null: there is none, or it cannot be read
    float gain = 1;                   // as the game plays it
    std::vector<WavePart> wave{};     // as wide as it was drawn last
};

class Timeline final {
public:
    static constexpr float kHeight = 260;

    // isSame: of the same clip as before, which goes on from where it is.
    void Show(std::string name, double seconds, bool isSame);
    void Set(std::vector<Strip> strips);
    [[nodiscard]] const std::vector<Strip>& Strips() const noexcept { return strips_; }

    [[nodiscard]] double Seconds() const noexcept { return clock_.seconds; }
    [[nodiscard]] bool IsPlaying() const noexcept { return clock_.playing; }
    void MoveTo(double seconds) { clock_.Seek(seconds); }
    void Play();
    void Stop() { clock_.playing = false; }

    // Once a frame, also with no clip to be seen: what it plays is heard no more then.
    void Update(audio_preview::PreviewPlayer& preview, GYO::Engine::Time::TimePoint now);

    // The line of what can be done, up to what its owner adds; then the rest of it.
    void DrawControls(const editor::gui::Speech& speech);
    void DrawRows(const editor::gui::Speech& speech);

private:
    // The seconds that are seen, from the left to the right.
    struct Scale final {
        float left = 0;
        float perSecond = 1;
        [[nodiscard]] float At(const double seconds) const { return left + static_cast<float>(seconds) * perSecond; }
        [[nodiscard]] double Of(const float x) const { return static_cast<double>((x - left) / perSecond); }
    };
    void UseKeys();
    void DrawRuler(const editor::gui::Speech& speech, const Scale& scale, ImVec2 low, ImVec2 high) const;
    void DrawMarkers(const editor::gui::Speech& speech, const Scale& scale, float top, float foot) const;
    void DrawStrip(const editor::gui::Speech& speech, const Scale& scale, Strip& strip, float top) const;

    std::string name_;
    std::vector<Strip> strips_;
    model_viewer::PlaybackClock clock_;
    model_viewer::SoundSchedule schedule_;
    model_viewer::SoundPlayback playback_;
    std::optional<GYO::Engine::Time::TimePoint> last_; // Update
};

// What a moment is called: as the game's description has it, else as the file does.
[[nodiscard]] std::string NameOf(const editor::gui::Speech& speech, const Moment& moment);
[[nodiscard]] std::string SecondsText(double seconds);

} // namespace editor::assets::gui
