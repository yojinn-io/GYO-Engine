#include "object_fps_pvp/world/Expeditions.hpp"

#include "data/JsonFields.hpp"
#include "world/ContentText.hpp"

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
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported expedition version");
        ExpeditionFile expedition;
        expedition.id = data::String(data::Member(json, "id"), "id");
        if (expedition.id.empty() || expedition.id.size() > sim::kMaxContentIdBytes) throw std::runtime_error("id is 1 to 64 characters");
        expedition.name = data::String(data::Member(json, "name"), "name");
        const auto legs = data::Member(json, "legs").AsArray();
        if (!legs) throw std::runtime_error("legs is not an array");
        for (const auto item : legs.value()) {
            const auto leg = data::AsObject(item, "a leg");
            ExpeditionFile::Leg read{data::String(data::Member(leg, "arena"), "a leg's arena"), data::String(data::Member(leg, "mode"), "a leg's mode")};
            if (read.arena.empty()) throw std::runtime_error("leg " + std::to_string(expedition.legs.size()) + " names no arena");
            if (read.mode.empty()) throw std::runtime_error("leg " + std::to_string(expedition.legs.size()) + " names no mode");
            expedition.legs.push_back(std::move(read));
        }
        if (expedition.legs.empty()) throw std::runtime_error("legs is empty");
        expedition.afterLast = ReadAfterLast(data::Member(json, "after_last"));
        return expedition;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<ExpeditionContent> ResolveExpedition(const ExpeditionFile& file, const std::vector<sim::ArenaContent>& arenas,
                                                   const std::vector<ModeContent>& modes, std::string& error) {
    error.clear();
    ExpeditionContent expedition{file.id, file.name, {}, file.afterLast};
    for (std::size_t i = 0; i < file.legs.size(); ++i) {
        const ExpeditionFile::Leg& leg = file.legs[i];
        const std::string at = "leg " + std::to_string(i) + ": ";
        const auto arena = std::find_if(arenas.begin(), arenas.end(), [&](const sim::ArenaContent& a) { return a.id == leg.arena; });
        if (arena == arenas.end()) {
            error = at + "no installed arena has the id '" + leg.arena + "'";
            return std::nullopt;
        }
        ExpeditionContent::Leg resolved{static_cast<std::size_t>(arena - arenas.begin()), std::nullopt};
        if (leg.mode != kRoomMode) {
            const auto mode = std::find_if(modes.begin(), modes.end(), [&](const ModeContent& m) { return m.id == leg.mode; });
            if (mode == modes.end()) {
                error = at + "no installed mode has the id '" + leg.mode + "'";
                return std::nullopt;
            }
            if (!mode->Plays(leg.arena)) {
                error = at + "mode '" + leg.mode + "' does not play arena '" + leg.arena + "'";
                return std::nullopt;
            }
            resolved.mode = static_cast<std::size_t>(mode - modes.begin());
        }
        expedition.legs.push_back(resolved);
    }
    return expedition;
}

std::optional<std::vector<ExpeditionContent>> LoadExpeditions(const std::string& root, const std::vector<sim::ArenaContent>& arenas,
                                                              const std::vector<ModeContent>& modes, std::string& error) {
    error.clear();
    GYO::Engine::IO::FS::NativeFileSystem fs;
    const std::string folder = root + "/expeditions/";
    auto listText = ReadContentText(fs, folder + "expeditions.json", error);
    if (!listText) return std::nullopt;
    auto list = ParseExpeditionList(*listText, error);
    if (!list) {
        error = folder + "expeditions.json: " + error;
        return std::nullopt;
    }
    std::vector<ExpeditionContent> expeditions;
    for (const std::string& name : *list) {
        const std::string path = folder + name;
        const auto fail = [&](const std::string& why) {
            error = path + ": " + why;
            return std::nullopt;
        };
        auto text = ReadContentText(fs, path, error);
        if (!text) return std::nullopt;
        auto file = ParseExpedition(*text, error);
        if (!file) return fail(error);
        auto expedition = ResolveExpedition(*file, arenas, modes, error);
        if (!expedition) return fail(error);
        if (std::any_of(expeditions.begin(), expeditions.end(), [&](const ExpeditionContent& e) { return e.id == expedition->id; })) {
            return fail("another installed expedition has the id '" + expedition->id + "'");
        }
        expeditions.push_back(std::move(*expedition));
    }
    return expeditions;
}

} // namespace object_fps_pvp::world
