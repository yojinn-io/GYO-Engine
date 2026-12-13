#pragma once

#include "model_viewer/Error.hpp"

#include "engine/audio/AudioFormat.hpp"

#include <cstddef>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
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
    std::string name{};   // not empty
};

// The events of one clip of one model, in the order of their seconds (equal seconds keep the order they were added).
struct ClipEvents final {
    std::string model{}; // the model file
    std::string clip{};  // the clip's name in it, not empty
    std::vector<Event> events{};
};

struct EventSound final {
    std::string sound{};                 // the sound file
    std::optional<double> syncSeconds{}; // the moment of the sound that meets the event; none: its start
    double gain = 1.0;                   // in [0, kMaxGain]
    std::optional<std::string> group{};  // not empty when given
};

struct NamedSound final {
    std::string event{}; // not empty; need not be an event of a clip
    EventSound sound{};
};

// A document. The paths (model, sound, previewMesh) are written as references relative to the document (see
// References.hpp); the Viewer holds them as absolute host paths while it edits.
struct ModelEvents final {
    std::optional<std::string> previewMesh{}; // a model to show the clips on; the preview's only
    std::vector<ClipEvents> clips{};
    std::vector<NamedSound> sounds{}; // one per event name, in the order written

    [[nodiscard]] const ClipEvents* FindClip(std::string_view model, std::string_view clip) const noexcept;
    [[nodiscard]] const NamedSound* FindSound(std::string_view event) const noexcept;
};

// Field by field; seconds, sync seconds and gains bit for bit.
[[nodiscard]] bool operator==(const ModelEvents& left, const ModelEvents& right) noexcept;

// A path member of a document by what it belongs to, not by where it is (a clip's index changes as clips come and
// go): the preview mesh, the model of the clip (model, clip), the sound of an event.
struct PathField final {
    enum class Kind : std::uint8_t { PreviewMesh, ClipModel, Sound };
    Kind kind = Kind::PreviewMesh;
    std::string model; // ClipModel: the clip's model, as the document holds it
    std::string clip;  // ClipModel
    std::string event; // Sound
    [[nodiscard]] static PathField OfPreviewMesh() { return {}; }
    [[nodiscard]] static PathField OfClip(std::string model, std::string clip) {
        return {.kind = Kind::ClipModel, .model = std::move(model), .clip = std::move(clip), .event = {}};
    }
    [[nodiscard]] static PathField OfSound(std::string event) {
        return {.kind = Kind::Sound, .model = {}, .clip = {}, .event = std::move(event)};
    }
    [[nodiscard]] bool operator==(const PathField&) const = default;
};

// Every path the document names, in the order written, with where it is (preview_mesh, clips[0].model,
// sounds.magazine_in.sound) and its PathField (taken before visit, which may change the path): visit(path, where,
// field) returns Result<void>, and the first error stops the walk and is returned. The one list of the document's
// paths; a new path member is added here.
template <class Events, class Visit>
    requires std::same_as<std::remove_const_t<Events>, ModelEvents>
Result<void> ForEachPathField(Events& events, Visit&& visit) {
    if (events.previewMesh) {
        if (auto done = visit(*events.previewMesh, std::string("preview_mesh"), PathField::OfPreviewMesh()); !done) {
            return done;
        }
    }
    for (std::size_t c = 0; c < events.clips.size(); ++c) {
        const PathField field = PathField::OfClip(events.clips[c].model, events.clips[c].clip);
        if (auto done = visit(events.clips[c].model, "clips[" + std::to_string(c) + "].model", field); !done) return done;
    }
    for (auto& named : events.sounds) {
        const PathField field = PathField::OfSound(named.event);
        if (auto done = visit(named.sound.sound, "sounds." + named.event + ".sound", field); !done) return done;
    }
    return {};
}

// ForEachPathField without the field: visit(path, where).
template <class Events, class Visit>
    requires std::same_as<std::remove_const_t<Events>, ModelEvents>
Result<void> ForEachPath(Events& events, Visit&& visit) {
    return ForEachPathField(events, [&](auto& path, const std::string& where, const PathField&) { return visit(path, where); });
}

// The path members of a document that hold a reference kept as written because it names no file from the document's
// folder (References.hpp), each with why: by member, so another member naming the same text is not one.
class BrokenFields final {
public:
    void Add(PathField field, std::string problem);
    // Its problem; null when the member holds no broken reference.
    [[nodiscard]] const std::string* ProblemOf(const PathField& field) const noexcept;
    // The member holds what the author set: no longer a broken reference, whatever its text.
    void Clear(const PathField& field);
    [[nodiscard]] bool Empty() const noexcept { return fields_.empty(); }
    [[nodiscard]] bool operator==(const BrokenFields&) const = default;

private:
    std::vector<std::pair<PathField, std::string>> fields_;
};

// The rules of one event: seconds finite and not negative, a name not empty. InvalidDocument at where.seconds or
// where.event.
[[nodiscard]] Result<void> CheckEvent(const Event& event, const std::string& where);
// The rules of one sound, its path aside: an event name not empty, sync seconds finite and not negative, the gain
// finite and in [0, kMaxGain], a group not empty when given. InvalidDocument at where (sounds.<event>) or a member.
[[nodiscard]] Result<void> CheckEventSound(std::string_view event, const EventSound& sound, const std::string& where);

// The rules a document keeps on its own (no file is opened): CheckEvent and CheckEventSound, a clip name not empty,
// one entry per (model, clip) and per sound event (the paths compared as they are: resolved, one file is one path),
// a clip with at least one event and its events in order. InvalidDocument naming the first value that breaks one, as
// clips[0].events[1].seconds. Whether a path names a file is ResolveReferences' (References.hpp).
[[nodiscard]] Result<void> CheckModelEvents(const ModelEvents& events);

// The text of version 1: two-space indentation, members in the order above, numbers in the shortest form that reads
// back as the same double. InvalidDocument with the writer's cause when a text is not UTF-8 or a number not finite.
[[nodiscard]] Result<std::string> ModelEventsText(const ModelEvents& events);

// InvalidDocument for text that is not version 1 with exactly its members, or breaks CheckModelEvents.
[[nodiscard]] Result<ModelEvents> ParseModelEvents(std::string_view text);

} // namespace model_viewer
