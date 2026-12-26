#pragma once

#include <atomic>
#include <cstdint>
#include <limits>
#include <vector>

#include "engine/audio/AudioError.hpp"
#include "engine/audio/Clip.hpp"
#include "engine/base/Result.hpp"
#include "engine/base/Span.hpp"

namespace GYO::Engine::Audio::Detail {

// One play whose start is already a sample position of the output. Signed, so
// a time before the first rendered frame is a position too (and is late).
struct ScheduledPlay final {
    // The clip's samples, which the caller keeps valid until the voice ends
    // (reported in Ended() under a nonzero lease mark).
    ClipView clip;
    std::int64_t startFrame = 0;
    float gainLeft = 1.0f;
    float gainRight = 1.0f;
    std::uint64_t cookie = 0; // opaque to the voice mixer; Stop and SetGain match it
    std::uint64_t lease = 0;  // opaque to the voice mixer; 0 is reported nowhere
    bool loop = false;        // the clip starts again from its first frame each time it ends
    std::uint32_t clipOffset = 0; // the clip frame the first pass starts from
};

enum class StartOutcome : std::uint8_t { OnTime, Late, NoVoice };

// One voice as the audio thread sees it after a Render, for publishing.
struct VoiceState final {
    bool active = false;
    bool started = false;        // it has contributed at least its first frame
    std::uint64_t cookie = 0;
    std::uint32_t position = 0;  // the next clip frame to mix, counted from frame 0
};

// What one Stop call did: how many voices it stopped, and whether any of them
// had started and was stopped at a frame already rendered.
struct StopResult final {
    std::uint32_t stopped = 0;
    bool late = false;
};

// What one SetGain call did: how many voices it changed, and whether it changed
// a started voice from a frame already rendered.
struct GainResult final {
    std::uint32_t changed = 0;
    bool late = false;
};

struct VoiceMixerStats final {
    std::uint64_t accepted = 0;      // Schedule calls; onTime + late + noVoice
    std::uint64_t onTime = 0;
    std::uint64_t late = 0;          // started at the next frame to render instead
    std::uint64_t noVoice = 0;       // dropped: every voice was busy
    std::uint64_t maxLateFrames = 0;
    std::uint64_t renderedFrames = 0;
    std::uint64_t clippedSamples = 0; // output samples saturated to int16
};

// The sample-domain core of the mixer: a fixed set of voices, each playing one
// clip from a start frame, mixed in integer arithmetic so the output depends
// only on the clips, the scheduled plays and the frames rendered, never on how
// the output is split into blocks. Schedule, Stop and Render run on one thread
// (the audio thread); Stats and SetMasterGain may run on any thread.
//
// The renderedFrames counter is the authority for where playback is; nothing
// outside the mixer keeps a copy of it to decide anything.
class VoiceMixer final {
public:
    // Fails with InvalidConfig when maxVoices is zero or above 1024.
    [[nodiscard]] static Base::Result<VoiceMixer, AudioError> Create(std::uint32_t maxVoices);

    VoiceMixer(VoiceMixer&& other) noexcept;
    VoiceMixer& operator=(VoiceMixer&&) = delete;
    VoiceMixer(const VoiceMixer&) = delete;
    VoiceMixer& operator=(const VoiceMixer&) = delete;
    ~VoiceMixer() = default;

    // A clip without frames and a gain outside [0, kMaxGain] are Programmer
    // Errors. A start before the next frame to render is late: the voice starts
    // at that frame instead. Allocates nothing.
    StartOutcome Schedule(const ScheduledPlay& play);
    // The same without the checks, for the audio thread: the caller has already
    // checked the clip and the gains (Mixer's Submitter does, on its producer).
    StartOutcome ScheduleChecked(const ScheduledPlay& play) noexcept;

    // The audio thread. Stops every sounding or scheduled voice whose cookie,
    // masked, equals cookie: a voice that has not started is freed at once when
    // stopFrame is at or before its start, else it ends at stopFrame; a voice
    // that has started ends at stopFrame, or is freed at once when stopFrame is
    // at or before the next frame to render (late when before it). The earliest
    // stop frame of a voice wins.
    StopResult Stop(std::uint64_t cookie, std::uint64_t mask, std::int64_t stopFrame) noexcept;

    // The audio thread. Every sounding or scheduled voice whose cookie equals
    // cookie moves from the gain it has at the next frame to render, held until
    // startFrame (or that next frame, late, when startFrame is before it), to
    // the new gains linearly over rampFrames frames; a change it had not finished
    // is replaced. A gain is a function of the output frame only, so the output
    // does not depend on how blocks split it once the change is taken.
    GainResult SetGain(std::uint64_t cookie, std::int64_t startFrame, std::uint32_t rampFrames, float gainLeft,
                       float gainRight) noexcept;

    // The audio thread. The lease marks of the voices that ended (reached their
    // end or stop frame, or were freed by Stop) since ClearEnded, at most
    // maxVoices of them between two Stop or Render calls: the caller drains them
    // after each.
    [[nodiscard]] Base::ConstSpan<std::uint64_t> Ended() const noexcept {
        return Base::ConstSpan<std::uint64_t>(ended_.data(), endedCount_);
    }
    void ClearEnded() noexcept { endedCount_ = 0; }

    // Fills the interleaved stereo block and advances renderedFrames by its frame
    // count. An odd sample count is the caller's error; it cannot be asserted
    // here (noexcept), so the stray last sample is written as silence.
    // Allocates, locks and waits for nothing.
    void Render(Base::Span<std::int16_t> interleavedOut) noexcept;

    // Any thread. A gain outside [0, kMaxGain] is a Programmer Error.
    void SetMasterGain(float gain);
    [[nodiscard]] VoiceMixerStats Stats() const noexcept;
    [[nodiscard]] std::uint64_t RenderedFrames() const noexcept;
    // The audio thread's next frame to render (the same count, without an atomic).
    [[nodiscard]] std::int64_t NextFrame() const noexcept { return nextFrame_; }
    // The audio thread.
    [[nodiscard]] std::uint32_t VoiceCount() const noexcept { return static_cast<std::uint32_t>(voices_.size()); }
    [[nodiscard]] VoiceState StateOf(std::uint32_t voice) const noexcept {
        const Voice& v = voices_[voice];
        return VoiceState{v.active, v.startFrame < nextFrame_, v.cookie, v.position};
    }

private:
    // A voice's gain on one channel, in Q16: `from` until rampStart, then a
    // straight line to `to` over rampFrames frames, then `to`.
    struct GainRamp final {
        std::int64_t from = 0;
        std::int64_t to = 0;
        [[nodiscard]] std::int64_t At(std::int64_t frame, std::int64_t rampStart, std::uint32_t rampFrames) const noexcept;
    };
    struct Voice final {
        bool active = false;
        bool loop = false;
        std::int64_t startFrame = 0;
        std::int64_t stopFrame = std::numeric_limits<std::int64_t>::max(); // the first frame not mixed
        std::uint64_t cookie = 0;
        std::uint64_t lease = 0;
        std::uint32_t position = 0; // the next clip frame to mix (this pass, when looping)
        GainRamp left;
        GainRamp right;
        std::int64_t rampStart = 0;
        std::uint32_t rampFrames = 0;
        ClipView clip;
    };
    struct Counters final {
        std::atomic<std::uint64_t> accepted{0}, onTime{0}, late{0}, noVoice{0}, maxLateFrames{0};
        std::atomic<std::uint64_t> renderedFrames{0}, clippedSamples{0};
    };

    explicit VoiceMixer(std::uint32_t maxVoices);
    void RenderChunk(std::int16_t* out, std::uint32_t frames) noexcept;
    void End(Voice& voice) noexcept;

    std::vector<Voice> voices_;
    std::vector<std::int64_t> accumulator_; // kChunkFrames * kChannels, allocated once
    std::vector<std::uint64_t> ended_;      // maxVoices lease marks, allocated once
    std::size_t endedCount_ = 0;
    std::int64_t nextFrame_ = 0;            // audio thread's own copy of renderedFrames
    std::atomic<std::int64_t> masterGainQ16_{1 << 16};
    Counters counters_;
};

} // namespace GYO::Engine::Audio::Detail
