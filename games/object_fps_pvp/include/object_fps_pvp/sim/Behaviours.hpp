#pragma once

// What a monster does of its own that a point may have off (pvp-monster-patrol declaration 3.3). A brain says which of them
// it has and what it does without one (sim/Brain.hpp); a point of a scene, which are on (world/Monsters.hpp). The names are
// the files' members.

#include <algorithm>
#include <array>
#include <bitset>
#include <cstddef>
#include <optional>
#include <string_view>

namespace object_fps_pvp::sim {

struct Behaviour final {
    std::string_view name;
    // The editor's words for it, and what it says of it.
    std::string_view ja, en;
    std::string_view helpJa, helpEn;
    // Of a point that does not say.
    bool on;
};
inline constexpr auto kBehaviours = std::to_array<Behaviour>({
    {"patrol", "見回る", "Patrol", "オンなら、経路があればそのとおりに歩き、なければ近くを歩き回ります。オフなら、出現した場所に立って見張ります",
     "On, it walks its route, or about nearby when it has none. Off, it stands guard where it comes out", true},
    {"investigate", "音を聞きつける", "Investigate sounds", "オンなら、銃声を聞くと警戒して見に行きます。オフなら、銃声には気づきません。撃たれれば反応します",
     "On, it goes to look into a shot it hears. Off, it hears none; it still reacts when it is hit", true},
    {"search", "見失ったら探す", "Search after losing you", "オンなら、見失ったときと、見えない相手に攻撃されたときに、相手がいた場所のあたりを探します。オフなら、見失うとすぐにあきらめて戻ります",
     "On, it searches about where you were when it loses you, or when one it cannot see strikes it. Off, it gives up at once when it loses you, and goes back", true},
});

// Some of them, by their places in kBehaviours.
using BehaviourSet = std::bitset<kBehaviours.size()>;

// The place of the one of that name.
[[nodiscard]] constexpr std::optional<std::size_t> BehaviourNamed(const std::string_view name) noexcept {
    const auto found = std::ranges::find(kBehaviours, name, &Behaviour::name);
    return found == kBehaviours.end() ? std::nullopt : std::optional(static_cast<std::size_t>(found - kBehaviours.begin()));
}

// Those on at a point that says nothing.
[[nodiscard]] inline BehaviourSet UnsaidBehaviours() noexcept {
    BehaviourSet on;
    for (std::size_t i = 0; i < kBehaviours.size(); ++i) on.set(i, kBehaviours[i].on);
    return on;
}

} // namespace object_fps_pvp::sim
