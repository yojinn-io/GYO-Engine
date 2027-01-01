#pragma once

#include "TownMap.hpp"

#include <regex>
#include <string>
#include <vector>

// The town with ferries, which go along stops: another game's words for a route. Whether one can, and how far it goes
// without stops, its boat's record says.
namespace editor_tests {

inline const std::string kFerryKind = R"({
    "kind": "ferries", "label": {"ja": "渡し船", "en": "Ferry"}, "first_id": 701, "at": "at", "yaw": "yaw",
    "box": {"size": [0.6, 1.8, 0.6], "pivot": [0.5, 0, 0.5], "color": [0.5, 0.3, 0.6]}, "against_wall": false, "fields": [
        {"name": "at", "type": "position", "label": {"ja": "位置", "en": "Position"}, "unit": "m"},
        {"name": "yaw", "type": "angle", "label": {"ja": "向き", "en": "Direction"}, "initial": 0},
        {"name": "boat", "type": "reference", "label": {"ja": "船", "en": "Boat"}, "list": "boats"},
        {"name": "sails", "type": "boolean", "label": {"ja": "出航する", "en": "Sails"}, "optional": true, "unwritten": true, "when": "boat.rig.sails", "initial": true},
        {"name": "trip", "type": "group", "label": {"ja": "航路", "en": "Trip"}, "optional": true, "when": "boat.rig.sails", "fields": [
            {"name": "stops", "type": "list", "label": {"ja": "停泊地", "en": "Stops"}, "min": 1, "max": 4, "of": {"type": "group", "label": {"ja": "停泊地", "en": "Stop"}, "fields": [
                {"name": "where", "type": "position", "label": {"ja": "位置", "en": "Position"}, "unit": "m"}]}},
            {"name": "turns", "type": "choice", "label": {"ja": "終点では", "en": "At the last"}, "choices": [
                {"value": "back", "label": {"ja": "引き返す", "en": "Goes back"}}, {"value": "round", "label": {"ja": "一周する", "en": "Goes round"}}], "initial": "back"},
            {"name": "waits", "type": "number", "label": {"ja": "停泊時間", "en": "Waits"}, "unit": "s", "optional": true, "min": 0, "initial": 2}]}],
    "route": {"points": "trip.stops", "loop": "trip.turns", "loop_value": "round", "on": "sails", "radius": "boat.rig.reach"}})";

inline const std::string kBoatList = R"("boats": {"label": {"ja": "船", "en": "Boats"}, "index": "boats/boats.json", "member": "boats"})";

inline const std::string kBoatRecords = R"("records": [{"name": "boats", "label": {"ja": "船", "en": "Boats"}, "page": false,
    "files": {"index": "boats/boats.json", "member": "boats"}, "id": "id", "fields": [
        {"name": "id", "type": "id", "label": {"ja": "ID", "en": "Id"}},
        {"name": "rig", "type": "group", "label": {"ja": "帆", "en": "Rig"}, "optional": true, "fields": [
            {"name": "sails", "type": "mark", "label": {"ja": "帆あり", "en": "Has sails"}, "optional": true},
            {"name": "reach", "type": "number", "label": {"ja": "範囲", "en": "Reach"}, "unit": "m", "optional": true, "min": 0, "initial": 2}]}]}])";

inline std::string Ferry(const int id, const std::string& at, const std::string& more = {}, const std::string& boat = "slow") {
    return R"({"id": )" + std::to_string(id) + R"(, "set": "ferries", "data": {"at": )" + at + R"(, "yaw": 0, "boat": ")" + boat + "\"" + (more.empty() ? "" : ", " + more) + "}}";
}

// The editor writes a whole coordinate with .0, and an author does not: it is the same number.
inline std::string Plain(const std::string& text) { return std::regex_replace(text, std::regex(R"(\.0(?=[,\]}]))"), ""); }

// What such a thing's data has after what every one has.
inline std::string MoreOf(const std::string& written) {
    const std::string text = Plain(written);
    const std::size_t from = text.find(',', text.find("\"boat\":"));
    return from == std::string::npos ? "" : text.substr(from + 1, text.size() - from - 3);
}

inline std::filesystem::path MakeHarbor(const std::string& name, const std::vector<std::string>& objects) {
    const auto root = MakeTown(name);
    const auto content = ContentFolder(root);
    const std::filesystem::path description = root / "games/object_fps_pvp/editor/description.json";
    std::string text = ReadFile(description);
    const std::string placeable = "\"placeable\": [";
    text.insert(text.find(placeable) + placeable.size(), kFerryKind + ",");
    const std::string lists = "\"lists\": {";
    text.insert(text.find(lists) + lists.size(), kBoatList + ",");
    text.erase(text.rfind('}'));
    WriteFile(description, text + ", " + kBoatRecords + "}");
    WriteFile(content / "boats/boats.json", R"({"boats": ["slow.json", "raft.json"]})");
    WriteFile(content / "boats/slow.json", R"({"id": "slow", "rig": {"sails": true, "reach": 1.5}})");
    WriteFile(content / "boats/raft.json", R"({"id": "raft"})");
    std::string all;
    for (const std::string& object : objects) all += (all.empty() ? "" : ",\n") + object;
    WriteFile(content / kPath, R"({"version": 1, "id": "town", "objects": [)" + all + "]}");
    return root;
}

} // namespace editor_tests
