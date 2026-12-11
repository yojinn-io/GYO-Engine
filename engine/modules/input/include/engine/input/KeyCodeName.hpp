#pragma once

// Key names for data (docs/architecture/target/v2/input.zh-Hant.md): a KeyCode written in a file is its enumerator's
// name, which is the W3C UI Events "code" name of the key (as Bevy's KeyCode is serialized). One table for every
// Module that reads a key from data.

#include <optional>
#include <string_view>

#include "engine/input/Input.hpp"

namespace GYO::Engine::Input {

// The key named name (case sensitive); none for a name the table does not have.
[[nodiscard]] std::optional<KeyCode> KeyCodeFromName(std::string_view name);

// key's name; empty for a value that is not an enumerator.
[[nodiscard]] std::string_view KeyCodeName(KeyCode key);

} // namespace GYO::Engine::Input
