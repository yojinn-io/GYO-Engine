#pragma once

// The admission token the matches service signs for each player of a Match (gateway declaration D5; the Go side is
// services/token/token.go, and both are checked against services/token/testdata/admission_vectors.txt). Integers
// big-endian:
//
//   version u8 (= 1) | matchId u64 | userId u64 | expiresAt u64 (Unix seconds) | mac [32]
//   mac = HMAC-SHA256(key, the 25 bytes before it)
//
// A new field is a new version: a Match refuses a version it does not know.
//
// The key is the Match's own (the matches service draws one per Match and hands it to the process). The check needs
// nobody else: no lookup, no call to the services.

#include "object_fps_pvp/match/AdmissionRefusal.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace object_fps_pvp::match {

inline constexpr std::uint8_t kAdmissionVersion = 1;
inline constexpr std::size_t kAdmissionSigned = 1 + 8 + 8 + 8;
inline constexpr std::size_t kAdmissionSize = kAdmissionSigned + 32;

// HMAC-SHA256 (RFC 2104) over the engine's SHA-256.
[[nodiscard]] std::array<std::byte, 32> HmacSha256(std::span<const std::byte> key, std::span<const std::byte> message);

// The layout, the signature (compared in constant time), then the Match, the user and the expiry (refused from
// expiresAt on): the token's refusals (Length to Expired). nullopt: admitted.
[[nodiscard]] std::optional<AdmissionRefusal> VerifyAdmission(std::span<const std::byte> key, std::span<const std::byte> token,
                                                              std::int64_t nowUnixSeconds, std::uint64_t matchId,
                                                              std::uint64_t userId);

} // namespace object_fps_pvp::match
