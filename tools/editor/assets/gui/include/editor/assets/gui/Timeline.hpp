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
#include <utility>
#include <vector>

// A clip over its time, with what happens at its moments; it plays the clip, and the sounds when the game would.
namespace editor::assets::gui {

struct Strip final {
    // What is held while it is pulled past others: not which of them it is.
    [[nodiscard]] const char* Id() const { return (moment.place.empty() ? moment.event : moment.place).c_str(); }

    Moment moment;
    std::string name{};               // of the sound; empty: none is there
    GYO::Engine::Audio::Clip sound{}; // null: there is none, or it cannot be read
    float gain = 1;                   // as the game plays it
    std::vector<WavePart> wave{};     // of the part that was seen last
    std::pair<double, double> seen{}; // which that is, from 0 to 1
};

class Timeline final {
public:
    static constexpr float kHeight = 260;

    // isSame: of the same clip as before, which goes on from where it is.
    void Show(std::string name, double seconds, bool isSame);
    // The one that is chosen stays so, wherever it is among them now.
    void Set(std::vector<Strip> strips);
    [[nodiscard]] const std::vector<Strip>& Strips() const noexcept { return strips_; }

    [[nodiscard]] double Seconds() const noexcept { return clock_.seconds; }
    [[nodiscard]] bool IsPlaying() const noexcept { return clock_.playing || tried_; }
    void MoveTo(double seconds) { clock_.Seek(seconds); }
    void Play();
    // One that is tried goes back to where the time was.
    void Stop();

    // Plays the clip once around the one that is chosen, until its sound has ended, and is where it was again.
    void Try();

    // The one that was clicked, for what is done to it; none after a click beside them.
    [[nodiscard]] const Strip* Chosen() const { return chosen_ && *chosen_ < strips_.size() ? &strips_[*chosen_] : nullptr; }
    void Choose(std::optional<std::size_t> strip) { chosen_ = strip; }
    // While one is pulled to the side, each frame; the last has the end.
    struct Pull final {
        bool isBegin = false;
        bool isEnd = false;
        bool isMarker = false; // or the sound
        double seconds = 0;    // from where it was
    };
    [[nodiscard]] std::optional<Pull> TakePull() { return std::exchange(pull_, std::nullopt); }
    // Before its end; it is not taken up again until it is pressed anew.
    void LetGo() {
        isPulled_ = false;
        isHeld_ = false;
        pull_.reset();
    }
    // One that has no sound was clicked for one.
    [[nodiscard]] bool TakeAsk() { return std::exchange(asks_, false); }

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
    void DrawMarkers(const editor::gui::Speech& speech, const Scale& scale, float top, float foot);
    void DrawStrip(const editor::gui::Speech& speech, const Scale& scale, std::size_t at, float top, float right);
    // Of the item before: a click chooses it, and it can be pulled.
    void Hold(const Scale& scale, std::size_t at, bool isMarker);

    std::string name_;
    std::vector<Strip> strips_;
    model_viewer::PlaybackClock clock_;
    model_viewer::SoundSchedule schedule_;
    model_viewer::SoundPlayback playback_;
    std::optional<GYO::Engine::Time::TimePoint> last_; // Update
    struct Tried final {
        double left = 0; // of the time it takes
        double back = 0;
    };
    std::optional<Tried> tried_;
    bool loops_ = true;
    bool sounds_ = false;   // something may be heard, also past the clip's end
    bool silences_ = false; // with the next Update
    std::optional<std::size_t> chosen_;
    bool isHeld_ = false; // one that was pressed and not let go of
    bool isPulled_ = false;
    bool asks_ = false;
    std::optional<Pull> pull_;
};

// What a moment is called: as the game's description has it, else as the file does.
[[nodiscard]] std::string NameOf(const editor::gui::Speech& speech, const Moment& moment);
[[nodiscard]] std::string SecondsText(double seconds);

} // namespace editor::assets::gui
