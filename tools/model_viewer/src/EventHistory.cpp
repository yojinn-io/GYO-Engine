#include "model_viewer/EventHistory.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cmath>
#include <utility>

namespace model_viewer {
namespace {

ClipEvents& ClipOf(ModelEvents& events, const std::string_view model, const std::string_view clip) {
    const auto found = std::find_if(events.clips.begin(), events.clips.end(),
                                    [&](const ClipEvents& each) { return each.model == model && each.clip == clip; });
    GYO_ASSERT(found != events.clips.end());
    return *found;
}

// Inserts after the events at or before its seconds; returns its index.
std::size_t Insert(std::vector<Event>& events, Event event) {
    const auto at = std::upper_bound(events.begin(), events.end(), event.seconds,
                                     [](const double seconds, const Event& other) { return seconds < other.seconds; });
    const auto index = static_cast<std::size_t>(at - events.begin());
    events.insert(at, std::move(event));
    return index;
}

} // namespace

EventHistory::EventHistory(ModelEvents events, const bool saved) : states_{std::move(events)} {
    if (saved) saved_ = 0;
}

void EventHistory::Commit(ModelEvents draft) {
    if (draft == Events()) return;
    states_.resize(current_ + 1);
    if (saved_ && *saved_ > current_) saved_.reset();
    states_.push_back(std::move(draft));
    ++current_;
}

std::size_t EventHistory::AddEvent(const std::string_view model, const std::string_view clip, Event event) {
    ModelEvents draft = Draft();
    if (!draft.FindClip(model, clip)) draft.clips.push_back({.model = std::string(model), .clip = std::string(clip)});
    const std::size_t index = Insert(ClipOf(draft, model, clip).events, std::move(event));
    Commit(std::move(draft));
    return index;
}

std::size_t EventHistory::MoveEvent(const std::string_view model, const std::string_view clip, const std::size_t index,
                                    const double seconds) {
    ModelEvents draft = Draft();
    std::vector<Event>& events = ClipOf(draft, model, clip).events;
    GYO_ASSERT(index < events.size());
    // The same seconds would only move the event behind others at that time: no step.
    if (std::bit_cast<std::uint64_t>(events[index].seconds) == std::bit_cast<std::uint64_t>(seconds)) return index;
    Event event = std::move(events[index]);
    events.erase(events.begin() + static_cast<std::ptrdiff_t>(index));
    event.seconds = seconds;
    const std::size_t moved = Insert(events, std::move(event));
    Commit(std::move(draft));
    return moved;
}

void EventHistory::RenameEvent(const std::string_view model, const std::string_view clip, const std::size_t index,
                               std::string name) {
    ModelEvents draft = Draft();
    std::vector<Event>& events = ClipOf(draft, model, clip).events;
    GYO_ASSERT(index < events.size());
    events[index].name = std::move(name);
    Commit(std::move(draft));
}

void EventHistory::RemoveEvent(const std::string_view model, const std::string_view clip, const std::size_t index) {
    ModelEvents draft = Draft();
    std::vector<Event>& events = ClipOf(draft, model, clip).events;
    GYO_ASSERT(index < events.size());
    events.erase(events.begin() + static_cast<std::ptrdiff_t>(index));
    if (events.empty()) {
        // Copies: model and clip may view the names of the entry being erased.
        const std::string emptiedModel(model);
        const std::string emptiedClip(clip);
        std::erase_if(draft.clips,
                      [&](const ClipEvents& each) { return each.model == emptiedModel && each.clip == emptiedClip; });
    }
    Commit(std::move(draft));
}

void EventHistory::SetSound(const std::string_view event, EventSound sound) {
    ModelEvents draft = Draft();
    const auto found = std::find_if(draft.sounds.begin(), draft.sounds.end(),
                                    [&](const NamedSound& each) { return each.event == event; });
    if (found == draft.sounds.end()) {
        draft.sounds.push_back({.event = std::string(event), .sound = std::move(sound)});
    } else {
        found->sound = std::move(sound);
    }
    Commit(std::move(draft));
}

void EventHistory::RemoveSound(const std::string_view event) {
    ModelEvents draft = Draft();
    const std::string removed(event);
    const auto erased = std::erase_if(draft.sounds, [&](const NamedSound& each) { return each.event == removed; });
    GYO_ASSERT(erased == 1);
    Commit(std::move(draft));
}

void EventHistory::SetPreviewMesh(std::optional<std::string> path) {
    ModelEvents draft = Draft();
    draft.previewMesh = std::move(path);
    Commit(std::move(draft));
}

bool EventHistory::Undo() {
    if (!CanUndo()) return false;
    --current_;
    return true;
}

bool EventHistory::Redo() {
    if (!CanRedo()) return false;
    ++current_;
    return true;
}

double DragSeconds(const double seconds, const double durationSeconds) noexcept {
    if (!std::isfinite(seconds)) return 0.0;
    return std::clamp(seconds, 0.0, std::max(durationSeconds, 0.0));
}

} // namespace model_viewer
