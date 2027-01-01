#include "client/TimelineSounds.hpp"

#include "gyo/GameConfig.hpp"

#include "engine/asset/AssetId.hpp"
#include "engine/audio/AudioFormat.hpp"
#include "engine/base/Log.hpp"
#include "engine/world_timeline/WorldTimelineModule.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace AU = GYO::Engine::Audio;
namespace Base = GYO::Engine::Base;
namespace TL = GYO::Engine::Timeline;
namespace TM = GYO::Engine::Time;
namespace WTL = GYO::Engine::WorldTimeline;

namespace {

// Two moments, or two places in a file, this near are one: an editor writes seconds with few decimals.
constexpr float kSame = 0.001F;
// The mixer begins a request its schedule delay after its time. A time this long gone is still in time for it, and the
// rest of the delay is for the block that is being mixed.
constexpr TM::Duration kStillInTime = AU::MixerConfig{}.scheduleDelay / 2;
// Seconds: a segment is entered by a frame no later than this after its start (20 frames a second), unless the timeline came
// into its middle. There it does not begin in the time before now: the sound jumped away from is still whole then, and the
// two would be heard at once. More than kStillInTime.
constexpr double kFrameLate = 0.05;
// How long after a fade is over on the clock it is for the mixer, too: its delay and a block.
constexpr double kMixerBehind = 0.1;

double InSeconds(const TM::Duration duration) { return std::chrono::duration<double>(duration).count(); }
TM::Duration Seconds(const double seconds) {
    return std::chrono::duration_cast<TM::Duration>(std::chrono::duration<double>(seconds));
}

const TL::Segments* SoundsOf(const TL::Track& track) {
    return track.kind == kTimelineSoundTrack ? TL::BodyOf<TL::Segments>(track) : nullptr;
}

bool IsSame(const float a, const float b) { return std::abs(a - b) <= kSame; }

bool GoesOnWith(const TL::Segment& first, const present::SegmentSound& firstSound, const TL::Segment& second, const present::SegmentSound& secondSound) {
    return first.asset == second.asset && second.start > first.start && IsSame(first.end, second.start) &&
           IsSame(first.offset + (first.end - first.start), second.offset) && !firstSound.fadeOut.has_value() && !secondSound.fadeIn.has_value();
}

bool SameSegment(const TL::Segment& a, const TL::Segment& b) {
    return a.start == b.start && a.end == b.end && a.asset == b.asset && a.offset == b.offset && a.speed == b.speed && a.payload == b.payload;
}

bool SameGains(const present::StereoGains& a, const present::StereoGains& b) { return a.left == b.left && a.right == b.right; }

} // namespace

std::vector<std::vector<std::uint32_t>> ChainsOf(const TL::Segments& segments, const std::span<const std::optional<present::SegmentSound>> sounds) {
    const auto count = static_cast<std::uint32_t>(segments.size());
    std::vector<std::optional<std::uint32_t>> next(count);
    std::vector<bool> isNext(count, false);
    for (std::uint32_t i = 0; i < count; ++i) {
        for (std::uint32_t j = 0; j < count && !next[i]; ++j) {
            if (isNext[j] || !sounds[i] || !sounds[j] || !GoesOnWith(segments[i], *sounds[i], segments[j], *sounds[j])) continue;
            next[i] = j;
            isNext[j] = true;
        }
    }
    std::vector<std::vector<std::uint32_t>> chains;
    for (std::uint32_t i = 0; i < count; ++i) {
        if (isNext[i] || !sounds[i]) continue;
        std::vector<std::uint32_t>& chain = chains.emplace_back();
        for (std::optional<std::uint32_t> at = i; at; at = next[*at]) chain.push_back(*at);
    }
    return chains;
}

const TimelineSounds::Piece& TimelineSounds::Chain::PieceAt(const float time) const {
    const Piece* found = &pieces.front();
    for (const Piece& each : pieces) {
        if (each.start <= time) found = &each;
    }
    return *found;
}

void TimelineSounds::Follow(const SoundMoment& at, const present::SoundSettings& settings, const ClipOf& clipOf) {
    if (out_ == nullptr) return;
    if (at.timeline == nullptr || !at.goesOn) return LetGo(at.now);
    if (!IsRead(*at.timeline)) {
        LetGo(at.now);
        Read(at, settings);
    }
    for (Chain& chain : chains_) {
        if (chain.voice) Keep(chain, at);
        if (!chain.voice && at.time >= chain.start && at.time < chain.end) Begin(chain, at, clipOf);
    }
}

void TimelineSounds::LetGo(const TM::TimePoint now) {
    for (Chain& chain : chains_) {
        if (chain.voice) FadeAway(*chain.voice, fades_.letGo, now);
    }
    chains_.clear();
    read_.clear();
}

bool TimelineSounds::IsRead(const TL::Timeline& timeline) const {
    const std::vector<TL::Track>& tracks = timeline.Data().tracks;
    std::size_t known = 0;
    for (std::size_t i = 0; i < tracks.size(); ++i) {
        const TL::Segments* segments = SoundsOf(tracks[i]);
        if (segments == nullptr) continue;
        if (known == read_.size() || read_[known].first != i || !std::ranges::equal(read_[known].second, *segments, SameSegment)) return false;
        ++known;
    }
    return known == read_.size();
}

void TimelineSounds::Read(const SoundMoment& at, const present::SoundSettings& settings) {
    const std::vector<TL::Track>& tracks = at.timeline->Data().tracks;
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        const TL::Segments* const found = SoundsOf(tracks[track]);
        if (found == nullptr) continue;
        const TL::Segments& segments = *found;
        read_.emplace_back(track, segments);
        const auto nameOf = [&](const std::size_t segment) {
            return "the timeline " + std::string(at.name) + ", track " + std::to_string(track + 1) + ", segment " + std::to_string(segment + 1);
        };
        std::vector<std::optional<present::SegmentSound>> sounds;
        for (std::size_t i = 0; i < segments.size(); ++i) {
            std::string error;
            std::optional<present::SegmentSound> sound = present::ParseSegmentSound(segments[i].payload, settings, error);
            // The sounds go on by the clock, one second a second.
            if (sound && segments[i].speed != 1.0F) {
                sound.reset();
                error = "a sound's speed can only be 1";
            }
            if (sound && segments[i].offset < 0.0F) {
                sound.reset();
                error = "it begins before its sound does (offset)";
            }
            if (!sound) TellOnce(nameOf(i) + " is not played: " + error);
            sounds.push_back(sound);
        }
        for (const std::vector<std::uint32_t>& members : ChainsOf(segments, sounds)) {
            const TL::Segment& first = segments[members.front()];
            const TL::Segment& last = segments[members.back()];
            Chain chain{.name = nameOf(members.front()), .asset = first.asset, .start = first.start, .end = last.end, .offset = first.offset,
                        .fadeIn = sounds[members.front()]->fadeIn, .fadeOut = sounds[members.back()]->fadeOut, .lastLength = last.end - last.start,
                        .pieces = {}, .voice = std::nullopt};
            if (chain.fadeIn) chain.fadeIn = std::min(*chain.fadeIn, first.end - first.start);
            if (chain.fadeOut) chain.fadeOut = std::min(*chain.fadeOut, chain.lastLength);
            for (const std::uint32_t member : members) {
                const present::SegmentSound& sound = *sounds[member];
                chain.pieces.push_back({segments[member].start, present::Grouped(present::CentredGains(sound.volume), sound.group, settings)});
            }
            chains_.push_back(std::move(chain));
        }
    }
}

void TimelineSounds::Begin(Chain& chain, const SoundMoment& at, const ClipOf& clipOf) {
    // The timeline's dependency: held by the asset store as long as the timeline is.
    const AU::Clip* clip = clipOf(chain.asset);
    if (clip == nullptr) return TellOnce(chain.name + " is not played: its sound " + chain.asset + " is not there");
    // A frame comes a little after the start: as far as the mixer is still in time for it, it begins there, with the file's
    // first sample. Otherwise it is joined part way through.
    const double into = static_cast<double>(at.time - chain.start);
    const double back = into <= kFrameLate ? std::min(into, InSeconds(kStillInTime)) : 0.0;
    const double joinedAt = into - back;
    const double from = static_cast<double>(chain.offset) + joinedAt;
    const double fileSeconds = static_cast<double>(clip->View().frames) / static_cast<double>(AU::kSampleRate);
    if (static_cast<double>(chain.offset) >= fileSeconds) return TellOnce(chain.name + " is not played: its sound is over before it begins (offset)");
    if (from >= fileSeconds) return;

    const bool fileGoesOn = fileSeconds > static_cast<double>(chain.offset + (chain.end - chain.start) + kSame);
    const float fadeOut = std::min(chain.fadeOut.value_or(fileGoesOn ? fades_.edge : 0.0F), chain.lastLength);
    const float remains = chain.end - chain.start - static_cast<float>(joinedAt);
    // Joined while it fades out, it comes in no louder than it would be by then, and what is left of the fade is sent once
    // the mixer has it there: for less there is no time.
    if (joinedAt > 0.0 && remains < fadeOut && static_cast<double>(remains) < kMixerBehind) return;
    const float least = joinedAt > 0.0 || (!chain.fadeIn && chain.offset > 0.0F) ? fades_.edge : 0.0F;
    const float asked = chain.fadeIn.value_or(0.0F) - static_cast<float>(joinedAt);
    // It comes in before it goes out: a fade in over all that is left would never be heard. (Without room
    // for both, half of what is left is the fade in's.)
    const float fadeIn = std::min(std::max(asked, least), std::max(remains - fadeOut, remains / 2.0F));
    const float level = fadeOut > 0.0F ? std::clamp((remains - fadeIn) / fadeOut, 0.0F, 1.0F) : 1.0F;

    Voice voice;
    voice.gains = chain.PieceAt(at.time).gains;
    const present::StereoGains whole{voice.gains.left * level, voice.gains.right * level};
    const present::StereoGains first = fadeIn > 0.0F ? present::StereoGains{} : whole;
    const TM::TimePoint begins = at.now - Seconds(back);
    voice.handle = out_->Play(AU::PlayRequest{.clip = *clip, .at = begins, .gainLeft = first.left, .gainRight = first.right,
                                              .clipOffset = static_cast<std::uint32_t>(std::lround(from * static_cast<double>(AU::kSampleRate)))});
    if (!voice.handle) return;
    voice.fadeOut = fadeOut;
    voice.clipFrom = from;
    voice.since = at.clock - back;
    voice.settled = voice.since;
    if (fadeIn > 0.0F) {
        static_cast<void>(out_->SetGain(voice.handle, whole.left, whole.right, begins, Seconds(fadeIn)));
        voice.settled += static_cast<double>(fadeIn) + kMixerBehind;
    }
    voice.endsAt = at.now + Seconds(chain.end - at.time);
    chain.voice = voice;
}

void TimelineSounds::Keep(Chain& chain, const SoundMoment& at) {
    Voice& voice = *chain.voice;
    const double heard = voice.clipFrom + (at.clock - voice.since);
    const double due = static_cast<double>(chain.offset + (at.time - chain.start));
    if (at.time < chain.start || std::abs(heard - due) > kSoundStaysWithin) {
        FadeAway(voice, fades_.cut, at.now);
        chain.voice.reset();
        return;
    }
    voice.endsAt = at.now + Seconds(chain.end - at.time);
    const bool over = at.time >= chain.end;
    const Piece& piece = chain.PieceAt(at.time);
    if (!voice.ending && !over && at.clock >= voice.settled && !SameGains(voice.gains, piece.gains)) {
        const TM::TimePoint seam = std::max(at.now - Seconds(at.time - piece.start), at.now - kStillInTime);
        if (out_->SetGain(voice.handle, piece.gains.left, piece.gains.right, seam, Seconds(fades_.edge))) {
            voice.gains = piece.gains;
            voice.settled = at.clock + static_cast<double>(fades_.edge) + kMixerBehind;
        }
    }
    if (!voice.ending && (over || (at.time >= chain.end - voice.fadeOut && at.clock >= voice.settled))) SendEnd(voice, at.now);
    // (No room for its stop: it is sent again.)
    if (over && voice.ending) chain.voice.reset();
}

// Its fade out and its stop, both at their own moments of the timeline: a frame comes a little after them. Too late for the
// mixer to begin then (a frame that hung), it goes on until now, and still does not click.
void TimelineSounds::SendEnd(Voice& voice, const TM::TimePoint now) {
    const TM::TimePoint begin = std::max(voice.endsAt - Seconds(voice.fadeOut), now - kStillInTime);
    const TM::TimePoint stop = std::max(voice.endsAt, begin + Seconds(std::min(voice.fadeOut, fades_.edge)));
    if (stop > begin && voice.fadeOut > 0.0F) static_cast<void>(out_->SetGain(voice.handle, 0.0F, 0.0F, begin, stop - begin));
    voice.ending = out_->Stop(voice.handle, stop);
}

// Down to nothing from now, over what is left of it at most.
void TimelineSounds::FadeAway(const Voice& voice, const float seconds, const TM::TimePoint now) {
    const TM::Duration over = std::min(Seconds(seconds), std::max(voice.endsAt - now, TM::Duration::zero()));
    if (over > TM::Duration::zero()) static_cast<void>(out_->SetGain(voice.handle, 0.0F, 0.0F, now, over));
    static_cast<void>(out_->Stop(voice.handle, now + over));
}

void TimelineSounds::TellOnce(std::string line) {
    const auto [said, isNew] = told_.insert(std::move(line));
    if (isNew) Base::Log(Base::LogLevel::Warning, GYO_GAME_ID, *said);
}

void FollowPlayer(TimelineSounds& sounds, const std::string_view name, const WTL::TimelinePlayer& player, const WTL::TimelineStatus& status,
                  const GYO::Engine::WorldAsset::AssetView& view, const GYO::Engine::WorldTime::ActiveTime& active,
                  const GYO::Engine::WorldTime::RealTime& real, const present::SoundSettings& settings) {
    // (The active time's hangs are shorter than the real one's: by the other clock a hang would look like a jump.)
    const auto elapsed = player.clock == WTL::TimelineClock::Real ? real.elapsed : active.elapsed;
    const SoundMoment at{.name = name, .timeline = WTL::TimelineOf(player, view), .time = player.playhead.time,
                         .goesOn = status.activity != WTL::TimelineActivity::Paused, .clock = static_cast<double>(elapsed) / 1e9,
                         .now = TM::MonotonicClock::now()};
    sounds.Follow(at, settings, [&view](const std::string& asset) { return view.Get(A::AssetRef<AU::Clip>(A::AssetId(asset))); });
}

} // namespace object_fps_pvp::client
