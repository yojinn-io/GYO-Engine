#include "editor/level/gui/LinkPanels.hpp"

#include "editor/foundation/gui/Icons.hpp"

#include <imgui.h>

#include <algorithm>
#include <utility>

namespace editor::level::gui {
namespace {

namespace Gui = editor::gui;
namespace color = editor::gui::color;

const Kind* KindOf(const Level& level, const std::uint64_t id) {
    const auto object = level.Objects().Find(id);
    return object ? level.Game().description.FindKind(object->Kind()) : nullptr;
}

std::string EventText(const Gui::Speech& speech, const Kind* kind, const std::string& name) {
    if (kind == nullptr) return name;
    const auto event = std::ranges::find(kind->events, name, &KindEvent::name);
    return event != kind->events.end() ? speech(event->label) : name;
}

std::string ActionText(const Gui::Speech& speech, const Kind* kind, const std::string& name) {
    if (kind == nullptr) return name;
    const auto action = std::ranges::find(kind->actions, name, &KindAction::name);
    return action != kind->actions.end() ? speech(action->label) : name;
}

// A list to choose a name from; the texts are what is shown. The one that was chosen.
template <typename TextOfName>
std::optional<std::string> Choose(const char* const id, const std::string& now, const std::vector<std::string>& names, const TextOfName& text) {
    float width = ImGui::CalcTextSize(text(now).c_str()).x;
    for (const std::string& name : names) width = std::max(width, ImGui::CalcTextSize(text(name).c_str()).x);
    ImGui::SetNextItemWidth(std::min(width + 2 * ImGui::GetStyle().FramePadding.x + ImGui::GetFrameHeight(), ImGui::GetContentRegionAvail().x));
    if (!ImGui::BeginCombo(id, text(now).c_str())) return std::nullopt;
    std::optional<std::string> chosen;
    for (const std::string& name : names) {
        if (ImGui::Selectable((text(name) + "###" + name).c_str(), name == now) && name != now) chosen = name;
    }
    ImGui::EndCombo();
    return chosen;
}

// Of one that is to nobody.
std::string BrokenText(const Gui::Speech& speech, const Level& level, const Link& link) {
    const std::string to = NameOf(speech, level, link.to);
    return level.Objects().Find(link.to) ? speech("link.broken", {{"name", to}}) : to;
}

void Explained(const std::string& text) {
    ImGui::Indent(ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x);
    Gui::ColoredWrapped(color::kMuted, text);
    ImGui::Unindent(ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x);
}

// The event and the action of an act that is offered, as far as it can be with what stays.
bool ChooseAct(const Gui::Speech& speech, const Level& level, const LinkOffer& offer, Connect& choice, const bool isSentence) {
    LinkAct act = choice.act.value_or(offer.acts.front());
    std::vector<std::string> events;
    std::vector<std::string> actions;
    for (const LinkAct& one : offer.acts) {
        if (std::ranges::find(events, one.event) == events.end()) events.push_back(one.event);
        if (one.event == act.event) actions.push_back(one.action);
    }
    const auto label = [&](const char* const sentence, const char* const word, const std::uint64_t id) {
        Gui::Colored(color::kMuted, isSentence ? speech(sentence, {{"name", NameOf(speech, level, id)}}) : speech(word));
        if (isSentence) ImGui::SameLine();
    };
    std::optional<std::string> event;
    std::optional<std::string> action;
    label("link.when", "link.event", choice.from);
    event = Choose("##event", act.event, events, [&](const std::string& name) { return EventText(speech, KindOf(level, choice.from), name); });
    if (isSentence) {
        Gui::BesideIfRoom(speech("link.when_end"));
        Gui::Colored(color::kMuted, speech("link.when_end"));
    }
    label("link.then", "link.action", choice.to);
    action = Choose("##action", act.action, actions, [&](const std::string& name) { return ActionText(speech, KindOf(level, choice.to), name); });
    if (!event && !action) return false;
    if (event) act.event = *event;
    if (action) act.action = *action;
    if (!offer.Has(act)) act.action = std::ranges::find(offer.acts, act.event, &LinkAct::event)->action; // that event is with others
    choice.act = std::move(act);
    return true;
}

// A line with what can be done to a link at its end. other: the thing it leads to from here.
std::optional<LinkWish> LinkLine(const Gui::Speech& speech, const std::string& text, const Link& link, const std::optional<std::uint64_t> other, const bool isBroken) {
    const std::string id = std::to_string(link.from) + link.At();
    const float side = ImGui::GetFrameHeight();
    const float apart = ImGui::GetStyle().ItemInnerSpacing.x;
    const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
    ImGui::AlignTextToFramePadding();
    ImGui::PushTextWrapPos(right - 2 * (side + apart));
    Gui::Colored(isBroken ? color::kError : color::kInk, text);
    ImGui::PopTextWrapPos();
    std::optional<LinkWish> wish;
    ImGui::SameLine(right - 2 * side - apart);
    if (other) {
        if (Gui::IconButton("forward", speech("link.show"), "###show " + id)) wish = Show{*other};
        ImGui::SameLine(0, apart);
    } else {
        ImGui::SetCursorPosX(right - side);
    }
    if (Gui::IconButton("close", speech("link.remove"), "###remove " + id)) wish = Disconnect{link};
    return wish;
}

} // namespace

std::string NameOf(const Gui::Speech& speech, const Description& description, const SceneObject& object) {
    const Kind* kind = description.FindKind(object.Kind());
    return (kind != nullptr ? speech(kind->label) : object.Kind()) + " " + std::to_string(object.Id());
}

std::string NameOf(const Gui::Speech& speech, const Level& level, const std::uint64_t id) {
    const auto object = level.Objects().Find(id);
    return object ? NameOf(speech, level.Game().description, *object) : speech("link.nobody", {{"id", std::to_string(id)}});
}

std::string TextOf(const Gui::Speech& speech, const Level& level, const Link& link) {
    if (!link.act) return speech("link.same");
    return EventText(speech, KindOf(level, link.from), link.act->event) + " → " + ActionText(speech, KindOf(level, link.to), link.act->action);
}

std::string WayOf(const Gui::Speech& speech, const Level& level, const Link& link) {
    const std::string to = NameOf(speech, level, link.to);
    return link.act ? EventText(speech, KindOf(level, link.from), link.act->event) + " → " + to : to;
}

bool DrawLinkChoice(const Gui::Speech& speech, const Level& level, const LinkOffer& offer, Connect& choice, const bool isSentence) {
    bool isChanged = false;
    if (offer.same) {
        if (ImGui::RadioButton((speech("link.same") + "###same").c_str(), !choice.act) && choice.act) {
            choice.act.reset();
            isChanged = true;
        }
        Explained(speech("link.same_means"));
    }
    if (offer.acts.empty()) return isChanged;
    if (ImGui::RadioButton((speech("link.act") + "###act").c_str(), choice.act.has_value()) && !choice.act) {
        choice.act = offer.acts.front();
        isChanged = true;
    }
    Explained(speech("link.act_means"));
    ImGui::Indent(ImGui::GetFrameHeight());
    ImGui::BeginDisabled(!choice.act);
    isChanged |= ChooseAct(speech, level, offer, choice, isSentence);
    ImGui::EndDisabled();
    ImGui::Unindent(ImGui::GetFrameHeight());
    return isChanged;
}

void DrawUsualBack(const Gui::Speech& speech, const Level& level, const LinkNote& note) {
    for (const LinkNote::Usual& usual : note.usualBack) {
        Gui::ColoredWrapped(color::kWarning, speech("link.usual_back", {{"name", NameOf(speech, level, usual.of)}, {"action", ActionText(speech, KindOf(level, usual.of), usual.action)}}));
    }
}

void DrawLinkNote(const Gui::Speech& speech, const Level& level, const LinkNote& note) {
    if (note.joins) Gui::ColoredWrapped(color::kMuted, speech("link.joins", {{"name", NameOf(speech, level, *note.joins)}}));
    if (note.gone > 0) Gui::ColoredWrapped(color::kWarning, speech("link.needless", {{"count", std::to_string(note.gone)}}));
    if (note.usualGone) {
        Gui::ColoredWrapped(color::kWarning, speech("link.usual_gone", {{"action", ActionText(speech, KindOf(level, note.usualGone->of), note.usualGone->action)}}));
    }
    DrawUsualBack(speech, level, note);
}

std::optional<LinkWish> DrawLinksOf(const Gui::Speech& speech, const Level& level, const SceneObject& object) {
    const std::uint64_t id = object.Id();
    const Description& description = level.Game().description;
    const std::vector<Link> links = LinksOf(level.Objects());
    const auto isBroken = [&](const Link& link) { return IsBroken(description, level.Objects(), link); };
    const auto stateOf = [&](const std::uint64_t one) { return std::ranges::find_if(links, [&](const Link& link) { return link.from == one && !link.act; }); };
    const auto isAny = [&](const auto& is) { return std::ranges::any_of(links, is); };
    std::optional<LinkWish> wish;
    const auto line = [&](const std::string& text, const Link& link, const std::optional<std::uint64_t> other) {
        if (auto wanted = LinkLine(speech, text, link, other, isBroken(link))) wish = std::move(wanted);
    };
    const auto title = [&](const char* const word) { Gui::Colored(color::kMuted, speech(word)); };
    const auto none = [&](const bool isNone) {
        if (isNone) ImGui::TextUnformatted(speech("field.none").c_str());
    };

    if (!CanRead(object)) Gui::ColoredWrapped(color::kMuted, speech("link.unreadable"));
    // What a thing of its kind can have, and what is written all the same.
    const Kind* kind = description.FindKind(object.Kind());
    const auto own = stateOf(id);
    if (own != links.end() || (kind != nullptr && kind->onOff)) {
        title("link.group");
        std::vector<std::uint64_t> group = GroupOf(description, level.Objects(), id);
        std::erase(group, id);
        const bool isToNobody = own != links.end() && isBroken(*own);
        if (isToNobody) line(BrokenText(speech, level, *own), *own, std::nullopt);
        // One leaves the others. The one they all follow has no link of its own: then this one leaves it.
        for (const std::uint64_t other : group) {
            const auto its = stateOf(other);
            line(NameOf(speech, level, other), its != links.end() && !isBroken(*its) ? *its : *own, other);
        }
        none(group.empty() && !isToNobody);
    }
    const std::vector<std::string> silent = SilentEventsOf(object);
    const auto isFromThis = [&](const Link& link) { return link.act && link.from == id; };
    if (const bool isOne = isAny(isFromThis) || !silent.empty(); isOne || kind == nullptr || !kind->events.empty()) {
        title("link.from_this");
        for (const Link& link : links) {
            if (!isFromThis(link)) continue;
            const std::string action = ActionText(speech, KindOf(level, link.to), link.act->action);
            if (link.IsOwn()) line(EventText(speech, kind, link.act->event) + " → " + speech("link.itself", {{"action", action}}), link, std::nullopt);
            else if (isBroken(link)) line(WayOf(speech, level, link), link, std::nullopt);
            else line(speech("link.this_does", {{"way", WayOf(speech, level, link)}, {"action", action}}), link, link.to);
        }
        for (const std::string& event : silent) ImGui::TextUnformatted((EventText(speech, kind, event) + " → " + speech("field.none")).c_str());
        none(!isOne);
    }
    // Among them those that would have its state, but it has none.
    const auto isToThis = [&](const Link& link) { return link.to == id && link.from != id && (link.act || isBroken(link)); };
    if (const bool isOne = isAny(isToThis); isOne || kind == nullptr || !kind->actions.empty()) {
        title("link.to_this");
        for (const Link& link : links) {
            if (!isToThis(link)) continue;
            line(speech("link.it_does", {{"name", NameOf(speech, level, link.from)}, {"act", TextOf(speech, level, link)}}), link, link.from);
        }
        none(!isOne);
    }
    return wish;
}

std::optional<LinkWish> DrawLink(const Gui::Speech& speech, const Level& level, const Link& link, const LinkOffer& offer) {
    std::optional<LinkWish> wish;
    // One that is not among what is offered was written by hand: it is shown, and can become one that is.
    if (IsBroken(level.Game().description, level.Objects(), link)) Gui::ColoredWrapped(color::kError, BrokenText(speech, level, link));
    else if (!offer.Has(link.act)) ImGui::TextUnformatted(TextOf(speech, level, link).c_str());
    Connect choice{link, link.from, link.to, link.act};
    if (DrawLinkChoice(speech, level, offer, choice, false)) wish = std::move(choice);
    ImGui::PushStyleColor(ImGuiCol_Text, color::kError);
    if (ImGui::Button((speech("link.remove") + "###remove").c_str())) wish = Disconnect{link};
    ImGui::PopStyleColor();
    return wish;
}

void DrawLinksSaid(const Gui::Speech& speech, const Level& level, const LinksSaid& what) {
    if (what.refused) {
        const auto name = [&](const std::uint64_t id) { return std::vector<std::pair<std::string, std::string>>{{"name", NameOf(speech, level, id)}}; };
        std::string why;
        switch (what.refused->why) {
        case NoLink::NoEvent: why = speech("link.no_event", name(what.refused->from)); break;
        case NoLink::NoAction: why = speech("link.no_action", name(what.refused->to)); break;
        case NoLink::Unreadable: why = speech("link.unreadable"); break;
        case NoLink::SameAlready: why = speech("link.same_already"); break;
        case NoLink::NeedsUse: why = speech("link.needs_use", name(what.refused->to)); break;
        case NoLink::OneIsEnough: why = speech("link.one_is_enough", name(what.refused->from)); break;
        case NoLink::ThereAlready: why = speech("link.there_already"); break;
        case NoLink::Itself:
        case NoLink::NotOnOff:
        case NoLink::NoSuchName: why = speech("level.cannot"); break;
        }
        Gui::ColoredWrapped(color::kWarning, why);
    }
    if (!what.removed.empty() && what.note.gone > 0) {
        const std::string count = std::to_string(what.note.gone);
        Gui::ColoredWrapped(color::kGreen, what.removed.size() == 1
                                               ? speech("link.went", {{"name", NameOf(speech, level.Game().description, *what.removed.front())}, {"count", count}})
                                               : speech("link.went_many", {{"things", std::to_string(what.removed.size())}, {"count", count}}));
    }
    DrawUsualBack(speech, level, what.note);
}

} // namespace editor::level::gui
