#pragma once

#include "engine/kernel/Declarations.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// Plan (spec D.1): one per schedule, built once at Finish, never rebuilt
// (DI-KS 3, spec D-1, D-6). Serial order of System steps and sync points. The
// hook rounds after the last sync point (spec F-12) and the message trim when
// the outermost Run ends (event cursor declaration 3.2) are done by the
// Executor and are not steps. It depends only on registration order and declarations: not on
// hash order, addresses, threads or platform.

namespace GYO::Kernel {

// A SHA-256 over a versioned byte encoding (World::Summary; a Module's own
// fingerprints, such as the authority Module's consistency fingerprint). The
// version is part of the hashed bytes and of the text form, so a change of
// encoding never passes for a change of content.
struct Fingerprint {
    std::uint32_t version = 0;
    std::string sha256;

    // "<version>:<64 hex digits>".
    [[nodiscard]] std::string Text() const { return std::to_string(version) + ":" + sha256; }

    friend bool operator==(const Fingerprint&, const Fingerprint&) = default;
};

enum class StepKind : std::uint8_t {
    System,
    SyncPoint,
};

struct Step {
    StepKind kind;
    // System: its registrationSeq. Otherwise 0.
    std::uint32_t system = 0;
    // System name, or the sync point's name ("<stage>" for a stage end).
    std::string name;
};

struct Plan {
    std::string schedule;
    std::vector<Step> steps;
    // The schedule's ScheduleOptions::hookRoundLimit (spec F-12): the hook rounds
    // after the last sync point are not a step.
    std::optional<std::uint32_t> hookRoundLimit;
};

} // namespace GYO::Kernel
