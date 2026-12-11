#include "engine/input/KeyCodeName.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace GYO::Engine::Input {

namespace {

// Every enumerator of KeyCode with its name, in the enumeration's order, but Unidentified: a key a backend does not
// know is not one data can name (W3C gives it no code name either), so no file can pick every unknown key at once.
constexpr auto kNames = std::to_array<std::pair<KeyCode, std::string_view>>({
    {KeyCode::A, "A"},
    {KeyCode::B, "B"},
    {KeyCode::C, "C"},
    {KeyCode::D, "D"},
    {KeyCode::E, "E"},
    {KeyCode::F, "F"},
    {KeyCode::G, "G"},
    {KeyCode::H, "H"},
    {KeyCode::I, "I"},
    {KeyCode::J, "J"},
    {KeyCode::K, "K"},
    {KeyCode::L, "L"},
    {KeyCode::M, "M"},
    {KeyCode::N, "N"},
    {KeyCode::O, "O"},
    {KeyCode::P, "P"},
    {KeyCode::Q, "Q"},
    {KeyCode::R, "R"},
    {KeyCode::S, "S"},
    {KeyCode::T, "T"},
    {KeyCode::U, "U"},
    {KeyCode::V, "V"},
    {KeyCode::W, "W"},
    {KeyCode::X, "X"},
    {KeyCode::Y, "Y"},
    {KeyCode::Z, "Z"},
    {KeyCode::Digit1, "Digit1"},
    {KeyCode::Digit2, "Digit2"},
    {KeyCode::Digit3, "Digit3"},
    {KeyCode::Digit4, "Digit4"},
    {KeyCode::Digit5, "Digit5"},
    {KeyCode::Digit6, "Digit6"},
    {KeyCode::Digit7, "Digit7"},
    {KeyCode::Digit8, "Digit8"},
    {KeyCode::Digit9, "Digit9"},
    {KeyCode::Digit0, "Digit0"},
    {KeyCode::Enter, "Enter"},
    {KeyCode::Escape, "Escape"},
    {KeyCode::Backspace, "Backspace"},
    {KeyCode::Tab, "Tab"},
    {KeyCode::Space, "Space"},
    {KeyCode::Minus, "Minus"},
    {KeyCode::Equal, "Equal"},
    {KeyCode::BracketLeft, "BracketLeft"},
    {KeyCode::BracketRight, "BracketRight"},
    {KeyCode::Backslash, "Backslash"},
    {KeyCode::IntlHash, "IntlHash"},
    {KeyCode::Semicolon, "Semicolon"},
    {KeyCode::Quote, "Quote"},
    {KeyCode::Backquote, "Backquote"},
    {KeyCode::Comma, "Comma"},
    {KeyCode::Period, "Period"},
    {KeyCode::Slash, "Slash"},
    {KeyCode::CapsLock, "CapsLock"},
    {KeyCode::F1, "F1"},
    {KeyCode::F2, "F2"},
    {KeyCode::F3, "F3"},
    {KeyCode::F4, "F4"},
    {KeyCode::F5, "F5"},
    {KeyCode::F6, "F6"},
    {KeyCode::F7, "F7"},
    {KeyCode::F8, "F8"},
    {KeyCode::F9, "F9"},
    {KeyCode::F10, "F10"},
    {KeyCode::F11, "F11"},
    {KeyCode::F12, "F12"},
    {KeyCode::PrintScreen, "PrintScreen"},
    {KeyCode::ScrollLock, "ScrollLock"},
    {KeyCode::Pause, "Pause"},
    {KeyCode::Insert, "Insert"},
    {KeyCode::Home, "Home"},
    {KeyCode::PageUp, "PageUp"},
    {KeyCode::Delete, "Delete"},
    {KeyCode::End, "End"},
    {KeyCode::PageDown, "PageDown"},
    {KeyCode::ArrowRight, "ArrowRight"},
    {KeyCode::ArrowLeft, "ArrowLeft"},
    {KeyCode::ArrowDown, "ArrowDown"},
    {KeyCode::ArrowUp, "ArrowUp"},
    {KeyCode::NumLock, "NumLock"},
    {KeyCode::NumpadDivide, "NumpadDivide"},
    {KeyCode::NumpadMultiply, "NumpadMultiply"},
    {KeyCode::NumpadSubtract, "NumpadSubtract"},
    {KeyCode::NumpadAdd, "NumpadAdd"},
    {KeyCode::NumpadEnter, "NumpadEnter"},
    {KeyCode::Numpad1, "Numpad1"},
    {KeyCode::Numpad2, "Numpad2"},
    {KeyCode::Numpad3, "Numpad3"},
    {KeyCode::Numpad4, "Numpad4"},
    {KeyCode::Numpad5, "Numpad5"},
    {KeyCode::Numpad6, "Numpad6"},
    {KeyCode::Numpad7, "Numpad7"},
    {KeyCode::Numpad8, "Numpad8"},
    {KeyCode::Numpad9, "Numpad9"},
    {KeyCode::Numpad0, "Numpad0"},
    {KeyCode::NumpadDecimal, "NumpadDecimal"},
    {KeyCode::IntlBackslash, "IntlBackslash"},
    {KeyCode::ContextMenu, "ContextMenu"},
    {KeyCode::F13, "F13"},
    {KeyCode::F14, "F14"},
    {KeyCode::F15, "F15"},
    {KeyCode::F16, "F16"},
    {KeyCode::F17, "F17"},
    {KeyCode::F18, "F18"},
    {KeyCode::F19, "F19"},
    {KeyCode::F20, "F20"},
    {KeyCode::F21, "F21"},
    {KeyCode::F22, "F22"},
    {KeyCode::F23, "F23"},
    {KeyCode::F24, "F24"},
    {KeyCode::ControlLeft, "ControlLeft"},
    {KeyCode::ShiftLeft, "ShiftLeft"},
    {KeyCode::AltLeft, "AltLeft"},
    {KeyCode::SuperLeft, "SuperLeft"},
    {KeyCode::ControlRight, "ControlRight"},
    {KeyCode::ShiftRight, "ShiftRight"},
    {KeyCode::AltRight, "AltRight"},
    {KeyCode::SuperRight, "SuperRight"},
});

} // namespace

std::optional<KeyCode> KeyCodeFromName(const std::string_view name) {
    const auto found = std::ranges::find(kNames, name, &std::pair<KeyCode, std::string_view>::second);
    if (found == kNames.end()) return std::nullopt;
    return found->first;
}

std::string_view KeyCodeName(const KeyCode key) {
    const auto found = std::ranges::find(kNames, key, &std::pair<KeyCode, std::string_view>::first);
    return found == kNames.end() ? std::string_view() : found->second;
}

} // namespace GYO::Engine::Input
