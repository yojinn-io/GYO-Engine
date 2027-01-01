#include "object_fps_pvp/world/Expeditions.hpp"

#include "data/JsonFields.hpp"
#include "world/ContentReading.hpp"

#include <algorithm>
#include <stdexcept>

namespace object_fps_pvp::world {

namespace {

AfterLast ReadAfterLast(const GYO::Engine::Json::Value& value) {
    const std::string text = data::String(value, "after_last");
    if (text == "first") return AfterLast::First;
    if (text == "leave") return AfterLast::Leave;
    throw std::runtime_error("after_last is not \"first\" or \"leave\": " + text);
}

std::optional<std::size_t> ReadAfterFailure(const GYO::Engine::Json::Value& value, const std::size_t legs) {
    if (const auto text = value.AsString()) {
        if (text.value() == "leave") return std::nullopt;
        throw std::runtime_error("after_failure is not \"leave\" or a leg: " + std::string(text.value()));
    }
    const auto json = data::AsObject(value, "after_failure");
    data::OnlyMembers(json, {"leg"}, "after_failure");
    const std::uint64_t leg = data::Unsigned(data::Member(json, "leg"), "after_failure.leg");
    if (leg >= legs) throw std::runtime_error("after_failure.leg is " + std::to_string(leg) + ", of " + std::to_string(legs) + " legs (counted from 0)");
    return static_cast<std::size_t>(leg);
}

} // namespace

std::optional<std::vector<std::string>> ParseExpeditionList(const std::string_view text, std::string& error) {
    error.clear();
    try {
        return data::ParseFileList(text, "expeditions", "expedition", "an expedition file");
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<ExpeditionFile> ParseExpedition(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the expedition");
        data::OnlyMembers(json, {"version", "id", "name", "legs", "after_last", "after_failure"}, "the expedition");
        if (data::Integer(data::Member(json, "version"), "version") != 4) throw std::runtime_error("unsupported expedition version");
        ExpeditionFile expedition;
        expedition.id = data::String(data::Member(json, "id"), "id");
        if (expedition.id.empty() || expedition.id.size() > sim::kMaxContentIdBytes) throw std::runtime_error("id is 1 to 64 characters");
        expedition.name = data::String(data::Member(json, "name"), "name");
        const auto legs = data::Member(json, "legs").AsArray();
        if (!legs) throw std::runtime_error("legs is not an array");
        for (const auto item : legs.value()) {
            const auto leg = data::AsObject(item, "a leg");
            data::OnlyMembers(leg, {"arena", "stage"}, "a leg");
            ExpeditionFile::Leg read{data::String(data::Member(leg, "arena"), "a leg's arena"), data::String(data::Member(leg, "stage"), "a leg's stage")};
            if (read.arena.empty()) throw std::runtime_error("leg " + std::to_string(expedition.legs.size()) + " names no arena");
            if (read.stage.empty()) throw std::runtime_error("leg " + std::to_string(expedition.legs.size()) + " names no stage");
            expedition.legs.push_back(std::move(read));
        }
        if (expedition.legs.empty()) throw std::runtime_error("legs is empty");
        expedition.afterLast = ReadAfterLast(data::Member(json, "after_last"));
        expedition.afterFailure = ReadAfterFailure(data::Member(json, "after_failure"), expedition.legs.size());
        return expedition;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<ExpeditionContent> ResolveExpedition(const ExpeditionFile& file, const std::vector<sim::ArenaContent>& arenas,
                                                   const std::vector<StageContent>& stages, std::string& error) {
    error.clear();
    ExpeditionContent expedition{file.id, file.name, {}, file.afterLast, file.afterFailure};
    for (std::size_t i = 0; i < file.legs.size(); ++i) {
        const ExpeditionFile::Leg& leg = file.legs[i];
        const auto arena = std::find_if(arenas.begin(), arenas.end(), [&](const sim::ArenaContent& a) { return a.id == leg.arena; });
        if (arena == arenas.end()) {
            error = "leg " + std::to_string(i) + ": no installed arena has the id '" + leg.arena + "'";
            return std::nullopt;
        }
        const auto stage = std::find_if(stages.begin(), stages.end(), [&](const StageContent& s) { return s.id == leg.stage; });
        if (stage == stages.end()) {
            error = "leg " + std::to_string(i) + ": no installed stage has the id '" + leg.stage + "'";
            return std::nullopt;
        }
        expedition.legs.push_back(ExpeditionContent::Leg{static_cast<std::size_t>(arena - arenas.begin()), static_cast<std::size_t>(stage - stages.begin())});
    }
    return expedition;
}

std::optional<std::size_t> LegAfter(const ExpeditionContent& expedition, const std::size_t at) {
    if (at + 1 < expedition.legs.size()) return at + 1;
    if (expedition.afterLast == AfterLast::First) return std::size_t{0};
    return std::nullopt;
}

data::ContentList ExpeditionFiles() { return {"expeditions", {"遠征", "Expeditions"}, data::ListedFiles{"expeditions/expeditions.json", "expeditions"}}; }

bool ReadExpeditions(ContentReading& reading, const std::vector<sim::ArenaContent>& arenas, const std::vector<StageContent>& stages,
                     std::vector<ExpeditionContent>& expeditions) {
    const auto files = reading.List(ExpeditionFiles(), ParseExpeditionList);
    // A scene may be wrong by now, which stops nothing.
    if (!files || std::ranges::any_of(*files, [](const ContentReading::File& file) { return !file.text; })) return reading.Stop();
    for (const ContentReading::File& file : *files) {
        data::Refusal refusal;
        const auto read = ParseExpedition(*file.text, refusal.detail);
        auto expedition = read ? ResolveExpedition(*read, arenas, stages, refusal.detail) : std::nullopt;
        if (expedition && std::ranges::find(expeditions, expedition->id, &ExpeditionContent::id) != expeditions.end()) {
            refusal = {.member = "id",
                       .message = data::Words{"同じIDの遠征があります", "Another expedition has this id"},
                       .detail = "another installed expedition has the id '" + expedition->id + "'"};
            expedition.reset();
        }
        if (!expedition) {
            reading.Refuse(file.path, std::move(refusal));
            return reading.Stop();
        }
        expeditions.push_back(std::move(*expedition));
        reading.Read(file.path);
    }
    return true;
}

} // namespace object_fps_pvp::world
