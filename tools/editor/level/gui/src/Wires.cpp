#include "editor/level/gui/Wires.hpp"

#include "editor/level/gui/LinkPanels.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <utility>

namespace editor::level::gui {
namespace {

namespace Gui = editor::gui;
namespace color = editor::gui::color;

// All in pixels.
constexpr float kDot = 8;
constexpr float kNearDot = 12;
constexpr float kEnd = 6;
constexpr float kNearLine = 6;
constexpr float kThick = 4;
constexpr float kEdge = 4; // around a line, so that it is seen on every ground
constexpr float kRise = 46;
constexpr float kRiseMore = 30; // for each more between the same two
constexpr float kDash = 11;
constexpr float kDashApart = 6;
constexpr float kTip = 13;
constexpr float kSign = 11; // half of the "=" plate
constexpr ImVec2 kBroken{46, -26}; // where a link to nothing ends
constexpr int kParts = 32;
constexpr ImU32 kSame = color::kBlue;
constexpr ImU32 kAct = color::kGreen;

float Apart(const ImVec2 a, const ImVec2 b) { return std::hypot(a.x - b.x, a.y - b.y); }

bool AreSameTwo(const Link& a, const Link& b) { return std::minmax(a.from, a.to) == std::minmax(b.from, b.to); }

} // namespace

ImVec2 Wires::Bow::At(const float t) const {
    const float a = (1 - t) * (1 - t);
    const float b = 2 * t * (1 - t);
    const float c = t * t;
    return {a * from.x + b * over.x + c * to.x, a * from.y + b * over.y + c * to.y};
}

float Wires::Bow::DistanceTo(const ImVec2 point) const {
    float least = std::numeric_limits<float>::max();
    for (int i = 1; i <= kParts; ++i) {
        const ImVec2 a = At(static_cast<float>(i - 1) / kParts);
        const ImVec2 b = At(static_cast<float>(i) / kParts);
        const ImVec2 way{b.x - a.x, b.y - a.y};
        const float length = way.x * way.x + way.y * way.y;
        const float t = length > 0 ? std::clamp(((point.x - a.x) * way.x + (point.y - a.y) * way.y) / length, 0.0F, 1.0F) : 0;
        least = std::min(least, Apart(point, {a.x + way.x * t, a.y + way.y * t}));
    }
    return least;
}

void Wires::Follow(const Level& level, const std::vector<std::uint64_t>& chosen) {
    const Scene& scene = level.Objects();
    const Description& description = level.Game().description;
    all_ = LinksOf(scene);
    if (chosen_ && std::ranges::find(all_, *chosen_) == all_.end()) chosen_.reset();
    Choose(level, chosen_);
    std::vector<std::uint64_t> about = chosen;
    if (chosen_) about.insert(about.end(), {chosen_->from, chosen_->to});
    std::vector<std::uint64_t> same; // with all that are in the state of one of them
    for (const std::uint64_t id : about) {
        const auto object = scene.Find(id);
        const Kind* kind = object ? description.FindKind(object->Kind()) : nullptr;
        if (kind == nullptr || !kind->onOff || std::ranges::find(same, id) != same.end()) continue;
        std::ranges::move(GroupOf(description, scene, id), std::back_inserter(same));
    }
    shown_.clear();
    std::ranges::copy_if(all_, std::back_inserter(shown_), [&](const Link& link) {
        const auto isIn = [&](const std::vector<std::uint64_t>& those, const std::uint64_t id) { return std::ranges::find(those, id) != those.end(); };
        return !link.IsOwn() && (isIn(about, link.from) || isIn(about, link.to) || (!link.act && isIn(same, link.from)));
    });
}

void Wires::Choose(const Level& level, std::optional<Link> link) {
    chosen_ = std::move(link);
    offer_ = chosen_ ? OfferOf(level.Game().description, level.Objects(), chosen_->from, chosen_->to, &*chosen_) : LinkOffer{};
}

std::optional<Wires::Grip> Wires::Under(const ImVec2 mouse) const {
    if (dot_ && Apart(mouse, *dot_) <= kNearDot) return Grip{Part::Dot};
    if (const auto chosen = std::ranges::find_if(drawn_, [&](const Drawn& one) { return one.link == chosen_; }); chosen != drawn_.end()) {
        if (Apart(mouse, chosen->bow.to) <= kNearDot) return Grip{Part::To, chosen->link};
        if (!chosen->isBroken && Apart(mouse, chosen->bow.from) <= kNearDot) return Grip{Part::From, chosen->link};
    }
    const Drawn* nearest = nullptr;
    float least = kNearLine;
    for (const Drawn& one : drawn_) {
        const float distance = one.bow.DistanceTo(mouse);
        if (distance > least) continue;
        least = distance;
        nearest = &one;
    }
    return nearest != nullptr ? std::optional(Grip{Part::Line, nearest->link}) : std::nullopt;
}

void Wires::Take(const Level& level, const Grip& grip, const std::uint64_t of, const bool isHeld) {
    if (grip.part == Part::Line) return;
    Pull pull;
    pull.pullsFrom = grip.part == Part::From;
    pull.isHeld = isHeld;
    if (grip.part != Part::Dot) pull.instead = grip.link;
    pull.end = !pull.instead ? of : pull.pullsFrom ? pull.instead->to : pull.instead->from;
    for (const auto& object : level.Objects().objects) {
        const std::uint64_t id = object->Id();
        if (id == pull.end) continue;
        pull.offers.emplace(id, OfferOf(level.Game().description, level.Objects(), pull.pullsFrom ? id : pull.end, pull.pullsFrom ? pull.end : id,
                                        pull.instead ? &*pull.instead : nullptr));
    }
    pull_ = std::move(pull);
}

void Wires::Over(const std::vector<std::uint64_t>& things) {
    pull_->over.reset();
    // One it can be connected to, also behind one it cannot.
    for (const std::uint64_t id : things) {
        if (id == pull_->end) continue;
        if (Fits(id)) {
            pull_->over = id;
            return;
        }
        if (!pull_->over) pull_->over = id;
    }
}

bool Wires::Fits(const std::uint64_t id) const {
    if (!pull_) return false;
    const auto offer = pull_->offers.find(id);
    return offer != pull_->offers.end() && offer->second.Any();
}

void Wires::Draw(const Gui::Speech& speech, const Level& level, const Ends& ends, const std::optional<ImVec2> dot, const ImVec2 mouse) {
    drawn_.clear();
    dot_ = dot;
    const auto bowOf = [](const ImVec2 from, const ImVec2 to, const float rise) {
        return Bow{from, {(from.x + to.x) / 2, std::min(from.y, to.y) - rise}, to};
    };
    for (std::size_t i = 0; i < shown_.size(); ++i) {
        const Link& link = shown_[i];
        if (pull_ && pull_->instead == link) continue; // it is in the hand
        const auto from = ends(link.from);
        if (!from) continue;
        const bool isBroken = IsBroken(level.Game().description, level.Objects(), link);
        const auto to = isBroken ? std::optional(ImVec2{from->x + kBroken.x, from->y + kBroken.y}) : ends(link.to);
        if (!to) continue;
        const auto before = std::count_if(shown_.begin(), shown_.begin() + static_cast<std::ptrdiff_t>(i), [&](const Link& other) { return AreSameTwo(other, link); });
        drawn_.push_back({link, bowOf(*from, *to, isBroken ? 0 : kRise + kRiseMore * static_cast<float>(before)), isBroken});
        DrawOne(speech, level, drawn_.back());
    }
    ImDrawList& list = *ImGui::GetWindowDrawList();
    if (dot && !pull_) {
        list.AddCircleFilled(*dot, kDot + 2, IM_COL32_WHITE);
        list.AddCircleFilled(*dot, kDot, kSame);
    }
    if (!pull_) return;
    const auto from = !pull_->instead && dot ? dot : ends(pull_->end);
    if (!from) return;
    const Bow bow = bowOf(*from, mouse, kRise);
    list.AddBezierQuadratic(bow.from, bow.over, bow.to, IM_COL32_WHITE, kThick + kEdge);
    list.AddBezierQuadratic(bow.from, bow.over, bow.to, kSame, kThick);
    list.AddCircleFilled(*from, kDot, kSame);
}

void Wires::DrawOne(const Gui::Speech& speech, const Level& level, const Drawn& one) const {
    ImDrawList& list = *ImGui::GetWindowDrawList();
    const Bow& bow = one.bow;
    const bool isChosen = one.link == chosen_;
    const ImU32 rgba = one.isBroken ? color::kError : one.link.act ? kAct : kSame;
    list.AddBezierQuadratic(bow.from, bow.over, bow.to, isChosen ? color::kChosen : IM_COL32_WHITE, kThick + kEdge * (isChosen ? 1.5F : 1));
    if (!one.link.act || one.isBroken) {
        list.AddBezierQuadratic(bow.from, bow.over, bow.to, rgba, kThick);
    } else {
        // Dashes, as even as short pieces of the bow are.
        float along = 0;
        ImVec2 last = bow.from;
        for (int i = 1; i <= kParts * 4; ++i) {
            const ImVec2 next = bow.At(static_cast<float>(i) / (kParts * 4));
            if (std::fmod(along, kDash + kDashApart) < kDash) list.AddLine(last, next, rgba, kThick);
            along += Apart(last, next);
            last = next;
        }
        const ImVec2 way{bow.to.x - bow.over.x, bow.to.y - bow.over.y};
        const float length = std::max(std::hypot(way.x, way.y), 1.0F);
        const ImVec2 ahead{way.x / length * kTip, way.y / length * kTip};
        const ImVec2 foot{bow.to.x - ahead.x, bow.to.y - ahead.y};
        list.AddTriangleFilled(bow.to, {foot.x - ahead.y / 2, foot.y + ahead.x / 2}, {foot.x + ahead.y / 2, foot.y - ahead.x / 2}, rgba);
    }
    const ImVec2 middle = bow.At(0.5F);
    if (one.isBroken) {
        Gui::Plate({bow.to.x, bow.to.y}, "?").Draw(rgba);
    } else if (one.link.act) {
        Gui::Plate({middle.x, middle.y - kEdge}, TextOf(speech, level, one.link)).Draw(rgba);
    } else {
        list.AddRectFilled({middle.x - kSign - 2, middle.y - kSign - 2}, {middle.x + kSign + 2, middle.y + kSign + 2}, IM_COL32_WHITE, 5);
        list.AddRectFilled({middle.x - kSign, middle.y - kSign}, {middle.x + kSign, middle.y + kSign}, rgba, 4);
        for (const float down : {-3.5F, 3.5F}) list.AddLine({middle.x - 5, middle.y + down}, {middle.x + 5, middle.y + down}, IM_COL32_WHITE, 2.5F);
    }
    if (!isChosen) return;
    for (const ImVec2 end : {bow.to, bow.from}) {
        list.AddCircleFilled(end, kEnd + 3, color::kChosen);
        list.AddCircleFilled(end, kEnd, IM_COL32_WHITE);
        if (one.isBroken) break;
    }
}

} // namespace editor::level::gui
