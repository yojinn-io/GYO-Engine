#pragma once

#include "engine/input/Input.hpp"

#include <string_view>

namespace object_fps_pvp::client {

// A key and its name as the screen says it: the key the controls read and the words shown come from one constant.
struct NamedKey final {
    GYO::Engine::Input::KeyCode key;
    std::string_view name;
};

} // namespace object_fps_pvp::client
