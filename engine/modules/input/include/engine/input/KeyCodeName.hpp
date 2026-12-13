#pragma once

// Key names for data (docs/architecture/target/v2/input.zh-Hant.md): a KeyCode written in a file is its enumerator's
// identifier. Those follow the W3C UI Events "code" names but for the letters ("A", W3C "KeyA") and the Super keys
// ("SuperLeft", W3C "MetaLeft"; Bevy's names too). One table for every Module that reads a key from data.

#include <optional>
#include <string_view>

#include "engine/input/Input.hpp"

namespace GYO::Engine::Input {

// The key named name (case sensitive); none for a name the table does not have.
[[nodiscard]] std::optional<KeyCode> KeyCodeFromName(std::string_view name);

// key's name; empty for Unidentified and for a value that is not an enumerator.
[[nodiscard]] std::string_view KeyCodeName(KeyCode key);

} // namespace GYO::Engine::Input
