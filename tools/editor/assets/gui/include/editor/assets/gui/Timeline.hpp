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
    [[nodiscard]] const char* Id() const { return (moment.place.empty() ? moment.event : moment.place).c_str(); }

    Moment moment;
    std::string name{};               // of the sound; empty: none is there
    GYO::Engine::Audio::Clip sound{}; // null: there is none, or it cannot be read
    float volume = 1;                 // of the sound's group
    std::vector<WavePart> wave{};     // of the part that was seen last
    std::pair<double, double> seen{}; // which that is, from 0 to 1
};

// One that was sent to be played.
struct Heard final {
    std::string event;
    GYO::Engine::Audio::SoundHandle sound;
    float gain = 1;
};

class Timeline final {
public:
    static constexpr float kHeight = 260;

    // isSame: of the same clip as before, which goes on from where it is.
    void Show(std::string name, double seconds, bool isSame);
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

    // The one that was clicked, for what is done to it; none after a click beside them, or when it is there no more.
    [[nodiscard]] const Strip* Chosen() const;
    void Choose(std::optional<Which> moment) { chosen_ = std::move(moment); }

    // One that is changed by the mouse, where it is held: the document has it once it is put down, as one step.
    struct Hand final {
        Moment was;
        Moment now;
        bool isHeld = true; // in this frame
    };
    // With each frame in which it is held.
    void Hold(const Moment& was, Moment now);
    [[nodiscard]] bool IsHeld() const noexcept { return hand_.has_value(); }
    // It is not in the document as it is.
    [[nodiscard]] bool IsChanging() const { return hand_ && (hand_->now.seconds != hand_->was.seconds || hand_->now.sound != hand_->was.sound); }
    // Before it is let go of.
    [[nodiscard]] std::optional<Hand> Take() { return std::exchange(hand_, std::nullopt); }
    // Once a frame, before they are drawn: the one that was not held in the last, whatever became of what it was held by.
    [[nodiscard]] std::optional<Hand> PutDown();
    // As it is while one is held; a sound is the same at each moment of that name.
    [[nodiscard]] Moment Now(Moment moment) const;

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
    [[nodiscard]] bool IsChosen(const Strip& strip) const { return chosen_ == strip.moment.Is(); }
    // Of the item before: a click chooses it, and it can be pulled.
    void Pull(const Scale& scale, const Strip& strip, bool isMarker);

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
    // What was sent last, to be made louder while it is heard.
    std::vector<Heard> heard_;
    std::optional<Which> chosen_;
    std::optional<Hand> hand_;
    bool asks_ = false;
};

// What a moment is called: as the game's description has it, else as the file does.
[[nodiscard]] std::string NameOf(const editor::gui::Speech& speech, const Moment& moment);
[[nodiscard]] std::string SecondsText(double seconds);

} // namespace editor::assets::gui
