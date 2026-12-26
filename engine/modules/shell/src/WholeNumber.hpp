#pragma once

#include <cstdint>

#include "engine/json/Document.hpp"

namespace GYO::Engine::Shell::Detail {

enum class WholeNumberRead : std::uint8_t { Fits = 1, NotANumber, NotWhole, OutOfRange };

struct WholeNumber final {
    WholeNumberRead read;
    std::int64_t value; // when read is Fits
};

// A JSON number as an integer the way JSON Schema's "integer" takes it: any number whose value is whole ("1", "1.0",
// "1e3"), here also within int64. "-0" and "-0.0" read as 0.
[[nodiscard]] WholeNumber ReadWholeNumber(Json::Value value);

} // namespace GYO::Engine::Shell::Detail
