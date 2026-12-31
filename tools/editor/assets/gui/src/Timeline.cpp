#include "editor/assets/gui/Timeline.hpp"

#include "editor/foundation/gui/Icons.hpp"

#include "engine/audio/AudioFormat.hpp"
#include "engine/model/FbxLoader.hpp"

#include <imgui_internal.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <utility>

namespace editor::assets::gui {
namespace {

namespace Audio = GYO::Engine::Audio;
namespace Gui = editor::gui;
namespace Time = GYO::Engine::Time;
namespace Viewer = model_viewer;
namespace color = editor::gui::color;

constexpr float kNames = 110; // the rows' names, left of them
constexpr float kBeyond = 1.06F; // more is seen than the clip, for a sound that goes on
constexpr float kRow = 28;
constexpr float kStripRow = 48; // the name, and the sound under it
constexpr float kApart = 6;
constexpr float kDiamond = 7;
constexpr float kLeastTick = 64;
constexpr double kBefore = 0.3; // seconds that are played ahead of a sound that is tried
constexpr double kLit = 0.15; // seconds a marker is lit for
// The clip's keys are that far apart once it is read.
constexpr double kFrame = 1.0 / GYO::Engine::Model::FbxLoader::kBakeRate;

constexpr std::array<double, 6> kTicks{0.1, 0.2, 0.5, 1, 2, 5};
constexpr std::array<std::pair<double, const char*>, 5> kSpeeds{{{0.25, "1/4"}, {0.5, "1/2"}, {1, "1"}, {1.5, "1.5"}, {2, "2"}}};

// A little more than a frame ahead; one that is due longer before a jump than this is not heard after it.
const Viewer::SoundTiming kTiming{.horizon = std::chrono::milliseconds(250), .lateness = std::chrono::milliseconds(100), .mostPerUpdate = 64};

class Sink final : public Viewer::SoundSink {
public:
    Sink(audio_preview::PreviewPlayer& preview, const std::vector<Strip>& strips, std::vector<Heard>& heard) : preview_(preview), strips_(strips), heard_(heard) {}
    void Play(const Viewer::ScheduledSound& sound, const Viewer::SoundStart start) override {
        const Strip& strip = strips_[sound.event];
        const auto sent = preview_.PlayBeside(strip.sound, sound.gain, start.at, start.clipOffset);
        if (!sent.Valid()) return; // one that is not heard changes nothing else
        if (heard_.size() == audio_preview::PreviewMixerConfig().maxVoices) heard_.erase(heard_.begin()); // no more are heard
        heard_.push_back({strip.moment.event, sent, sound.gain});
    }
    void StopAll(const Time::TimePoint now) override {
        preview_.Stop(now);
        heard_.clear();
    }

private:
    audio_preview::PreviewPlayer& preview_;
    const std::vector<Strip>& strips_;
    std::vector<Heard>& heard_;
};

double LengthOf(const Audio::Clip& sound) { return static_cast<double>(sound.View().frames) / Audio::kSampleRate; }

// As the game plays it.
float GainOf(const SoundAt& sound, const float volume) { return static_cast<float>(std::clamp(sound.gain * volume, 0.0, static_cast<double>(Audio::kMaxGain))); }

} // namespace

std::string NameOf(const Gui::Speech& speech, const Moment& moment) { return moment.known != nullptr ? speech(moment.known->label) : moment.event; }

std::string SecondsText(const double seconds) {
    std::array<char, 32> text{};
    const auto end = std::to_chars(text.data(), text.data() + text.size(), seconds, std::chars_format::fixed, 2).ptr;
    return {text.data(), end};
}

void Timeline::Show(std::string name, const double seconds, const bool isSame) {
    name_ = std::move(name);
    clock_.durationSeconds = seconds;
    if (!isSame) {
        Stop();
        chosen_.reset();
        hand_.reset();
    }
    clock_.Seek(isSame ? clock_.seconds : 0);
}

void Timeline::Set(std::vector<Strip> strips) { strips_ = std::move(strips); }

const Strip* Timeline::Chosen() const {
    const auto strip = std::ranges::find_if(strips_, [&](const Strip& one) { return IsChosen(one); });
    return strip != strips_.end() ? &*strip : nullptr;
}

void Timeline::Hold(const Moment& was, Moment now) {
    if (!hand_) hand_ = Hand{.was = was, .now = {}};
    hand_->now = std::move(now);
    hand_->isHeld = true;
}

std::optional<Timeline::Hand> Timeline::PutDown() {
    if (hand_ && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        hand_.reset();
        ImGui::ClearActiveID(); // the button still is down: it would go on from there
    }
    if (!hand_ || std::exchange(hand_->isHeld, false)) return std::nullopt;
    return std::exchange(hand_, std::nullopt);
}

Moment Timeline::Now(Moment moment) const {
    if (!hand_) return moment;
    if (moment.Is() == hand_->was.Is()) moment.seconds = hand_->now.seconds;
    if (moment.event == hand_->was.event) moment.sound = hand_->now.sound;
    return moment;
}

void Timeline::Stop() {
    clock_.playing = false;
    if (tried_) clock_.Seek(tried_->back);
    tried_.reset();
    silences_ |= std::exchange(sounds_, false);
}

void Timeline::Try() {
    const Strip* const strip = Chosen();
    if (strip == nullptr || !strip->sound) return;
    Stop();
    const double back = clock_.seconds;
    // The sound takes its own time, however fast the clip goes.
    const double ahead = strip->moment.sound->sync + kBefore;
    clock_.Seek(strip->moment.seconds - ahead * clock_.speed);
    tried_ = Tried{(strip->moment.seconds - clock_.seconds) / clock_.speed - strip->moment.sound->sync + LengthOf(strip->sound), back};
    clock_.playing = true;
}

void Timeline::Play() {
    Stop();
    if (!loops_ && clock_.seconds >= clock_.durationSeconds) clock_.Seek(0);
    clock_.playing = true;
}

void Timeline::Update(audio_preview::PreviewPlayer& preview, const Time::TimePoint now) {
    const double passed = last_ ? std::chrono::duration<double>(now - *last_).count() : 0;
    last_ = now;
    clock_.loop = loops_ && !tried_;
    static_cast<void>(clock_.Advance(passed));
    if (tried_ && (tried_->left -= passed) <= 0) Stop();
    sounds_ |= clock_.playing;
    const auto before = std::exchange(schedule_.sounds, {});
    for (std::size_t at = 0; at < strips_.size() && clock_.durationSeconds > 0; ++at) {
        const Strip& strip = strips_[at];
        if (!strip.sound) continue;
        const Moment moment = Now(strip.moment);
        const float gain = GainOf(*moment.sound, strip.volume);
        schedule_.sounds.push_back({.event = at, .sound = moment.sound->id, .gain = gain, .offsetSeconds = Viewer::StartsAfter(moment.seconds, moment.sound->sync, clock_.durationSeconds, clock_.speed)});
        for (Heard& heard : heard_) {
            if (heard.event == moment.event && heard.gain != gain && preview.SetGain(heard.sound, gain, now)) heard.gain = gain;
        }
    }
    // One that only is louder goes on.
    const auto isSame = [](const Viewer::ScheduledSound& one, const Viewer::ScheduledSound& other) { return one.event == other.event && one.sound == other.sound && one.offsetSeconds == other.offsetSeconds; };
    if (!std::ranges::equal(before, schedule_.sounds, isSame)) ++schedule_.version;
    Sink sink(preview, strips_, heard_);
    if (std::exchange(silences_, false)) {
        playback_.Stop(sink, now); // what is sent next starts anew
        sink.StopAll(now);         // also what the clip's end had left to ring out
    }
    playback_.Update(sink, schedule_, clock_, now, kTiming);
}

void Timeline::UseKeys() {
    const ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput || io.KeyCtrl || io.KeySuper || ImGui::IsAnyMouseDown() || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup)) return;
    if (ImGui::IsKeyPressed(ImGuiKey_Space, false)) IsPlaying() ? Stop() : Play();
    const auto step = [&](const double by) {
        Stop();
        clock_.Seek((std::round(clock_.seconds / kFrame) + by) * kFrame);
    };
    if (ImGui::IsKeyPressed(ImGuiKey_Comma)) step(-1);
    if (ImGui::IsKeyPressed(ImGuiKey_Period)) step(1);
}

void Timeline::DrawControls(const Gui::Speech& speech) {
    UseKeys();
    const bool plays = IsPlaying();
    if (Gui::IconTextButton(plays ? "stop" : "play", speech(plays ? "asset.stop" : "asset.play_clip") + "###play")) plays ? Stop() : Play();
    for (const auto& [speed, text] : kSpeeds) {
        ImGui::SameLine();
        const std::string label = speed == 1 ? speech("asset.speed_one") : std::string(text);
        if (Gui::ChoiceButton(label + "###speed" + text, clock_.speed == speed, color::kOrange)) clock_.speed = speed;
    }
    ImGui::SameLine();
    ImGui::Checkbox((speech("asset.loop") + "###loop").c_str(), &loops_);
}

void Timeline::DrawRows(const Gui::Speech& speech) {
    const ImVec2 low = ImGui::GetCursorScreenPos();
    const ImVec2 space = ImGui::GetContentRegionAvail();
    const Scale scale{low.x + kNames, std::max(space.x - kNames, 1.0F) / (static_cast<float>(std::max(clock_.durationSeconds, kFrame)) * kBeyond)};
    const float ruler = ImGui::GetTextLineHeight() + kApart;
    // Held down anywhere above the sounds, the time goes where the pointer is.
    const float over = ruler + 2 * kRow;
    ImGui::SetCursorScreenPos({scale.left, low.y});
    ImGui::SetNextItemAllowOverlap(); // the markers
    ImGui::InvisibleButton("time", {std::max(space.x - kNames, 1.0F), over});
    if (ImGui::IsItemActive()) {
        Stop();
        chosen_.reset();
        clock_.Seek(scale.Of(ImGui::GetMousePos().x));
    }
    DrawRuler(speech, scale, low, {low.x + space.x, low.y + space.y});
    ImDrawList& list = *ImGui::GetWindowDrawList();
    const auto name = [&](const char* word, const float top) { list.AddText({low.x, top + kApart / 2}, color::kInk, Gui::Shortened(speech(word), kNames - kApart).c_str()); };
    const float clip = low.y + ruler;
    name("asset.clip_row", clip);
    list.AddRectFilled({scale.At(0), clip + 2}, {scale.At(clock_.durationSeconds), clip + kRow - 4}, color::kSoft, 4);
    list.AddRect({scale.At(0), clip + 2}, {scale.At(clock_.durationSeconds), clip + kRow - 4}, color::kOrange, 4);
    list.AddText({scale.At(0) + kApart, clip + kApart / 2}, color::kOrange, Gui::Shortened(name_, static_cast<float>(clock_.durationSeconds) * scale.perSecond - 2 * kApart).c_str());
    name("asset.marker_row", clip + kRow);
    name("asset.sound_row", low.y + over);
    float top = low.y + over;
    for (std::size_t at = 0; at < strips_.size(); ++at) {
        // One of no clip has its row also without a sound: there is nowhere else to click it.
        if (!strips_[at].moment.sound && !strips_[at].moment.place.empty()) continue;
        ImGui::PushID(strips_[at].Id());
        DrawStrip(speech, scale, at, top, low.x + space.x);
        ImGui::PopID();
        top += kStripRow;
    }
    if (top == low.y + over) {
        list.AddText({scale.left, top + kApart / 2}, color::kMuted, speech("asset.no_sounds").c_str());
        top += kStripRow;
    }
    const float foot = std::max(top, low.y + space.y);
    DrawMarkers(speech, scale, clip + kRow, top);
    const float now = scale.At(clock_.seconds);
    list.AddLine({now, clip}, {now, foot}, color::kChosen, 3);
    // As much as is scrolled.
    ImGui::SetCursorScreenPos(low);
    ImGui::Dummy({1, top - low.y});
}

void Timeline::DrawRuler(const Gui::Speech& speech, const Scale& scale, const ImVec2 low, const ImVec2 high) const {
    ImDrawList& list = *ImGui::GetWindowDrawList();
    const auto fits = std::ranges::find_if(kTicks, [&](const double one) { return static_cast<float>(one) * scale.perSecond >= kLeastTick; });
    double tick = fits == kTicks.end() ? kTicks.back() : *fits;
    while (static_cast<float>(tick) * scale.perSecond < kLeastTick) tick *= 2;
    for (int at = 0; scale.At(at * tick) < high.x; ++at) {
        const float x = scale.At(at * tick);
        list.AddLine({x, low.y + ImGui::GetTextLineHeight()}, {x, high.y}, color::kLine);
        const std::string text = speech("asset.seconds", {{"now", SecondsText(at * tick)}});
        if (x + ImGui::CalcTextSize(text.c_str()).x < high.x) list.AddText({x, low.y}, color::kMuted, text.c_str());
    }
}

void Timeline::Pull(const Scale& scale, const Strip& strip, const bool isMarker) {
    if (ImGui::IsItemHovered() || ImGui::IsItemActive()) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    if (ImGui::IsItemActivated()) {
        Stop();
        chosen_ = strip.moment.Is();
    }
    if (!ImGui::IsItemActive() || !ImGui::IsMouseDragging(ImGuiMouseButton_Left)) return;
    const double by = static_cast<double>(ImGui::GetMouseDragDelta(ImGuiMouseButton_Left, 0).x / scale.perSecond);
    const Moment was = hand_ ? hand_->was : strip.moment;
    Moment now = was;
    // A sound at a moment the game does something at moves under it; one that has the moment for itself moves with it.
    if (!isMarker && (was.known != nullptr || was.place.empty())) now.sound->sync = std::clamp(was.sound->sync - by, 0.0, LengthOf(strip.sound));
    else now.seconds = std::clamp(was.seconds + by, 0.0, clock_.durationSeconds);
    Hold(was, std::move(now));
}

void Timeline::DrawMarkers(const Gui::Speech& speech, const Scale& scale, const float top, const float foot) {
    ImDrawList& list = *ImGui::GetWindowDrawList();
    const float middle = top + kRow / 2;
    for (std::size_t at = 0; at < strips_.size(); ++at) {
        const Moment moment = Now(strips_[at].moment);
        // One that was named for a sound is seen at the sound.
        if (moment.place.empty() || (moment.known == nullptr && moment.sound)) continue;
        const double since = clock_.seconds - moment.seconds;
        ImGui::PushID(strips_[at].Id());
        ImGui::SetCursorScreenPos({scale.At(moment.seconds) - kDiamond, middle - kDiamond});
        ImGui::InvisibleButton("marker", {2 * kDiamond, 2 * kDiamond});
        Pull(scale, strips_[at], true);
        ImGui::PopID();
        const ImU32 shade = IsChosen(strips_[at]) || (clock_.playing && since >= 0 && since < kLit * clock_.speed) ? color::kChosen : color::kMuted;
        const float x = scale.At(moment.seconds);
        for (float y = middle + kDiamond; y < foot; y += 8) list.AddLine({x, y}, {x, std::min(y + 4, foot)}, color::kMuted);
        list.AddQuadFilled({x, middle - kDiamond}, {x + kDiamond, middle}, {x, middle + kDiamond}, {x - kDiamond, middle}, shade);
        const std::string name = NameOf(speech, moment);
        const float wide = ImGui::CalcTextSize(name.c_str()).x;
        const float left = x - kDiamond - kApart - wide;
        list.AddText({left > scale.left ? left : x + kDiamond + kApart, middle - ImGui::GetTextLineHeight() / 2}, color::kInk, name.c_str());
    }
}

void Timeline::DrawStrip(const Gui::Speech& speech, const Scale& scale, const std::size_t at, const float top, const float right) {
    ImDrawList& list = *ImGui::GetWindowDrawList();
    Strip& strip = strips_[at];
    const Moment moment = Now(strip.moment);
    const bool isChosen = IsChosen(strip);
    if (!moment.sound) {
        ImGui::SetCursorScreenPos({scale.left, top});
        if (ImGui::Button(("+ " + speech("asset.add_sound_at", {{"name", NameOf(speech, strip.moment)}}) + "###sound").c_str())) {
            Stop();
            chosen_ = moment.Is();
            asks_ = true;
        }
        return;
    }
    const SoundAt& sound = *moment.sound;
    const float foot = top + kStripRow - kApart;
    const double from = moment.seconds - sound.sync;
    const std::string name = moment.place.empty() ? NameOf(speech, strip.moment) + "  " + strip.name : strip.name;
    if (!strip.sound) {
        ImGui::SetCursorScreenPos({scale.left, top});
        ImGui::PushStyleColor(ImGuiCol_Text, color::kError);
        if (ImGui::Selectable((speech("asset.sound_unread", {{"name", name}}) + "###sound").c_str(), isChosen, 0, {right - scale.left, ImGui::GetTextLineHeight()})) chosen_ = moment.Is();
        ImGui::PopStyleColor();
        return;
    }
    const float line = ImGui::GetTextLineHeight() + 2; // the name's underscores
    const ImVec2 low(scale.At(from), top + line);
    const ImVec2 high(std::max(scale.At(from + LengthOf(strip.sound)), low.x + 2), foot);
    // Never left of the rows. The name is hit as well: a short sound is hard to.
    const float left = std::clamp(low.x, scale.left, right - 1);
    const float wide = ImGui::CalcTextSize(name.c_str()).x;
    ImGui::SetCursorScreenPos({left, top});
    ImGui::InvisibleButton("sound", {std::max(std::min(std::max(high.x, left + wide), right) - left, 1.0F), foot - top});
    Pull(scale, strip, false);
    list.PushClipRect({scale.left, top}, {right, foot + 1}, true);
    list.AddText({left, top}, isChosen ? color::kOrange : color::kInk, name.c_str());
    list.AddRectFilled(low, high, isChosen ? color::kSoft : color::kBlueSoft, 4);
    // A long one goes on far beyond the clip.
    const float end = std::min(high.x, right);
    const auto parts = static_cast<std::size_t>(std::max(end - left, 0.0F)) / 2;
    const std::pair<double, double> seen((left - low.x) / (high.x - low.x), (end - low.x) / (high.x - low.x));
    if (strip.wave.size() != parts || strip.seen != seen) strip.wave = WaveOf(strip.sound, parts, seen.first, seen.second);
    strip.seen = seen;
    const float middle = (low.y + foot) / 2;
    const float half = (foot - low.y) / 2 - 2;
    float x = left;
    for (const WavePart& part : strip.wave) {
        list.AddRectFilled({x, middle - part.high * half}, {x + 1, std::max(middle - part.low * half, middle - part.high * half + 1)}, isChosen ? color::kOrange : color::kMuted);
        x += 2;
    }
    list.AddRect(low, high, isChosen ? color::kOrange : color::kMuted, 4, 0, isChosen ? 3.0F : 1.0F);
    // What is at the moment.
    const float there = scale.At(moment.seconds);
    list.AddLine({there, low.y}, {there, foot}, color::kInk, 2);
    list.PopClipRect();
}

} // namespace editor::assets::gui
