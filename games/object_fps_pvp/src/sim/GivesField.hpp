#pragma once

// The effects something gives, as its file lists them: "gives": [{ "effect": "bleeding", "seconds": 30 }]. An item and a
// character's attack write the same, so the fields and what is refused of them are said once.

#include "object_fps_pvp/sim/GivenEffect.hpp"

#include "data/FieldTable.hpp"

#include <optional>
#include <string>
#include <vector>

namespace object_fps_pvp::sim {

// How long an effect or a use lasts, and what is said of one that may not.
[[nodiscard]] data::FieldRange EffectSeconds() noexcept;
inline constexpr const char* kNotEffectSeconds = "is not above 0 and at most a day";

struct GivenFields final {
    std::string effect;
    std::optional<double> seconds;
};
using GivesList = std::optional<std::vector<GivenFields>>;

// The list's elements, and what is wrong with a whole list, if anything. That each effect is there is said where the
// tables are read (world::LoadGameContent).
[[nodiscard]] data::FieldElement<GivenFields, data::NoTables> GivenElement();
[[nodiscard]] std::optional<std::string> WrongWithGives(const GivesList& gives);

// The member "gives" of a file's object: optional; written, it gives one effect at least and none twice.
template <typename Fields>
void AddGives(data::FieldTable<Fields, data::NoTables>& table, GivesList Fields::* const gives) {
    table.List("gives", gives, {"与える効果", "Gives"}, GivenElement(), {.min = 1})
        .Help({"使った人や、当てた相手に付く効果。未入力なら、何も付きません", "What is put on whoever uses it or is hit by it. If empty, nothing"})
        .Rule("gives", {"同じ効果が二つあります", "One effect twice"},
              [gives](const Fields& read, const data::NoTables&) { return WrongWithGives(read.*gives); });
}

// What was read of it (not written: none), the effects by their ids alone.
[[nodiscard]] std::vector<GivenEffect> GivenOf(GivesList read);

} // namespace object_fps_pvp::sim
