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
    std::optional<LinkAct> act{}; // none: the same state
    std::size_t place = 0;      // of the act among those of its event

    // The member that says it, as the game names it in a problem: "state", "on.turned_on[0]".
    [[nodiscard]] std::string At() const;
    // Whether a member of the object is that one, or in it.
    [[nodiscard]] bool IsAt(std::string_view member) const;
    // What a thing does itself when something happens to it. One that has its own state is not that, but a broken link.
    [[nodiscard]] bool IsOwn() const noexcept { return act && from == to; }
    bool operator==(const Link&) const = default;
};

// In the objects' order. What is not written as the format has it is left out (CanRead).
[[nodiscard]] std::vector<Link> LinksOf(const Scene& scene);
// Whether an object's links are written as the format has them. Those that are not stay as they are.
[[nodiscard]] bool CanRead(const SceneObject& object);
// Whether a member of an object is where its links are.
[[nodiscard]] bool IsOfLinks(std::string_view member);
// Whether it is to nobody: to what is not there, or for the same state to itself or where one of the two has none.
[[nodiscard]] bool IsBroken(const Description& description, const Scene& scene, const Link& link);
// The events for which it is written that nothing is done.
[[nodiscard]] std::vector<std::string> SilentEventsOf(const SceneObject& object);
// All that are in the same state as the one, itself among them, in the objects' order. Only what is on or off has one: a
// link to anything else is to nobody, as is one to a thing that is not there.
[[nodiscard]] std::vector<std::uint64_t> GroupOf(const Description& description, const Scene& scene, std::uint64_t id);
// How one of several in the same state starts where nothing is written with it: as the one whose state the others have, and
// that one off. None for one alone, and where that cannot be told.
struct SharedStart final {
    std::uint64_t leader = 0;
    bool isOn = false;
};
[[nodiscard]] std::optional<SharedStart> SharedStartOf(const Description& description, const Scene& scene, std::uint64_t id);

// Why two things are not connected, or not in the way that was asked for.
enum class NoLink : std::uint8_t {
    Itself = 1,
    NoEvent,     // nothing happens to the first
    NoAction,    // the second does nothing
    Unreadable,  // the links of one of them, or of one in the same state, are not written as the format has them
    NotOnOff,    // one of them has no state
    SameAlready,
    NoSuchName,  // of an event or an action
    NeedsUse,    // it follows from being used only
    OneIsEnough, // being used asks for one action already that needs someone
    ThereAlready,
};

// What a new link from one thing to another can be.
struct LinkOffer final {
    bool same = false;
    std::vector<LinkAct> acts{}; // in the description's order
    std::optional<NoLink> why{}; // nothing is offered

    [[nodiscard]] bool Any() const noexcept { return same || !acts.empty(); }
    [[nodiscard]] bool Has(const std::optional<LinkAct>& act) const;
};
// instead: a link of the scene whose place the new one would take.
[[nodiscard]] LinkOffer OfferOf(const Description& description, const Scene& scene, std::uint64_t from, std::uint64_t to, const Link* instead = nullptr);

// What a change did beside what was asked.
struct LinkNote final {
    // The link that was made, as it is written: one that joined others may be to another than was asked for.
    std::optional<Link> made;
    // Links that went: with a thing that was taken out, or for two that are in the same state now.
    std::size_t gone = 0;
    // The one whose state the others have, where the new link is not simply between the two that were connected.
    std::optional<std::uint64_t> joins;
    // What a used thing does when nothing is written.
    struct Usual final {
        std::uint64_t of = 0;
        std::string action;
        bool operator==(const Usual&) const = default;
    };
    // It no longer does that, and these do it again.
    std::optional<Usual> usualGone;
    std::vector<Usual> usualBack;

    // It is more than one link that changes: to be told before.
    [[nodiscard]] bool ChangesMore() const noexcept { return gone > 0 || joins || usualGone; }
};
struct Linked final {
    Scene scene;
    LinkNote note;
};

// act: none for the same state. instead: a link whose place the new one takes; of the same event it is where that was, and
// what else the author wrote a used thing to do stays as it is: its usual action does not come back beside it.
// CannotConnect for what is not offered, Unknown when one of them is not there.
[[nodiscard]] Result<Linked> Connected(const Description& description, const Scene& scene, std::uint64_t from, std::uint64_t to,
                                       const std::optional<LinkAct>& act, const Link* instead = nullptr);
// at: Link::At. Unknown when there is no such link, CannotConnect when those of the thing cannot be read.
[[nodiscard]] Result<Linked> Disconnected(const Description& description, const Scene& scene, std::uint64_t from, std::string_view at);
// Without the thing and every link of it.
[[nodiscard]] Linked Without(const Description& description, const Scene& scene, std::uint64_t id);
// Gives copies (original, copy; both in the scene) the links between those that were copied together, and each its own.
[[nodiscard]] Scene WithCopiedLinks(const Description& description, const Scene& scene,
                                    std::span<const std::pair<std::uint64_t, std::uint64_t>> copies);

} // namespace editor::level
