#pragma once

// Why the Match's admission refused a connection, typed across the wire. The Match puts the refusal in net's Refused
// detail (Rejection::detail) as a fixed code, then the refusal's name for the logs:
//
//   "[refusal N] name"   N: the refusal's value in decimal
//
// The Client reads the code (DecodeAdmissionRefusal), never the name: the name may change without changing what a
// refusal means. A code this build does not know (a Match of another build) reads as no refusal.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::match {

// What the admission found, in the order it checks: the token (VerifyAdmission: Length to Expired), then the seat
// (world::Seats::Take: the user left this match, or no seat is free). A new refusal takes the next value; a value is
// never reused.
enum class AdmissionRefusal : std::uint8_t { Length = 1, Version, Signature, Match, User, Expired, LeftMatch, MatchFull };

// The refusal's name: the text after the code on the wire, and what the Client shows.
[[nodiscard]] std::string_view AdmissionRefusalName(AdmissionRefusal refusal) noexcept;

// The Refused detail of a refusal: its code, then its name.
[[nodiscard]] std::string EncodeAdmissionRefusal(AdmissionRefusal refusal);

// The refusal a Refused detail's code names. nullopt: the detail does not start with a code, or its code names no
// refusal this build knows.
[[nodiscard]] std::optional<AdmissionRefusal> DecodeAdmissionRefusal(std::string_view detail) noexcept;

} // namespace object_fps_pvp::match
