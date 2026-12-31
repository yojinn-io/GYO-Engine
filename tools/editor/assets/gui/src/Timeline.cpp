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
    if (!isSame) {
        Stop();
        chosen_.reset();
        isPulled_ = false;
    }
    clock_.Seek(isSame ? clock_.seconds : 0);
}

void Timeline::Set(std::vector<Strip> strips) {
    strips_ = std::move(strips);
    ++schedule_.version;
}

void Timeline::PlayAround(const double from, const double to) {
    around_ = Around{std::min(to, clock_.durationSeconds), around_ ? around_->back : clock_.seconds};
    clock_.Seek(from);
    clock_.playing = true;
}

void Timeline::Play() {
    around_.reset();
    if (!clock_.loop && clock_.seconds >= clock_.durationSeconds) clock_.Seek(0);
    clock_.playing = true;
}

void Timeline::Update(audio_preview::PreviewPlayer& preview, const Time::TimePoint now) {
    const double passed = last_ ? std::chrono::duration<double>(now - *last_).count() : 0;
    last_ = now;
    static_cast<void>(clock_.Advance(passed));
    if (around_ && clock_.playing && clock_.seconds >= around_->to) {
        const double back = around_->back;
        Stop();
        clock_.Seek(back);
    }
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
        ImGui::PushID(("strip" + std::to_string(at)).c_str());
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
    double tick = 0.5;
    while (static_cast<float>(tick) * scale.perSecond < kLeastTick) tick *= 2;
    for (int at = 0; scale.At(at * tick) < high.x; ++at) {
        const float x = scale.At(at * tick);
        list.AddLine({x, low.y + ImGui::GetTextLineHeight()}, {x, high.y}, color::kLine);
        const std::string text = speech("asset.seconds", {{"now", SecondsText(at * tick)}});
        if (x + ImGui::CalcTextSize(text.c_str()).x < high.x) list.AddText({x, low.y}, color::kMuted, text.c_str());
    }
}

void Timeline::Hold(const Scale& scale, const std::size_t at, const bool isMarker) {
    if (ImGui::IsItemHovered() || ImGui::IsItemActive()) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    if (ImGui::IsItemActivated()) {
        Stop();
        chosen_ = at;
    }
    const auto pull = [&](const bool isBegin, const bool isEnd) {
        pull_ = Pull{isBegin, isEnd, isMarker, static_cast<double>(ImGui::GetMouseDragDelta(ImGuiMouseButton_Left, 0).x / scale.perSecond)};
    };
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) pull(!std::exchange(isPulled_, true), false);
    else if (ImGui::IsItemDeactivated() && std::exchange(isPulled_, false)) pull(false, true);
}

void Timeline::DrawMarkers(const Gui::Speech& speech, const Scale& scale, const float top, const float foot) {
    ImDrawList& list = *ImGui::GetWindowDrawList();
    const float middle = top + kRow / 2;
    for (std::size_t at = 0; at < strips_.size(); ++at) {
        const Moment& moment = strips_[at].moment;
        // One that was named for a sound is seen at the sound.
        if (moment.place.empty() || (moment.known == nullptr && moment.sound)) continue;
        const double since = clock_.seconds - moment.seconds;
        ImGui::PushID(("strip" + std::to_string(at)).c_str());
        ImGui::SetCursorScreenPos({scale.At(moment.seconds) - kDiamond, middle - kDiamond});
        ImGui::InvisibleButton("marker", {2 * kDiamond, 2 * kDiamond});
        Hold(scale, at, true);
        ImGui::PopID();
        const ImU32 shade = chosen_ == at || (clock_.playing && since >= 0 && since < kLit * clock_.speed) ? color::kChosen : color::kMuted;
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
    const bool isChosen = chosen_ == at;
    if (!strip.moment.sound) {
        ImGui::SetCursorScreenPos({scale.left, top});
        if (ImGui::Selectable((speech("asset.no_sound_at", {{"name", NameOf(speech, strip.moment)}}) + "###sound").c_str(), isChosen, 0, {right - scale.left, ImGui::GetTextLineHeight()})) chosen_ = at;
        return;
    }
    const SoundAt& sound = *strip.moment.sound;
    const float foot = top + kStripRow - kApart;
    const double from = strip.moment.seconds - sound.sync;
    const std::string name = strip.moment.place.empty() ? NameOf(speech, strip.moment) + "  " + strip.name : strip.name;
    if (!strip.sound) {
        ImGui::SetCursorScreenPos({scale.left, top});
        ImGui::PushStyleColor(ImGuiCol_Text, color::kError);
        if (ImGui::Selectable((speech("asset.sound_unread", {{"name", name}}) + "###sound").c_str(), isChosen, 0, {right - scale.left, ImGui::GetTextLineHeight()})) chosen_ = at;
        ImGui::PopStyleColor();
        return;
    }
    const ImVec2 low(scale.At(from), top);
    const ImVec2 high(std::max(scale.At(from + LengthOf(strip.sound)), low.x + 2), foot);
    // Beside a sound that is shorter than its name, and never left of the rows.
    const float wide = ImGui::CalcTextSize(name.c_str()).x;
    const float inside = std::max(low.x, scale.left) + 4;
    const float left = inside + wide < high.x ? inside : high.x + 4;
    const float seen = std::clamp(low.x, scale.left, right - 1);
    ImGui::SetCursorScreenPos({seen, top});
    ImGui::InvisibleButton("sound", {std::max(std::min(std::max(high.x, left + wide), right) - seen, 1.0F), foot - top}); // a short one is hard to hit
    Hold(scale, at, false);
    list.PushClipRect({scale.left, top}, {right, foot + 1}, true);
    list.AddRectFilled(low, high, isChosen ? color::kSoft : color::kBlueSoft, 4);
    const auto parts = static_cast<std::size_t>(high.x - low.x) / 2;
    if (strip.wave.size() != parts) strip.wave = WaveOf(strip.sound, parts);
    const float middle = (top + foot) / 2;
    const float half = (foot - top) / 2 - 2;
    float x = low.x;
    for (const WavePart& part : strip.wave) {
        list.AddRectFilled({x, middle - part.high * half}, {x + 1, std::max(middle - part.low * half, middle - part.high * half + 1)}, isChosen ? color::kOrange : color::kMuted);
        x += 2;
    }
    list.AddRect(low, high, isChosen ? color::kOrange : color::kMuted, 4, 0, isChosen ? 3.0F : 1.0F);
    list.AddRectFilled({left - 2, top + 2}, {left + wide + 2, top + 2 + ImGui::GetTextLineHeight()}, color::kPanel, 3);
    list.AddText({left, top + 2}, color::kInk, name.c_str());
    list.PopClipRect();
}

} // namespace editor::assets::gui
