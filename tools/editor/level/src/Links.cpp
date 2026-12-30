#include "editor/level/Links.hpp"

#include "editor/foundation/JsonRead.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Writer.hpp"

#include <algorithm>
#include <iterator>
#include <map>
#include <ranges>

namespace editor::level {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

constexpr std::string_view kState = "state";
constexpr std::string_view kOn = "on";

std::string EventMember(const std::string_view event) { return detail::Join(kOn, event); }

// An object's links as they are written.
struct Written final {
    std::optional<std::uint64_t> of; // whose state it has
    std::vector<Link> acts;
    std::vector<std::string> events; // those it says something about, also when that is nothing
    bool canRead = true;
};

std::optional<Link> ActIn(const Json::Value& value) {
    const auto members = value.AsObject();
    if (!members) return std::nullopt;
    const auto target = members->Find("target");
    std::string action = detail::StringOr(*members, "action");
    if (!target || !target->AsUint64() || action.empty()) return std::nullopt;
    return Link{.to = *target->AsUint64(), .act = LinkAct{{}, std::move(action)}};
}

bool ReadActs(const SceneObject& object, const Json::Value& on, Written& into) {
    const auto events = on.AsObject();
    if (!events) return false;
    for (const Json::Member event : *events) {
        const auto list = event.value.AsArray();
        // One with '.' or '[' in it has no place that could be named; the game knows none either.
        const auto steps = detail::StepsOf(EventMember(event.key));
        if (!list || !steps || steps->size() != 2) return false;
        into.events.emplace_back(event.key);
        std::size_t place = 0;
        for (const Json::Value value : *list) {
            auto link = ActIn(value);
            if (!link) return false;
            link->from = object.Id();
            link->act->event = event.key;
            link->place = place++;
            into.acts.push_back(std::move(*link));
        }
    }
    return true;
}

Written ReadLinks(const SceneObject& object) {
    Written written;
    const auto root = *object.Root().AsObject();
    if (const auto state = root.Find(kState)) {
        const auto members = state->AsObject();
        const auto of = members ? members->Find("of") : std::nullopt;
        if (of && of->AsUint64()) written.of = *of->AsUint64();
        else written.canRead = false;
    }
    if (const auto on = root.Find(kOn); on && !ReadActs(object, *on, written)) {
        written.acts.clear();
        written.events.clear();
        written.canRead = false;
    }
    return written;
}

const Kind* KindOf(const Description& description, const Scene& scene, const std::uint64_t id) {
    const auto object = scene.Find(id);
    return object ? description.FindKind(object->Kind()) : nullptr;
}

const KindAction* ActionOf(const Description& description, const Scene& scene, const std::uint64_t id, const std::string_view name) {
    const Kind* kind = KindOf(description, scene, id);
    if (kind == nullptr) return nullptr;
    const auto found = std::ranges::find(kind->actions, name, &KindAction::name);
    return found == kind->actions.end() ? nullptr : &*found;
}

// Turning it over, on or off: nothing one thing can ask of another that is in the same state.
bool IsOnOff(const Kind& kind, const std::string_view action) {
    const auto found = std::ranges::find(kind.actions, action, &KindAction::name);
    return kind.onOff && found != kind.actions.end() && static_cast<std::size_t>(found - kind.actions.begin()) < kOnOffActions;
}

// What a thing does when it is used and the scene says nothing of that.
const KindAction* UsualOf(const Kind& kind) {
    const bool isUsed = std::ranges::find(kind.events, kUsedEvent, &KindEvent::name) != kind.events.end();
    return isUsed && !kind.actions.empty() ? &kind.actions.front() : nullptr;
}

bool IsOnOff(const Description& description, const Scene& scene, const std::uint64_t id) {
    const Kind* kind = KindOf(description, scene, id);
    return kind != nullptr && kind->onOff;
}

// Whose state each has, where both have one and are not the same thing.
using Followed = std::map<std::uint64_t, std::uint64_t>;
Followed FollowedIn(const Description& description, const Scene& scene) {
    Followed followed;
    for (const auto& object : scene.objects) {
        const std::uint64_t id = object->Id();
        const auto of = ReadLinks(*object).of;
        if (of && *of != id && IsOnOff(description, scene, id) && IsOnOff(description, scene, *of)) followed.emplace(id, *of);
    }
    return followed;
}

std::uint64_t EndOf(const Followed& followed, std::uint64_t id) {
    // Written by hand they may go round: then the smallest is as good as any.
    std::vector<std::uint64_t> way;
    while (true) {
        const auto round = std::ranges::find(way, id);
        if (round != way.end()) return *std::ranges::min_element(round, way.end());
        way.push_back(id);
        const auto next = followed.find(id);
        if (next == followed.end()) return id;
        id = next->second;
    }
}

std::string OneAct(const std::uint64_t target, const std::string_view action) {
    std::string text;
    Json::Writer writer(text);
    writer.BeginObject();
    writer.Key("target");
    writer.Uint(target);
    writer.Key("action");
    writer.String(action);
    writer.EndObject();
    const auto finished = writer.Finish();
    GYO_ASSERT(finished.has_value()); // two plain members: only memory can fail
    return text;
}

// A scene while its links are changed.
class Changing final {
public:
    Changing(const Description& description, Scene scene) : description_(description), linked_{std::move(scene), {}} {}

    [[nodiscard]] const Scene& Now() const noexcept { return linked_.scene; }
    [[nodiscard]] LinkNote& Note() noexcept { return linked_.note; }
    [[nodiscard]] Linked Done() && { return std::move(linked_); }

    void Follow(const std::uint64_t id, const std::uint64_t of) {
        if (ReadLinks(*Now().Find(id)).of != of) Write(id, kState, "{\"of\":" + std::to_string(of) + "}");
    }
    void TakeOutState(const std::uint64_t id) {
        if (Now().Find(id)->Root().AsObject()->Find(kState)) Write(id, kState, std::nullopt);
    }

    // Returns its place.
    std::size_t Add(const std::uint64_t id, const std::string_view event, const std::uint64_t target, const std::string_view action) {
        const Written written = ReadLinks(*Now().Find(id));
        const std::string act = OneAct(target, action);
        const auto place = static_cast<std::size_t>(std::ranges::count_if(written.acts, [&](const Link& one) { return one.act->event == event; }));
        if (std::ranges::find(written.events, event) == written.events.end()) Write(id, EventMember(event), "[" + act + "]");
        else Write(id, detail::JoinPlace(EventMember(event), place), act);
        return place;
    }

    // Another act for the same event, where the one was.
    void Replace(const Link& link, const std::uint64_t target, const std::string_view action) { Write(link.from, link.At(), OneAct(target, action)); }

    void TakeOut(const Link& link) {
        Write(link.from, link.At(), std::nullopt);
        if (link.act) Tidy(link.from, link.act->event);
    }
    // links: in the scene's order. The last first: the places of those before it stay what they are.
    void TakeOutAll(const std::vector<Link>& links) {
        for (const Link& link : links | std::views::reverse) TakeOut(link);
        Note().gone += links.size();
    }

    // An event that says nothing, or of being used what happens anyway, is as if it were not written.
    void Tidy(const std::uint64_t id, const std::string_view event) {
        const auto object = Now().Find(id);
        const auto acts = ActsOf(*object, event);
        const Kind* kind = description_.FindKind(object->Kind());
        const KindAction* usual = event == kUsedEvent && kind != nullptr ? UsualOf(*kind) : nullptr;
        const bool isUsual = usual != nullptr && acts.size() == 1 && acts.front().IsOwn() && acts.front().act->action == usual->name;
        if (!acts.empty() && !isUsual) return;
        if (acts.empty() && usual != nullptr) Note().usualBack.push_back({id, usual->name});
        Write(id, EventMember(event), std::nullopt);
        if (ReadLinks(*Now().Find(id)).events.empty()) Write(id, kOn, std::nullopt);
    }

    void Write(const std::uint64_t id, const std::string_view member, const std::optional<std::string>& value) {
        auto& object = *std::ranges::find_if(linked_.scene.objects, [&](const auto& one) { return one->Id() == id; });
        auto text = detail::WithMember(object->Text(), member, value);
        GYO_ASSERT(text.has_value()); // a place that was read
        auto changed = SceneObject::Read(std::move(*text), std::to_string(id));
        GYO_ASSERT(changed.has_value());
        object = std::move(*changed);
    }

private:
    static std::vector<Link> ActsOf(const SceneObject& object, const std::string_view event) {
        std::vector<Link> acts = ReadLinks(object).acts;
        std::erase_if(acts, [&](const Link& one) { return one.act->event != event; });
        return acts;
    }

    const Description& description_;
    Linked linked_;
};

// Of those in the same state, none asks another to be turned over, on or off.
void TakeOutNeedless(const Description& description, Changing& changing, const std::vector<std::uint64_t>& group) {
    const auto isIn = [&](const std::uint64_t id) { return std::ranges::find(group, id) != group.end(); };
    std::vector<Link> needless = LinksOf(changing.Now());
    std::erase_if(needless, [&](const Link& link) {
        if (!link.act || link.IsOwn() || !isIn(link.from) || !isIn(link.to)) return true;
        const Kind* kind = KindOf(description, changing.Now(), link.to);
        return kind == nullptr || !IsOnOff(*kind, link.act->action);
    });
    changing.TakeOutAll(needless);
}

// All that were in the state of either are in that of one of them, whatever way they were written. The new link.
Link MakeSame(const Description& description, Changing& changing, const std::uint64_t from, const std::uint64_t to) {
    const Followed followed = FollowedIn(description, changing.Now());
    std::vector<std::uint64_t> all = GroupOf(description, changing.Now(), from);
    const std::vector<std::uint64_t> others = GroupOf(description, changing.Now(), to);
    const bool areBothGroups = all.size() > 1 && others.size() > 1;
    const bool isToFirst = all.size() > 1 && others.size() == 1;
    std::uint64_t first = to;
    if (areBothGroups) {
        first = EndOf(followed, to);
    } else if (all.size() > 1 || others.size() > 1) {
        // One comes to a group. Between only two there is one link, which is the same from either end: then the end that
        // was pulled at can be the one the others follow, and the new link is where it was drawn.
        const std::uint64_t end = isToFirst ? from : to;
        first = std::max(all.size(), others.size()) == 2 ? end : EndOf(followed, end);
    }
    if (areBothGroups || (first != from && first != to)) changing.Note().joins = first;
    all.insert(all.end(), others.begin(), others.end());
    for (const std::uint64_t id : all) {
        if (id != first) changing.Follow(id, first);
        else changing.TakeOutState(id);
    }
    TakeOutNeedless(description, changing, all);
    // From the one that came to the other's, or to the other's group.
    return {.from = isToFirst ? to : from, .to = first};
}

Link MakeAct(const Description& description, Changing& changing, const std::uint64_t from, const std::uint64_t to, const LinkAct& act) {
    const auto object = changing.Now().Find(from);
    const auto events = ReadLinks(*object).events;
    const KindAction* usual = UsualOf(*description.FindKind(object->Kind()));
    if (act.event == kUsedEvent && usual != nullptr && std::ranges::find(events, kUsedEvent) == events.end()) {
        // Written, it takes the place of what the thing does by itself: that is kept, unless only one of the two can be.
        if (usual->usedOnly && ActionOf(description, changing.Now(), to, act.action)->usedOnly) changing.Note().usualGone = LinkNote::Usual{from, usual->name};
        else changing.Add(from, act.event, from, usual->name);
    }
    return {.from = from, .to = to, .act = act, .place = changing.Add(from, act.event, to, act.action)};
}

Error NoSuch(const std::uint64_t id) {
    return Error::Make(ErrorCode::Unknown, "the map has no such object", std::to_string(id));
}

const char* Said(const NoLink why) {
    switch (why) {
    case NoLink::Itself: return "a thing is not connected to itself";
    case NoLink::NoEvent: return "nothing happens to the first that another could follow";
    case NoLink::NoAction: return "there is nothing the second can be asked to do";
    case NoLink::Unreadable: return "the links of one of them, or of one in the same state, are not written as the game reads them";
    case NoLink::NotOnOff: return "one of them is not on or off";
    case NoLink::SameAlready: return "they are in the same state already";
    case NoLink::NoSuchName: return "the first has no such event, or the second no such action";
    case NoLink::NeedsUse: return "that action can only follow from being used";
    case NoLink::OneIsEnough: return "used, the first already asks for an action that needs someone";
    case NoLink::ThereAlready: return "they are connected in this way already";
    }
    return "";
}

// Whatever way is asked for.
std::optional<NoLink> WhyNever(const Description& description, const Scene& scene, const std::uint64_t from, const std::uint64_t to) {
    if (from == to) return NoLink::Itself;
    const Kind* sends = KindOf(description, scene, from);
    const Kind* does = KindOf(description, scene, to);
    const bool areOnOff = sends != nullptr && does != nullptr && sends->onOff && does->onOff;
    if (sends == nullptr || (sends->events.empty() && !areOnOff)) return NoLink::NoEvent;
    if (does == nullptr || (does->actions.empty() && !areOnOff)) return NoLink::NoAction;
    if (!CanRead(*scene.Find(from)) || !CanRead(*scene.Find(to))) return NoLink::Unreadable;
    return std::nullopt;
}

bool AreSame(const Description& description, const Scene& scene, const std::uint64_t from, const std::uint64_t to) {
    const Followed followed = FollowedIn(description, scene);
    return EndOf(followed, from) == EndOf(followed, to);
}

std::optional<NoLink> WhyNotSame(const Description& description, const Scene& scene, const std::uint64_t from, const std::uint64_t to) {
    if (!IsOnOff(description, scene, from) || !IsOnOff(description, scene, to)) return NoLink::NotOnOff;
    if (AreSame(description, scene, from, to)) return NoLink::SameAlready;
    // All of both groups are written anew.
    for (const std::uint64_t end : {from, to}) {
        const auto group = GroupOf(description, scene, end);
        if (!std::ranges::all_of(group, [&](const std::uint64_t id) { return CanRead(*scene.Find(id)); })) return NoLink::Unreadable;
    }
    return std::nullopt;
}

std::optional<NoLink> WhyNotAct(const Description& description, const Scene& scene, const std::uint64_t from, const std::uint64_t to,
                                const LinkAct& act) {
    const Kind& sends = *KindOf(description, scene, from);
    const KindAction* action = ActionOf(description, scene, to, act.action);
    if (action == nullptr || std::ranges::find(sends.events, act.event, &KindEvent::name) == sends.events.end()) return NoLink::NoSuchName;
    if (IsOnOff(*KindOf(description, scene, to), act.action) && AreSame(description, scene, from, to)) return NoLink::SameAlready;
    const std::vector<Link> acts = ReadLinks(*scene.Find(from)).acts;
    if (std::ranges::any_of(acts, [&](const Link& one) { return one.to == to && one.act == act; })) return NoLink::ThereAlready;
    if (!action->usedOnly) return std::nullopt;
    if (act.event != kUsedEvent) return NoLink::NeedsUse;
    const bool isTaken = std::ranges::any_of(acts, [&](const Link& one) {
        const KindAction* other = ActionOf(description, scene, one.to, one.act->action);
        return one.act->event == kUsedEvent && other != nullptr && other->usedOnly;
    });
    return isTaken ? std::optional(NoLink::OneIsEnough) : std::nullopt;
}

std::optional<NoLink> WhyNot(const Description& description, const Scene& scene, const std::uint64_t from, const std::uint64_t to,
                             const std::optional<LinkAct>& act) {
    if (const auto never = WhyNever(description, scene, from, to)) return never;
    return act ? WhyNotAct(description, scene, from, to, *act) : WhyNotSame(description, scene, from, to);
}

// With nothing else put right: another link takes its place.
Scene Loosened(const Description& description, const Scene& scene, const Link& link) {
    Changing changing(description, scene);
    changing.Write(link.from, link.At(), std::nullopt);
    return std::move(changing).Done().scene;
}

Error CannotConnect(const NoLink why, const std::uint64_t from, const std::uint64_t to) {
    return Error::Make(ErrorCode::CannotConnect, Said(why), std::to_string(from) + " to " + std::to_string(to));
}

bool IsIn(const std::string_view member, const std::string_view whole) {
    return member.starts_with(whole) && (member.size() == whole.size() || member[whole.size()] == '.');
}

} // namespace

std::string Link::At() const {
    return act ? detail::JoinPlace(EventMember(act->event), place) : std::string(kState);
}

bool Link::IsAt(const std::string_view member) const { return IsIn(member, At()); }

std::vector<Link> LinksOf(const Scene& scene) {
    std::vector<Link> links;
    for (const auto& object : scene.objects) {
        Written written = ReadLinks(*object);
        if (written.of) links.push_back({.from = object->Id(), .to = *written.of});
        std::ranges::move(written.acts, std::back_inserter(links));
    }
    return links;
}

bool CanRead(const SceneObject& object) { return ReadLinks(object).canRead; }

bool IsOfLinks(const std::string_view member) { return IsIn(member, kOn) || IsIn(member, kState); }

bool IsBroken(const Description& description, const Scene& scene, const Link& link) {
    if (link.act) return !scene.Find(link.to);
    return link.from == link.to || !IsOnOff(description, scene, link.from) || !IsOnOff(description, scene, link.to);
}

std::vector<std::string> SilentEventsOf(const SceneObject& object) {
    Written written = ReadLinks(object);
    std::erase_if(written.events, [&](const std::string& event) {
        return std::ranges::any_of(written.acts, [&](const Link& one) { return one.act->event == event; });
    });
    return std::move(written.events);
}

std::optional<SharedStart> SharedStartOf(const Description& description, const Scene& scene, const std::uint64_t id) {
    if (GroupOf(description, scene, id).size() < 2) return std::nullopt;
    const auto leader = scene.Find(EndOf(FollowedIn(description, scene), id));
    const std::string& starts = description.FindKind(leader->Kind())->starts;
    if (starts.empty()) return std::nullopt;
    const auto value = leader->Data().Find(starts);
    if (!value) return SharedStart{leader->Id(), false};
    const auto isOn = value->AsBool();
    return isOn ? std::optional(SharedStart{leader->Id(), *isOn}) : std::nullopt;
}

std::vector<std::uint64_t> GroupOf(const Description& description, const Scene& scene, const std::uint64_t id) {
    const Followed followed = FollowedIn(description, scene);
    const std::uint64_t end = EndOf(followed, id);
    std::vector<std::uint64_t> group;
    for (const auto& object : scene.objects) {
        if (EndOf(followed, object->Id()) == end) group.push_back(object->Id());
    }
    return group;
}

bool LinkOffer::Has(const std::optional<LinkAct>& act) const { return act ? std::ranges::find(acts, *act) != acts.end() : same; }

LinkOffer OfferOf(const Description& description, const Scene& scene, const std::uint64_t from, const std::uint64_t to, const Link* const instead) {
    if (instead != nullptr) return OfferOf(description, Loosened(description, scene, *instead), from, to);
    if (const auto never = WhyNever(description, scene, from, to)) return {.why = never};
    LinkOffer offer;
    const auto notSame = WhyNotSame(description, scene, from, to);
    offer.same = !notSame;
    // Two that are on or off are asked about for that; the others for the first act there could have been.
    std::optional<NoLink> why = notSame == NoLink::NotOnOff ? std::nullopt : notSame;
    for (const KindEvent& event : KindOf(description, scene, from)->events) {
        for (const KindAction& action : KindOf(description, scene, to)->actions) {
            LinkAct act{event.name, action.name};
            const auto notThis = WhyNotAct(description, scene, from, to, act);
            if (!notThis) offer.acts.push_back(std::move(act));
            else if (!why) why = notThis;
        }
    }
    if (!offer.Any()) offer.why = why;
    return offer;
}

Result<Linked> Connected(const Description& description, const Scene& scene, const std::uint64_t from, const std::uint64_t to,
                         const std::optional<LinkAct>& act, const Link* const instead) {
    for (const std::uint64_t id : {from, to}) {
        if (!scene.Find(id)) return Base::Err(NoSuch(id));
    }
    const std::vector<Link> links = LinksOf(scene);
    if (instead != nullptr && std::ranges::find(links, *instead) == links.end()) {
        return Base::Err(Error::Make(ErrorCode::Unknown, "there is no such link", detail::Join(std::to_string(instead->from), instead->At())));
    }
    if (const auto why = WhyNot(description, instead != nullptr ? Loosened(description, scene, *instead) : scene, from, to, act)) {
        return Base::Err(CannotConnect(*why, from, to));
    }
    Changing changing(description, scene);
    if (instead != nullptr && act && instead->act && from == instead->from && act->event == instead->act->event) {
        changing.Replace(*instead, to, act->action);
        changing.Note().made = Link{from, to, act, instead->place};
    } else {
        if (instead != nullptr) changing.TakeOut(*instead);
        changing.Note().made = act ? MakeAct(description, changing, from, to, *act) : MakeSame(description, changing, from, to);
    }
    return std::move(changing).Done();
}

Result<Linked> Disconnected(const Description& description, const Scene& scene, const std::uint64_t from, const std::string_view at) {
    const auto object = scene.Find(from);
    if (!object) return Base::Err(NoSuch(from));
    const std::vector<Link> links = LinksOf(scene);
    const auto link = std::ranges::find_if(links, [&](const Link& one) { return one.from == from && one.At() == at; });
    if (link == links.end()) {
        const std::string where = detail::Join(std::to_string(from), at);
        if (!CanRead(*object)) return Base::Err(Error::Make(ErrorCode::CannotConnect, "its links are not written as the game reads them", where));
        return Base::Err(Error::Make(ErrorCode::Unknown, "there is no such link", where));
    }
    Changing changing(description, scene);
    changing.TakeOut(*link);
    return std::move(changing).Done();
}

Linked Without(const Description& description, const Scene& scene, const std::uint64_t id) {
    std::vector<Link> links = LinksOf(scene);
    const auto own = std::ranges::count_if(links, [&](const Link& link) { return link.from == id && link.to != id; });
    std::erase_if(links, [&](const Link& link) { return link.from == id || link.to != id; });
    Scene rest = scene;
    std::erase_if(rest.objects, [&](const auto& object) { return object->Id() == id; });
    Changing changing(description, std::move(rest));
    changing.TakeOutAll(links);
    changing.Note().gone += static_cast<std::size_t>(own);
    return std::move(changing).Done();
}

Scene WithCopiedLinks(const Description& description, const Scene& scene,
                      const std::span<const std::pair<std::uint64_t, std::uint64_t>> copies) {
    const std::map<std::uint64_t, std::uint64_t> copyOf(copies.begin(), copies.end());
    Changing changing(description, scene);
    for (const auto& [original, copy] : copies) {
        const Written written = ReadLinks(*scene.Find(original));
        changing.Write(copy, kState, std::nullopt);
        changing.Write(copy, kOn, std::nullopt);
        // The state of itself is nobody's: the copy need not be wrong in the same way.
        if (written.of && *written.of != original && copyOf.contains(*written.of)) changing.Follow(copy, copyOf.at(*written.of));
        for (const std::string& event : written.events) {
            const auto isOf = [&](const Link& link) { return link.act->event == event; };
            // Nothing at all is something the original says: used, it does nothing.
            if (std::ranges::none_of(written.acts, isOf)) changing.Write(copy, EventMember(event), "[]");
            std::vector<Link> kept = written.acts;
            std::erase_if(kept, [&](const Link& link) { return !isOf(link) || !copyOf.contains(link.to); });
            for (const Link& link : kept) changing.Add(copy, event, copyOf.at(link.to), link.act->action);
            if (!kept.empty()) changing.Tidy(copy, event);
        }
    }
    return std::move(changing).Done().scene;
}

} // namespace editor::level
