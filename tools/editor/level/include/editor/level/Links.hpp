#pragma once

#include "editor/foundation/Description.hpp"
#include "editor/level/Scene.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// What connects the things of a map (the scene format, 3.1 and 3.2): two that are always in the same state ("state"), or
// one that does something when something happens to another ("on"). They are in the objects as written and nowhere else:
// everything here is from a scene, and a change gives the scene as it would be. What can be connected is what the game's
// description says of the kinds.
namespace editor::level {

// "when this happens, it does that".
struct LinkAct final {
    std::string event;
    std::string action;
    bool operator==(const LinkAct&) const = default;
};

struct Link final {
    std::uint64_t from = 0; // the object it is written in
    std::uint64_t to = 0;   // not always there
    std::optional<LinkAct> act; // none: the same state
    std::size_t place = 0;      // of the act among those of its event

    // The member that says it, as the game names it in a problem: "state", "on.turned_on[0]".
    [[nodiscard]] std::string At() const;
    // A thing's own: it is not between two.
    [[nodiscard]] bool IsOwn() const noexcept { return from == to; }
    bool operator==(const Link&) const = default;
};

// In the objects' order. What is not written as the format has it is left out (CanRead).
[[nodiscard]] std::vector<Link> LinksOf(const Scene& scene);
// Whether an object's links are written as the format has them. Those that are not stay as they are.
[[nodiscard]] bool CanRead(const SceneObject& object);
// All that are in the same state as the one, itself among them, in the objects' order.
[[nodiscard]] std::vector<std::uint64_t> GroupOf(const Scene& scene, std::uint64_t id);

// What a new link from one thing to another can be.
struct LinkOffer final {
    enum class Nothing : std::uint8_t { Itself = 1, Unreadable, SameAlready, NoEvent, NoAction };

    bool same = false;
    std::vector<LinkAct> acts; // in the description's order
    std::optional<Nothing> why; // nothing is offered

    [[nodiscard]] bool Any() const noexcept { return same || !acts.empty(); }
};
[[nodiscard]] LinkOffer OfferOf(const Description& description, const Scene& scene, std::uint64_t from, std::uint64_t to);

// What a change did beside what was asked.
struct LinkNote final {
    // Links that went: with a thing that was taken out, or for two that are in the same state now.
    std::size_t gone = 0;
    // The one whose state the others have, where the new link is not simply between the two that were connected.
    std::optional<std::uint64_t> joins;
    // Used, the thing no longer does what it does when nothing is written.
    bool usualGone = false;
    // Used, these do that again.
    std::vector<std::uint64_t> usualBack;
};
struct Linked final {
    Scene scene;
    LinkNote note;
};

// act: none for the same state. CannotConnect for what is not offered.
[[nodiscard]] Result<Linked> Connected(const Description& description, const Scene& scene, std::uint64_t from, std::uint64_t to,
                                       const std::optional<LinkAct>& act);
// at: Link::At. Unknown when there is no such link.
[[nodiscard]] Result<Linked> Disconnected(const Description& description, const Scene& scene, std::uint64_t from, std::string_view at);
// Without the thing and every link of it.
[[nodiscard]] Linked Without(const Description& description, const Scene& scene, std::uint64_t id);
// Gives copies (original, copy; both in the scene) the links between those that were copied together, and each its own.
[[nodiscard]] Scene WithCopiedLinks(const Description& description, const Scene& scene,
                                    std::span<const std::pair<std::uint64_t, std::uint64_t>> copies);

} // namespace editor::level
