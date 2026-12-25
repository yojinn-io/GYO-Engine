#pragma once

// The deploy gate as the world tests use it (safehouse phase 1 S1-f, phase 2 E2): the shipped content with the
// safehouse arena furnished by a scene of the tests' own, one gate (it stands at x 8.9 to 9.1, z 6.3 to 7.7, on the open
// floor), and the inputs of players stood before it looking at it.

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Fixtures.hpp"
#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/Scene.hpp"

#include <cstdint>
#include <memory>
#include <numbers>
#include <optional>
#include <string>

namespace object_fps_pvp::test {

// The test scene's one object (GateContent's gate).
inline constexpr K::EntityId kGate = PW::SceneEntity(501);
// Looking along +X (sim::ViewDirection: yaw 0 looks along +Z).
inline constexpr float kAlongX = std::numbers::pi_v<float> / 2;
// Where a player stands before GateContent's gate.
inline constexpr Math::Vec3 kBeforeGate{8.0F, 0.0F, 7.0F};

// The index of a shipped stage.
inline std::size_t Stage(const std::string& id) {
    const auto stage = ShippedContent()->FindStage(id);
    REQUIRE_MESSAGE(stage.has_value(), id);
    return *stage;
}

inline PW::PlayerInput Look(const float yaw, const float pitch = 0.0F) {
    PW::PlayerInput input;
    input.present = 1;
    input.yaw = yaw;
    input.pitch = pitch;
    return input;
}

inline PW::PlayerInput Pressed(PW::PlayerInput input, const PW::PressKey key) {
    input.Press(key, true);
    return input;
}

// A scene of one object (id 501) of a kind.
inline std::string SceneOf(const std::string& kind, const std::string& data) {
    return R"({"version": 1, "id": "room", "objects": [{"id": 501, "set": ")" + kind + R"(", "data": )" + data + "}]}";
}

inline std::optional<PW::SceneContent> ReadScene(const std::string& text, std::string& error) {
    return PW::ParseScene(text, ShippedContent()->kinds, PW::SceneTables{}, error);
}

// The shipped content with the safehouse arena's scene one gate.
inline std::shared_ptr<const PW::GameContent> GateContent() {
    static const std::shared_ptr<const PW::GameContent> content = [] {
        auto copy = std::make_shared<PW::GameContent>(*ShippedContent());
        std::string error;
        auto scene = ReadScene(SceneOf("deploy", R"({"at": [9.0, 0.0, 7.0], "yaw": 0.0, "size": [0.2, 2.2, 1.4], "color": [0.2, 0.6, 0.3]})"), error);
        REQUIRE_MESSAGE(scene.has_value(), error);
        copy->scenes[SafehouseArena()] = std::move(*scene);
        return std::shared_ptr<const PW::GameContent>(std::move(copy));
    }();
    return content;
}

// Whether a player's input says it is ready to go on (world::kHoldReadyToGo).
enum class Ready : std::uint8_t { No, Yes };

// The input of a player before the gate: looking at it, ready to go on or not. The cases not about the sync point
// (cutscene product-deploy-shot revision 3, section 8.8) are ready from the start, so the step they assert is the one
// the departure alone decides.
inline PW::PlayerInput Gaze(const Ready ready = Ready::Yes) {
    PW::PlayerInput input = Look(kAlongX);
    input.Hold(PW::kHoldReadyToGo, ready == Ready::Yes);
    return input;
}
// ... and pressing E (using the gate).
inline PW::PlayerInput GazeUsing(const Ready ready = Ready::Yes) { return Pressed(Gaze(ready), PW::kPressInteract); }

} // namespace object_fps_pvp::test
