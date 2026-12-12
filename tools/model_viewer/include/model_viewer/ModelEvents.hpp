#pragma once

#include "model_viewer/Error.hpp"

#include "engine/audio/AudioFormat.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// gyo.model_events, the model viewer's own document (README, "The document"): the events of animation clips and the
// sounds those events play, with the model and sound files named by path. The viewer owns the format; AssetBuilder
// reads it and writes what the game reads. Nothing here knows a catalog or the game.
namespace model_viewer {

inline constexpr std::string_view kFormat = "gyo.model_events";
inline constexpr std::uint64_t kVersion = 1;
// The highest gain a sound may have: what the audio Module's mixer plays (Audio::kMaxGain). A game's lower limit is
// the game's, checked where the game's data is made.
inline constexpr double kMaxGain = GYO::Engine::Audio::kMaxGain;

struct Event final {
    double seconds = 0.0; // into the clip, finite and not negative
    std::string name;     // not empty
};

// The events of one clip of one model, in the order of their seconds (equal seconds keep the order they were added).
struct ClipEvents final {
    std::string model; // the model file
    std::string clip;  // the clip's name in it, not empty
    std::vector<Event> events;
};

struct EventSound final {
    std::string sound;                 // the sound file
    std::optional<double> syncSeconds; // the moment of the sound that meets the event; none: its start
    double gain = 1.0;                 // in [0, kMaxGain]
    std::optional<std::string> group;  // not empty when given
};

struct NamedSound final {
    std::string event; // not empty; need not be an event of a clip
    EventSound sound;
};

// A document. The paths (model, sound, previewMesh) are written relative to the document's folder with '/' (see
// References.hpp); the Viewer holds them as absolute paths while it edits.
struct ModelEvents final {
    std::optional<std::string> previewMesh; // a model to show the clips on; the preview's only
    std::vector<ClipEvents> clips;
    std::vector<NamedSound> sounds; // one per event name, in the order written

    [[nodiscard]] const ClipEvents* FindClip(std::string_view model, std::string_view clip) const noexcept;
    [[nodiscard]] const NamedSound* FindSound(std::string_view event) const noexcept;
};

// Field by field; seconds, sync seconds and gains bit for bit.
[[nodiscard]] bool operator==(const ModelEvents& left, const ModelEvents& right) noexcept;

// The rules a document keeps on its own (no file is opened): every path a relative reference (CheckReference), every
// name not empty, one entry per (model, clip) and per sound event, a clip with at least one event, its events in
// order, the seconds and sync seconds finite and not negative, the gain finite and in [0, kMaxGain]. InvalidDocument
// naming the first value that breaks one, as clips[0].events[1].seconds, or InvalidReference for a path.
[[nodiscard]] Result<void> CheckModelEvents(const ModelEvents& events);

// The text of version 1: two-space indentation, members in the order above, numbers in the shortest form that reads
// back as the same double. Empty when a text is not UTF-8 or a number is not finite.
[[nodiscard]] std::string ModelEventsText(const ModelEvents& events);

// InvalidDocument for text that is not version 1 with exactly its members, or breaks CheckModelEvents.
[[nodiscard]] Result<ModelEvents> ParseModelEvents(std::string_view text);

} // namespace model_viewer
