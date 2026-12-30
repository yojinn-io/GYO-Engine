#pragma once

#include "editor/foundation/gui/Look.hpp"
#include "editor/level/Level.hpp"
#include "editor/level/Links.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

// What is said of the links of a map beside its picture, and what an author asks for there. Nothing here changes the map.
namespace editor::level::gui {

[[nodiscard]] std::string NameOf(const editor::gui::Speech& speech, const Description& description, const SceneObject& object);
// Also of one that is not there.
[[nodiscard]] std::string NameOf(const editor::gui::Speech& speech, const Level& level, std::uint64_t id);
// "オンになった → 閉める", in the words of the description where it has them.
[[nodiscard]] std::string TextOf(const editor::gui::Speech& speech, const Level& level, const Link& link);
// Where it goes, as one looks at it from the thing it is written in: "オンになった → 扉 2".
[[nodiscard]] std::string WayOf(const editor::gui::Speech& speech, const Level& level, const Link& link);

// Two things to connect, or a link to put in the place of another.
struct Connect final {
    std::optional<Link> instead{};
    std::uint64_t from = 0;
    std::uint64_t to = 0;
    std::optional<LinkAct> act{}; // none: the same state
};
struct Show final {
    std::uint64_t id = 0;
};
struct Disconnect final {
    Link link;
};
using LinkWish = std::variant<Connect, Disconnect, Show>;

// Which of the ways that are offered: radio buttons, and the event and the action to choose. Whether it was changed.
// isSentence: with the names of the two, for a panel with room for them.
[[nodiscard]] bool DrawLinkChoice(const editor::gui::Speech& speech, const Level& level, const LinkOffer& offer, Connect& choice, bool isSentence);
// What else that would do.
void DrawLinkNote(const editor::gui::Speech& speech, const Level& level, const LinkNote& note);

// The links of a thing.
[[nodiscard]] std::optional<LinkWish> DrawLinksOf(const editor::gui::Speech& speech, const Level& level, const SceneObject& object);
// A chosen link's own properties. offer: of what can be in its place between the same two.
[[nodiscard]] std::optional<LinkWish> DrawLink(const editor::gui::Speech& speech, const Level& level, const Link& link, const LinkOffer& offer);

// What became of links beside what was asked, or why nothing did; said over the view.
struct LinksSaid final {
    std::vector<std::shared_ptr<const SceneObject>> removed{}; // with their links
    LinkNote note{};
    // Why two were not connected.
    struct Refusal final {
        NoLink why;
        std::uint64_t from;
        std::uint64_t to;
    };
    std::optional<Refusal> refused{};

    [[nodiscard]] bool Any() const noexcept { return refused || (!removed.empty() && note.gone > 0) || !note.usualBack.empty(); }
};
void DrawLinksSaid(const editor::gui::Speech& speech, const Level& level, const LinksSaid& what);

} // namespace editor::level::gui
