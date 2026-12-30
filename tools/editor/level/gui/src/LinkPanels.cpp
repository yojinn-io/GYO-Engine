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
        ImGui::SameLine();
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
    if (Gui::IconButton("close", speech("link.remove"), "###remove " + id)) wish = link;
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

void DrawLinkNote(const Gui::Speech& speech, const Level& level, const LinkNote& note) {
    if (note.joins) Gui::ColoredWrapped(color::kMuted, speech("link.joins", {{"name", NameOf(speech, level, *note.joins)}}));
    if (note.gone > 0) Gui::ColoredWrapped(color::kWarning, speech("link.needless", {{"count", std::to_string(note.gone)}}));
    if (note.usualGone) {
        Gui::ColoredWrapped(color::kWarning, speech("link.usual_gone", {{"action", ActionText(speech, KindOf(level, note.usualGone->of), note.usualGone->action)}}));
    }
}

std::optional<LinkWish> DrawLinksOf(const Gui::Speech& speech, const Level& level, const SceneObject& object) {
    const std::uint64_t id = object.Id();
    const Description& description = level.Game().description;
    const std::vector<Link> links = LinksOf(level.Objects());
    const auto stateOf = [&](const std::uint64_t one) { return std::ranges::find_if(links, [&](const Link& link) { return link.from == one && !link.act; }); };
    std::optional<LinkWish> wish;
    const auto line = [&](const std::string& text, const Link& link, const std::optional<std::uint64_t> other, const bool isBroken = false) {
        if (auto wanted = LinkLine(speech, text, link, other, isBroken)) wish = std::move(wanted);
    };
    const auto title = [&](const char* const word) { Gui::Colored(color::kMuted, speech(word)); };
    const auto none = [&](const bool isNone) {
        if (isNone) ImGui::TextUnformatted(speech("field.none").c_str());
    };

    if (!CanRead(object)) Gui::ColoredWrapped(color::kMuted, speech("link.unreadable"));
    const Kind* kind = description.FindKind(object.Kind());
    if (kind != nullptr && kind->onOff) {
        title("link.group");
        const auto own = stateOf(id);
        std::vector<std::uint64_t> group = GroupOf(description, level.Objects(), id);
        std::erase(group, id);
        const bool isBroken = own != links.end() && std::ranges::find(group, own->to) == group.end();
        if (isBroken) line(NameOf(speech, level, own->to), *own, std::nullopt, true);
        // One leaves the others. The one they all follow has no link of its own: then this one leaves it.
        for (const std::uint64_t other : group) {
            const auto its = stateOf(other);
            line(NameOf(speech, level, other), its != links.end() ? *its : *own, other);
        }
        none(group.empty() && !isBroken);
    }
    if (kind == nullptr || !kind->events.empty()) {
        title("link.from_this");
        bool isNone = true;
        for (const Link& link : links) {
            if (!link.act || link.from != id) continue;
            isNone = false;
            const std::string action = ActionText(speech, KindOf(level, link.to), link.act->action);
            if (link.IsOwn()) line(EventText(speech, kind, link.act->event) + " → " + speech("link.itself", {{"action", action}}), link, std::nullopt);
            else if (!level.Objects().Find(link.to)) line(WayOf(speech, level, link), link, std::nullopt, true);
            else line(speech("link.this_does", {{"way", WayOf(speech, level, link)}, {"action", action}}), link, link.to);
        }
        for (const std::string& event : SilentEventsOf(object)) {
            isNone = false;
            ImGui::TextUnformatted((EventText(speech, kind, event) + " → " + speech("field.none")).c_str());
        }
        none(isNone);
    }
    if (kind == nullptr || !kind->actions.empty()) {
        title("link.to_this");
        bool isNone = true;
        for (const Link& link : links) {
            if (!link.act || link.to != id || link.IsOwn()) continue;
            isNone = false;
            line(speech("link.it_does", {{"name", NameOf(speech, level, link.from)}, {"act", TextOf(speech, level, link)}}), link, link.from);
        }
        none(isNone);
    }
    return wish;
}

std::optional<LinkWish> DrawLink(const Gui::Speech& speech, const Level& level, const Link& link, const LinkOffer& offer) {
    std::optional<LinkWish> wish;
    if (!level.Objects().Find(link.to)) {
        Gui::ColoredWrapped(color::kError, NameOf(speech, level, link.to));
    } else {
        // One that is not among what is offered was written by hand: it is shown, and can become one that is.
        if (!offer.Has(link.act)) ImGui::TextUnformatted(TextOf(speech, level, link).c_str());
        Connect choice{link, link.from, link.to, link.act};
        if (DrawLinkChoice(speech, level, offer, choice, false)) wish = std::move(choice);
    }
    ImGui::PushStyleColor(ImGuiCol_Text, color::kError);
    if (ImGui::Button((speech("link.remove") + "###remove").c_str())) wish = link;
    ImGui::PopStyleColor();
    return wish;
}

void DrawLinksSaid(const Gui::Speech& speech, const Level& level, const LinksSaid& what) {
    if (what.isNot) {
        const auto name = [&](const std::uint64_t id) { return std::vector<std::pair<std::string, std::string>>{{"name", NameOf(speech, level, id)}}; };
        std::string why;
        switch (what.isNot->why) {
        case NoLink::NoEvent: why = speech("link.no_event", name(what.isNot->from)); break;
        case NoLink::NoAction: why = speech("link.no_action", name(what.isNot->to)); break;
        case NoLink::Unreadable: why = speech("link.unreadable"); break;
        case NoLink::SameAlready: why = speech("link.same_already"); break;
        case NoLink::NeedsUse: why = speech("link.needs_use", name(what.isNot->to)); break;
        case NoLink::OneIsEnough: why = speech("link.one_is_enough", name(what.isNot->from)); break;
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
    for (const LinkNote::Usual& usual : what.note.usualBack) {
        Gui::ColoredWrapped(color::kWarning, speech("link.usual_back", {{"name", NameOf(speech, level, usual.of)}, {"action", ActionText(speech, KindOf(level, usual.of), usual.action)}}));
    }
}

} // namespace editor::level::gui
