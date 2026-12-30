#pragma once

#include "editor/foundation/gui/Look.hpp"
#include "editor/level/Level.hpp"
#include "editor/level/Links.hpp"

#include <imgui.h>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <utility>
#include <vector>

// The links of a map over its picture: those of what is chosen, one of them that is chosen itself, and one that is
// pulled from a thing to another. Walls do not hide them: what a thing is connected to is often in the next room.
namespace editor::level::gui {

class Wires final {
public:
    enum class Part : std::uint8_t {
        Dot = 1, // of the chosen thing: a new link begins there
        From,    // the ends of the chosen link; of one to nobody only the other
        To,
        Line,
    };
    struct Grip final {
        Part part;
        Link link{}; // but for the dot
    };
    // The free end of a link that is pulled.
    struct Pull final {
        std::uint64_t end = 0;       // where the other one is
        std::optional<Link> instead; // the link it was; none: a new one
        bool pullsFrom = false;      // the thing it begins at
        bool isHeld = true;          // by the button; else it goes with the mouse until the next click
        std::map<std::uint64_t, LinkOffer> offers{}; // of each other thing, as it was when the pull began
        std::optional<std::uint64_t> over{};

        [[nodiscard]] std::uint64_t From() const { return pullsFrom ? *over : end; }
        [[nodiscard]] std::uint64_t To() const { return pullsFrom ? end : *over; }
    };
    // Where on the screen the links of a thing end; none for one that is nowhere in the picture.
    using Ends = std::function<std::optional<ImVec2>(std::uint64_t)>;

    // Those of the scene, and of them those that are shown when these things are chosen: whole groups of the same state.
    // The chosen link stays while it is there.
    void Follow(const Level& level, const std::vector<std::uint64_t>& chosen);

    [[nodiscard]] const std::vector<Link>& All() const noexcept { return all_; }
    [[nodiscard]] const std::optional<Link>& Chosen() const noexcept { return chosen_; }
    // What can be in the place of the chosen one between the same two.
    [[nodiscard]] const LinkOffer& Offer() const noexcept { return offer_; }
    void Choose(const Level& level, std::optional<Link> link);

    // Of what was last drawn.
    [[nodiscard]] std::optional<Grip> Under(ImVec2 mouse) const;

    // A line cannot be pulled, only its ends.
    void Take(const Level& level, const Grip& grip, std::uint64_t of, bool isHeld = true);
    [[nodiscard]] const std::optional<Pull>& Pulled() const noexcept { return pull_; }
    // things: under the mouse, the nearest first.
    void Over(const std::vector<std::uint64_t>& things);
    std::optional<Pull> LetGo() { return std::exchange(pull_, std::nullopt); }
    // One that no button holds, when something else is chosen.
    void LetGoUnheld() {
        if (pull_ && !pull_->isHeld) pull_.reset();
    }
    // Whether the pulled one could be let go there.
    [[nodiscard]] bool Fits(std::uint64_t id) const;

    // dot: where it is, when there is one. mouse: where a pulled link ends.
    void Draw(const editor::gui::Speech& speech, const Level& level, const Ends& ends, std::optional<ImVec2> dot, ImVec2 mouse);

private:
    // A bow from one point to another.
    struct Bow final {
        ImVec2 from;
        ImVec2 over;
        ImVec2 to;

        [[nodiscard]] ImVec2 At(float t) const;
        [[nodiscard]] float DistanceTo(ImVec2 point) const;
    };
    struct Drawn final {
        Link link;
        Bow bow;
        bool isBroken;
    };

    void DrawOne(const editor::gui::Speech& speech, const Level& level, const Drawn& one) const;

    std::vector<Link> all_;
    std::vector<Link> shown_;
    std::optional<Link> chosen_;
    LinkOffer offer_;
    std::optional<Pull> pull_;
    std::vector<Drawn> drawn_;
    std::optional<ImVec2> dot_;
};

} // namespace editor::level::gui
