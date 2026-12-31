#include "client/TimelineSounds.hpp"

#include "gyo/GameConfig.hpp"

#include "engine/audio/AudioFormat.hpp"
#include "engine/base/Log.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace object_fps_pvp::client {

namespace AU = GYO::Engine::Audio;
namespace Base = GYO::Engine::Base;
namespace TL = GYO::Engine::Timeline;
namespace TM = GYO::Engine::Time;
namespace WTL = GYO::Engine::WorldTimeline;

namespace {

using Cause = WTL::TimelineSegmentCause;

// Two offsets this near are one place in the file: an editor writes seconds with few decimals.
constexpr float kSamePlace = 0.001F;
// The mixer begins a request its schedule delay after its time. A time this long gone is still in time for it, and the
// rest of the delay is for the block that is being mixed.
constexpr TM::Duration kStillInTime = AU::MixerConfig{}.scheduleDelay / 2;
// How long after a fade in is over on the clock it is for the mixer, too: its delay and a block.
constexpr double kMixerBehind = 0.1;

double InSeconds(const TM::Duration duration) { return std::chrono::duration<double>(duration).count(); }
TM::Duration Seconds(const double seconds) {
    return std::chrono::duration_cast<TM::Duration>(std::chrono::duration<double>(seconds));
}

const TL::Segments* SoundsOf(const SoundMoment& at, const std::uint32_t track) {
    if (at.timeline == nullptr || track >= at.timeline->Data().tracks.size()) return nullptr;
    const TL::Track& found = at.timeline->Data().tracks[track];
    return found.kind == kTimelineSoundTrack ? TL::BodyOf<TL::Segments>(found) : nullptr;
}

// Whether the second goes on in the file where the first ends, at the same moment, with no fade asked for between them: one
// sound cut in two and not moved.
bool OneSound(const TL::Segment& first, const present::SegmentSound& firstHeard, const TL::Segment& second, const present::SegmentSound& secondHeard) {
    return first.asset == second.asset && first.end == second.start &&
           std::abs(first.offset + (first.end - first.start) - second.offset) <= kSamePlace && !firstHeard.fadeOut.has_value() && !secondHeard.fadeIn.has_value();
}

bool Same(const present::StereoGains& a, const present::StereoGains& b) { return a.left == b.left && a.right == b.right; }

} // namespace

void TimelineSounds::Follow(const std::span<const WTL::TimelineSegment* const> moves, const SoundMoment& at,
                            const present::SoundSettings& settings, const ClipOf& clipOf) {
    if (out_ == nullptr) return;
    for (const WTL::TimelineSegment* move : moves) {
        if (move->player != at.player) continue;
        if (move->entered) {
            Enter(*move, at, settings, clipOf);
            continue;
        }
        const auto leaving = std::ranges::find_if(voices_, [&](const Voice& voice) {
            return !voice.left && voice.track == move->track && voice.index == move->segment;
        });
        if (leaving != voices_.end()) leaving->left = move->cause;
    }
    for (Voice& voice : voices_) {
        if (voice.left) {
            Leave(voice, at);
        } else {
            EndInTime(voice, at);
        }
    }
    std::erase_if(voices_, [](const Voice& voice) { return voice.left.has_value(); });
}

void TimelineSounds::LetGo(const TM::TimePoint now) {
    for (Voice& voice : voices_) FadeAway(voice, fades_.letGo, now);
    voices_.clear();
}

void TimelineSounds::Enter(const WTL::TimelineSegment& move, const SoundMoment& at, const present::SoundSettings& settings,
                           const ClipOf& clipOf) {
    const TL::Segments* segments = SoundsOf(at, move.track);
    if (segments == nullptr || move.segment >= segments->size()) return;
    const TL::Segment& segment = (*segments)[move.segment];
    const auto refuse = [&](const std::string& why) {
        TellOnce("the timeline " + std::string(at.name) + ", track " + std::to_string(move.track + 1) + ", segment " +
                 std::to_string(move.segment + 1) + " is not played: " + why);
    };
    std::string error;
    const std::optional<present::SegmentSound> sound = present::ParseSegmentSound(segment.payload, settings, error);
    if (!sound) return refuse(error);
    // The sounds go on by the clock, one second a second.
    if (segment.speed != 1.0F) return refuse("a sound's speed can only be 1");
    // The timeline's dependency: held by the asset store as long as the timeline is.
    const AU::Clip* clip = clipOf(segment.asset);
    if (clip == nullptr) return refuse("its sound " + segment.asset + " is not there");

    const float length = segment.end - segment.start;
    const double fileSeconds = static_cast<double>(clip->View().frames) / static_cast<double>(AU::kSampleRate);
    const bool fileGoesOn = fileSeconds > static_cast<double>(segment.offset + length + kSamePlace);
    Voice next;
    next.track = move.track;
    next.index = move.segment;
    next.segment = segment;
    next.heard = *sound;
    next.gains = present::Grouped(present::CentredGains(sound->volume), sound->group, settings);
    next.fadeOut = std::min(sound->fadeOut.value_or(fileGoesOn ? fades_.edge : 0.0F), length);
    next.handsOver = std::ranges::any_of(*segments, [&](const TL::Segment& other) {
        std::string unused;
        const auto heard = present::ParseSegmentSound(other.payload, settings, unused);
        return heard && OneSound(segment, *sound, other, *heard);
    });

    if (Voice* playing = Continued(move, next, at); playing != nullptr) {
        next.handle = playing->handle;
        next.clipFrom = playing->clipFrom;
        next.since = playing->since;
        next.settled = playing->settled;
        next.ending = playing->ending;
        if (!next.ending && !Same(playing->gains, next.gains)) {
            const TM::TimePoint seam = std::max(at.now - Seconds(at.time - segment.start), at.now - kStillInTime);
            static_cast<void>(out_->SetGain(next.handle, next.gains.left, next.gains.right, seam, Seconds(fades_.edge)));
        }
        *playing = std::move(next);
        return;
    }

    // A frame comes a little after the segment's start: still in time for the mixer, it begins there, with the file's first
    // sample. Any later, it is joined part way through.
    const double into = std::max(0.0, static_cast<double>(at.time - segment.start));
    const double back = into <= InSeconds(kStillInTime) ? into : 0.0;
    const double joinedAt = into - back;
    const double from = std::max(0.0, static_cast<double>(move.clipTime) - back);
    if (from >= fileSeconds) return;
    const float least = joinedAt > 0.0 || (!sound->fadeIn && segment.offset > 0.0F) ? fades_.edge : 0.0F;
    const float asked = sound->fadeIn.value_or(0.0F) - static_cast<float>(joinedAt);
    // It comes in before it goes out: a fade in longer than what is left would never be heard. (Handed over, it has the
    // segments after this one, too.)
    const float fadeOut = next.handsOver ? 0.0F : next.fadeOut;
    const float ends = next.handsOver ? at.timeline->Data().duration : segment.end;
    const float lasts = std::max(0.0F, ends - segment.start - static_cast<float>(joinedAt));
    const float fadeIn = std::min(std::max(asked, least), std::max(lasts - fadeOut, lasts / 2.0F));
    // Joined while it fades out already, it comes in no louder than it would be by then.
    const float level = fadeOut > 0.0F ? std::clamp((lasts - fadeIn) / fadeOut, 0.0F, 1.0F) : 1.0F;
    const present::StereoGains whole{next.gains.left * level, next.gains.right * level};
    const present::StereoGains first = fadeIn > 0.0F ? present::StereoGains{} : whole;
    const TM::TimePoint begins = at.now - Seconds(back);
    next.handle = out_->Play(AU::PlayRequest{.clip = *clip, .at = begins, .gainLeft = first.left, .gainRight = first.right,
                                             .clipOffset = static_cast<std::uint32_t>(std::lround(from * static_cast<double>(AU::kSampleRate)))});
    if (!next.handle) return;
    next.clipFrom = from;
    next.since = at.real - back;
    next.settled = next.since;
    if (fadeIn > 0.0F) {
        static_cast<void>(out_->SetGain(next.handle, whole.left, whole.right, begins, Seconds(fadeIn)));
        next.settled += static_cast<double>(fadeIn) + kMixerBehind;
    }
    voices_.push_back(std::move(next));
}

TimelineSounds::Voice* TimelineSounds::Continued(const WTL::TimelineSegment& move, const Voice& next, const SoundMoment& at) {
    for (Voice& voice : voices_) {
        if (!voice.left || voice.track != next.track || voice.segment.asset != next.segment.asset) continue;
        const bool before = OneSound(voice.segment, voice.heard, next.segment, next.heard);
        if (move.cause == Cause::Time && before && !voice.ending) return &voice;
        if (move.cause != Cause::Jump) continue;
        const bool after = OneSound(next.segment, next.heard, voice.segment, voice.heard);
        const double heardNow = voice.clipFrom + (at.real - voice.since);
        if ((voice.index == next.index || before || after) && std::abs(heardNow - static_cast<double>(move.clipTime)) <= kSoundStaysWithin) return &voice;
    }
    return nullptr;
}

void TimelineSounds::EndInTime(Voice& voice, const SoundMoment& at) {
    voice.endsAt = at.now + Seconds(voice.segment.end - at.time);
    if (voice.ending || voice.handsOver || at.time < voice.segment.end - voice.fadeOut || at.real < voice.settled) return;
    SendEnd(voice, at);
}

void TimelineSounds::Leave(Voice& voice, const SoundMoment& at) {
    switch (*voice.left) {
    case Cause::Time:
        if (!voice.ending) SendEnd(voice, at);
        return;
    case Cause::Jump:
    case Cause::Loop: return FadeAway(voice, fades_.cut, at.now);
    case Cause::Run:
    case Cause::Replace: return FadeAway(voice, fades_.letGo, at.now);
    }
}

// Its fade out and its stop, both at their own moments of the timeline: a frame comes a little after them. Too late for the
// mixer to begin then (a frame that hung), it goes on until now, and still does not click.
void TimelineSounds::SendEnd(Voice& voice, const SoundMoment& at) {
    const TM::TimePoint end = at.now + Seconds(voice.segment.end - at.time);
    const TM::TimePoint begin = std::max(end - Seconds(voice.fadeOut), at.now - kStillInTime);
    const TM::TimePoint stop = std::max(end, begin + Seconds(std::min(voice.fadeOut, fades_.edge)));
    if (stop > begin && voice.fadeOut > 0.0F) static_cast<void>(out_->SetGain(voice.handle, 0.0F, 0.0F, begin, stop - begin));
    voice.ending = out_->Stop(voice.handle, stop);
}

// Down to nothing from now, over what is left of it at most.
void TimelineSounds::FadeAway(Voice& voice, const float seconds, const TM::TimePoint now) {
    const TM::Duration over = std::min(Seconds(seconds), std::max(voice.endsAt - now, TM::Duration::zero()));
    if (over > TM::Duration::zero()) static_cast<void>(out_->SetGain(voice.handle, 0.0F, 0.0F, now, over));
    static_cast<void>(out_->Stop(voice.handle, now + over));
}

void TimelineSounds::TellOnce(std::string line) {
    if (!told_.insert(line).second) return;
    Base::Log(Base::LogLevel::Warning, GYO_GAME_ID, line);
}

} // namespace object_fps_pvp::client
