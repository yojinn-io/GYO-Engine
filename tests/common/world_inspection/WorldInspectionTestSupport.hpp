#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "engine/kernel/Kernel.hpp"
#include "engine/logging/Logger.hpp"
#include "engine/logging/MemorySink.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/world_inspection/Inspect.hpp"

// Shared by the world_inspection tests: a Logger with one MemorySink, the records of the Module cut into
// snapshots, and Product helpers.

namespace GYO::Test::WorldInspection {

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace L = GYO::Engine::Logging;
namespace WI = GYO::Engine::WorldInspection;

// The sink "memory" takes every category from Trace up; the World inspection's category from `inspection` up.
struct Logged {
    std::shared_ptr<L::MemorySink> memory = std::make_shared<L::MemorySink>();
    std::optional<L::LoggerHandle> handle;

    explicit Logged(L::Level inspection = L::Level::Trace) {
        L::LoggerOptions options;
        options.sinks.push_back({.name = "memory",
                                 .sink = memory,
                                 .filter = {.minimum = L::Level::Trace,
                                            .levels = {{.prefix = std::string(WI::kCategory), .minimum = inspection}}}});
        auto installed = L::Install(std::move(options));
        REQUIRE(installed);
        handle.emplace(std::move(installed.value()));
    }

    [[nodiscard]] std::vector<L::StoredRecord> Category(const std::string_view category) const {
        std::vector<L::StoredRecord> out;
        for (auto& record : memory->Records()) {
            if (record.category == category) out.push_back(std::move(record));
        }
        return out;
    }
};

// One run of records from "begin" to "end".
struct Snapshot {
    std::string world;
    std::string kind;
    std::uint64_t version = 0;
    std::vector<L::StoredRecord> records;

    [[nodiscard]] std::vector<const L::StoredRecord*> Section(const std::string_view section) const {
        std::vector<const L::StoredRecord*> out;
        for (const L::StoredRecord& record : records) {
            if (record.text == section) out.push_back(&record);
        }
        return out;
    }
};

// The field named key, which must be there and of that type.
inline const L::StoredField& Field(const L::StoredRecord& record, const std::string_view key, const L::FieldValue::Type type) {
    const L::StoredField* field = record.Find(key);
    REQUIRE_MESSAGE(field != nullptr, "no field " << key << " in " << record.text);
    REQUIRE_MESSAGE(field->type == type, "field " << key << " of " << record.text << " has another type");
    return *field;
}

inline std::string Text(const L::StoredRecord& record, const std::string_view key) {
    return Field(record, key, L::FieldValue::Type::String).text;
}

inline std::uint64_t Uint(const L::StoredRecord& record, const std::string_view key) {
    return Field(record, key, L::FieldValue::Type::Uint).uintValue;
}

inline bool Bool(const L::StoredRecord& record, const std::string_view key) {
    return Field(record, key, L::FieldValue::Type::Bool).boolValue;
}

// The Module's records cut at each "begin"; a run with no "end" stays open (its last record is not "end").
inline std::vector<Snapshot> Snapshots(const Logged& logged) {
    std::vector<Snapshot> out;
    for (L::StoredRecord& record : logged.Category(WI::kCategory)) {
        if (record.text == "begin") {
            Snapshot snapshot;
            snapshot.world = record.world;
            snapshot.kind = Text(record, "kind");
            snapshot.version = Uint(record, "version");
            out.push_back(std::move(snapshot));
        }
        REQUIRE_MESSAGE(!out.empty(), "a record before any begin: " << record.text);
        out.back().records.push_back(std::move(record));
    }
    return out;
}

inline std::vector<Snapshot> OfKind(const std::vector<Snapshot>& all, const std::string_view world,
                                    const std::string_view kind) {
    std::vector<Snapshot> out;
    for (const Snapshot& snapshot : all) {
        if (snapshot.world == world && snapshot.kind == kind) out.push_back(snapshot);
    }
    return out;
}

inline std::unique_ptr<O::Product> Make(O::ProductDescription d) {
    auto built = O::Product::Build(std::move(d), {});
    REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().message + "\n" + built.error().detail));
    return std::move(*built);
}

inline void Frame(O::Product& p) {
    auto ran = p.RunFrame();
    REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
}

} // namespace GYO::Test::WorldInspection
