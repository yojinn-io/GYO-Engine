#pragma once

// Rooms whose things are bound (scene-binding declaration 3), as the world's tests and the Client's use them: the shipped
// content (and the tests' own chest table) with the first arena furnished by a scene of the tests' own, linked.

#include "ChestTestSupport.hpp"

#include "object_fps_pvp/world/Bindings.hpp"
#include "object_fps_pvp/world/Doors.hpp"
#include "object_fps_pvp/world/OnOff.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace object_fps_pvp::test {

// Where a player stands, looking along +Z, 1 m before the thing it uses.
inline constexpr Math::Vec3 kBeforeThing{14.5F, 0.0F, 3.5F};
inline constexpr std::uint32_t kThing = 50;
// Other things, away from it: a switch and a door (its leaf x 5 to 6, at z 10; open, it runs along -Z at x 5).
inline constexpr std::uint32_t kFarSwitch = 60;
inline constexpr std::uint32_t kFarDoor = 70;

// One object of a scene file; on: its "on" (empty: not written).
inline std::string Bound(const std::uint32_t id, const std::string& set, const std::string& data, const std::string& on = {}) {
    return R"({"id": )" + std::to_string(id) + R"(, "set": ")" + set + R"(", "data": )" + data + (on.empty() ? std::string() : R"(, "on": )" + on) + "}";
}
// ... with the state of another, of (its "state").
inline std::string Linked(std::string object, const std::uint32_t of) {
    object.pop_back();
    return object + R"(, "state": {"of": )" + std::to_string(of) + "}}";
}
// ... a box 1 m wide and 2 m high; more: its kind's own members.
inline std::string BoxAt(const std::string& at, const std::string& more = {}) {
    return R"({"at": )" + at + R"(, "yaw": 0, "size": [1, 2, 0.2], "color": [0.2, 0.2, 0.2])" + more + "}";
}
inline std::string SwitchData(const std::string& at, const bool startsOn = false) {
    return BoxAt(at, std::string(R"(, "color_on": [0, 1, 0], "starts_on": )") + (startsOn ? "true" : "false"));
}
inline std::string DoorData(const std::string& hinge, const bool open = false) {
    return R"({"hinge": )" + hinge + R"(, "yaw": 0, "width": 1, "height": 2.1, "thickness": 0.1, "swing": 1.5707963, "open": )" +
           (open ? "true" : "false") + R"(, "color": [0.5, 0.3, 0.2]})";
}
inline std::string FarSwitch(const std::string& on = {}, const bool startsOn = false) {
    return Bound(kFarSwitch, "switches", SwitchData("[5, 0, 16]", startsOn), on);
}
inline std::string FarDoor(const bool open = false) { return Bound(kFarDoor, "doors", DoorData("[5, 0, 10]", open)); }

// Every kind that can be used, as an object whose front is 1 m ahead of a player at (x, 0, z - 1).
struct Usable final {
    std::string set;
    std::function<std::string(const std::string& x, const std::string& z)> dataAt;
    std::string prompt;  // what a Client says at it, with nothing bound
    [[nodiscard]] std::string Data() const { return dataAt("14.5", "4.5"); }
};
inline const std::vector<Usable>& Usables() {
    using Text = const std::string&;
    const auto place = [](Text x, Text z) { return "[" + x + ", 0, " + z + "]"; };
    const auto box = [place](const std::string& more) { return [=](Text x, Text z) { return BoxAt(place(x, z), more); }; };
    static const std::vector<Usable> all{
        // Its hinge half its width aside: the middle of its leaf is what the player looks at.
        {"doors", [place](Text x, Text z) { return DoorData(place(std::to_string(std::stof(x) - 0.5F), z)); }, "[E] 開ける"},
        {"merchants", box(R"(, "merchant": "outfitter")"), "[E] 話しかける"},
        {"stash", box({}), "[E] 倉庫を開く"},
        {"quest_boards", box({}), "[E] 依頼を見る"},
        {"deploy", box({}), "[E] 出発する"},
        {"extracts", box({}), "[E] 撤離する"},
        {"chests", box(R"(, "slots": 12, "table": "known_crate")"), "[E] 調べる"},
        {"switches", [place](Text x, Text z) { return SwitchData(place(x, z)); }, "[E] スイッチを入れる"},
    };
    return all;
}

inline std::shared_ptr<PW::GameContent> BoundRoom(const std::string& objects) {
    auto content = std::make_shared<PW::GameContent>(*ChestContent(objects));
    const auto wrong = PW::LinkScene(content->scenes[0], content->kinds, PW::SceneSite{content->arenas[0], content->characters.Player().bodySize});
    REQUIRE_MESSAGE(!wrong.has_value(), wrong->detail);
    return content;
}

inline bool IsOn(const K::World& world, const std::uint32_t id) { return world.Get<PW::OnOffState>(PW::SceneEntity(id))->on != 0; }
inline bool IsOpen(const K::World& world, const std::uint32_t id) { return IsOn(world, id); }

} // namespace object_fps_pvp::test
