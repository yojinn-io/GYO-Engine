#include "editor/assets/gui/Timeline.hpp"

#include "editor/foundation/gui/Icons.hpp"

#include "engine/audio/AudioFormat.hpp"
#include "engine/model/FbxLoader.hpp"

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
constexpr float kStripRow = 40;
constexpr float kApart = 6;
constexpr float kDiamond = 7;
constexpr float kLeastTick = 64;
constexpr double kLit = 0.15; // seconds a marker is lit for
// The clip's keys are that far apart once it is read.
constexpr double kFrame = 1.0 / GYO::Engine::Model::FbxLoader::kBakeRate;

constexpr std::array<std::pair<double, const char*>, 5> kSpeeds{{{0.25, "1/4"}, {0.5, "1/2"}, {1, "1"}, {1.5, "1.5"}, {2, "2"}}};

// A little more than a frame ahead; one that is due longer before a jump than this is not heard after it.
const Viewer::SoundTiming kTiming{.horizon = std::chrono::milliseconds(250), .lateness = std::chrono::milliseconds(100), .mostPerUpdate = 64};

class Sink final : public Viewer::SoundSink {
public:
    Sink(audio_preview::PreviewPlayer& preview, const std::vector<Strip>& strips) : preview_(preview), strips_(strips) {}
    void Play(const Viewer::ScheduledSound& sound, const Viewer::SoundStart start) override {
        static_cast<void>(preview_.PlayBeside(strips_[sound.event].sound, sound.gain, start.at, start.clipOffset)); // one that is not heard changes nothing else
    }
    void StopAll(const Time::TimePoint now) override { preview_.Stop(now); }

private:
    audio_preview::PreviewPlayer& preview_;
    const std::vector<Strip>& strips_;
};

double LengthOf(const Audio::Clip& sound) { return static_cast<double>(sound.View().frames) / Audio::kSampleRate; }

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
    if (!isSame) clock_.playing = false;
    clock_.Seek(isSame ? clock_.seconds : 0);
}

void Timeline::Set(std::vector<Strip> strips) {
    strips_ = std::move(strips);
    ++schedule_.version;
}

void Timeline::Play() {
    if (!clock_.loop && clock_.seconds >= clock_.durationSeconds) clock_.Seek(0);
    clock_.playing = true;
}

void Timeline::Update(audio_preview::PreviewPlayer& preview, const Time::TimePoint now) {
    const double passed = last_ ? std::chrono::duration<double>(now - *last_).count() : 0;
    last_ = now;
    static_cast<void>(clock_.Advance(passed));
    schedule_.sounds.clear();
    for (std::size_t at = 0; at < strips_.size() && clock_.durationSeconds > 0; ++at) {
        const Strip& strip = strips_[at];
        if (!strip.sound) continue;
        schedule_.sounds.push_back({.event = at, .gain = strip.gain, .offsetSeconds = Viewer::StartsAfter(strip.moment.seconds, strip.moment.sound->sync, clock_.durationSeconds, clock_.speed)});
    }
    Sink sink(preview, strips_);
    playback_.Update(sink, schedule_, clock_, now, kTiming);
}

void Timeline::UseKeys() {
    const ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput || io.KeyCtrl || io.KeySuper || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup)) return;
    if (ImGui::IsKeyPressed(ImGuiKey_Space, false)) clock_.playing ? Stop() : Play();
    const auto step = [&](const double by) {
        Stop();
        clock_.Seek((std::round(clock_.seconds / kFrame) + by) * kFrame);
    };
    if (ImGui::IsKeyPressed(ImGuiKey_Comma)) step(-1);
    if (ImGui::IsKeyPressed(ImGuiKey_Period)) step(1);
}

void Timeline::DrawControls(const Gui::Speech& speech) {
    UseKeys();
    if (Gui::IconTextButton(clock_.playing ? "stop" : "play", speech(clock_.playing ? "asset.stop" : "asset.play_clip") + "###play")) clock_.playing ? Stop() : Play();
    for (const auto& [speed, text] : kSpeeds) {
        ImGui::SameLine();
        const std::string label = speed == 1 ? speech("asset.speed_one") : std::string(text);
        if (Gui::ChoiceButton(label + "###speed" + text, clock_.speed == speed, color::kOrange)) clock_.speed = speed;
    }
    ImGui::SameLine();
    ImGui::Checkbox((speech("asset.loop") + "###loop").c_str(), &clock_.loop);
}

void Timeline::DrawRows(const Gui::Speech& speech) {
    const ImVec2 low = ImGui::GetCursorScreenPos();
    const ImVec2 space = ImGui::GetContentRegionAvail();
    const Scale scale{low.x + kNames, std::max(space.x - kNames, 1.0F) / (static_cast<float>(std::max(clock_.durationSeconds, kFrame)) * kBeyond)};
    const float ruler = ImGui::GetTextLineHeight() + kApart;
    // Held down anywhere above the sounds, the time goes where the pointer is.
    const float over = ruler + 2 * kRow;
    ImGui::SetCursorScreenPos({scale.left, low.y});
    ImGui::InvisibleButton("time", {std::max(space.x - kNames, 1.0F), over});
    if (ImGui::IsItemActive()) {
        Stop();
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
        if (!strips_[at].moment.sound) continue;
        DrawStrip(speech, scale, strips_[at], top);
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
    double tick = 0.5;
    while (static_cast<float>(tick) * scale.perSecond < kLeastTick) tick *= 2;
    for (int at = 0; scale.At(at * tick) < high.x; ++at) {
        const float x = scale.At(at * tick);
        list.AddLine({x, low.y + ImGui::GetTextLineHeight()}, {x, high.y}, color::kLine);
        const std::string text = speech("asset.seconds", {{"now", SecondsText(at * tick)}});
        if (x + ImGui::CalcTextSize(text.c_str()).x < high.x) list.AddText({x, low.y}, color::kMuted, text.c_str());
    }
}

void Timeline::DrawMarkers(const Gui::Speech& speech, const Scale& scale, const float top, const float foot) const {
    ImDrawList& list = *ImGui::GetWindowDrawList();
    const float middle = top + kRow / 2;
    for (const Strip& strip : strips_) {
        const Moment& moment = strip.moment;
        // One that was named for a sound is seen at the sound.
        if (moment.place.empty() || (moment.known == nullptr && moment.sound)) continue;
        const double since = clock_.seconds - moment.seconds;
        const ImU32 shade = clock_.playing && since >= 0 && since < kLit * clock_.speed ? color::kChosen : color::kMuted;
        const float x = scale.At(moment.seconds);
        for (float y = middle + kDiamond; y < foot; y += 8) list.AddLine({x, y}, {x, std::min(y + 4, foot)}, color::kMuted);
        list.AddQuadFilled({x, middle - kDiamond}, {x + kDiamond, middle}, {x, middle + kDiamond}, {x - kDiamond, middle}, shade);
        const std::string name = NameOf(speech, moment);
        const float wide = ImGui::CalcTextSize(name.c_str()).x;
        const float left = x - kDiamond - kApart - wide;
        list.AddText({left > scale.left ? left : x + kDiamond + kApart, middle - ImGui::GetTextLineHeight() / 2}, color::kInk, name.c_str());
    }
}

void Timeline::DrawStrip(const Gui::Speech& speech, const Scale& scale, Strip& strip, const float top) const {
    ImDrawList& list = *ImGui::GetWindowDrawList();
    const SoundAt& sound = *strip.moment.sound;
    const float foot = top + kStripRow - kApart;
    const double from = strip.moment.seconds - sound.sync;
    const std::string name = strip.moment.place.empty() ? NameOf(speech, strip.moment) + "  " + strip.name : strip.name;
    if (!strip.sound) {
        list.AddText({scale.At(strip.moment.seconds) + kApart, top + kApart}, color::kError, speech("asset.sound_unread", {{"name", name}}).c_str());
        return;
    }
    const ImVec2 low(scale.At(from), top);
    const ImVec2 high(std::max(scale.At(from + LengthOf(strip.sound)), low.x + 2), foot);
    list.AddRectFilled(low, high, color::kBlueSoft, 4);
    const auto parts = static_cast<std::size_t>(high.x - low.x) / 2;
    if (strip.wave.size() != parts) strip.wave = WaveOf(strip.sound, parts);
    const float middle = (top + foot) / 2;
    const float half = (foot - top) / 2 - 2;
    for (std::size_t at = 0; at < strip.wave.size(); ++at) {
        const float x = low.x + 2 * static_cast<float>(at);
        list.AddRectFilled({x, middle - strip.wave[at].high * half}, {x + 1, std::max(middle - strip.wave[at].low * half, middle - strip.wave[at].high * half + 1)}, color::kMuted);
    }
    list.AddRect(low, high, color::kMuted, 4);
    // Beside a sound that is shorter than its name, and never left of the rows.
    const float wide = ImGui::CalcTextSize(name.c_str()).x;
    const float inside = std::max(low.x, scale.left) + 4;
    const float left = inside + wide < high.x ? inside : high.x + 4;
    list.AddRectFilled({left - 2, top + 2}, {left + wide + 2, top + 2 + ImGui::GetTextLineHeight()}, color::kPanel, 3);
    list.AddText({left, top + 2}, color::kInk, name.c_str());
}

} // namespace editor::assets::gui
