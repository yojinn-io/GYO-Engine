#pragma once

// The engine's boot logo inside the program: assets/gyo_boot_logo.png's bytes, defined in the source EmbedPng.cmake
// generates at build time.

#include <cstddef>
#include <span>

namespace GYO::Engine::BootLogo::Detail {

std::span<const std::byte> EngineLogoPng() noexcept;

} // namespace GYO::Engine::BootLogo::Detail
