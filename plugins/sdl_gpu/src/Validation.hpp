#pragma once

// Whether the device is made with the GPU API's validation (gpu-validation declaration, section 2.3): the Product's
// SDLGPUOptions::validation when it gives one; when it gives none, the environment variable GYO_GPU_VALIDATION, as
// Bevy applies wgpu's InstanceFlags::with_env (WGPU_VALIDATION, wgpu-types/src/instance.rs:316-330) only to the
// settings' default (bevy_render/src/settings.rs:144). No SDL: the adapter reads the variable
// (GPUDevice::ValidationWith) and hands it here.

#include <optional>
#include <string_view>

namespace GYO::Plugins::SDLGPU {

// The variable's name.
inline constexpr char kValidationVariable[] = "GYO_GPU_VALIDATION";

// asked: the Product's option, nullopt when it gives none. environment: the variable's value, nullptr when it is not
// set. An option given: the option. None given: not set or empty, off; "0", off; any other value, on. Empty counts as
// not set, as SDL's hints read it (SDL_GetStringBoolean, SDL_hints.c:300-304); wgpu's with_env takes it as on.
[[nodiscard]] constexpr bool ValidationFrom(const std::optional<bool> asked, const char* const environment) noexcept {
    if (asked.has_value()) return *asked;
    if (environment == nullptr) return false;
    const std::string_view value(environment);
    if (value.empty()) return false;
    return value != "0";
}

} // namespace GYO::Plugins::SDLGPU
