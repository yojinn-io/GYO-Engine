#pragma once

#include "TestSupport.hpp"

// A game that says what a new map of it is made of.
namespace editor_tests {

inline void AddNewMap(const std::filesystem::path& root) {
    const auto file = root / "games/object_fps_pvp/editor/description.json";
    std::string description = ReadFile(file);
    WriteFile(file, description.insert(description.find('{') + 1, R"("new_map": {"files": [
        {"path": "scenes/{id}.json", "register": {"type": "text", "id": "sample.scene.{id}"}, "content": {"version": 1, "id": "{id}", "objects": []}},
        {"path": "maps/{id}.json", "register": {"type": "text", "id": "sample.arena.{id}"}, "index": {"file": "maps/arenas.json", "member": "arenas"},
         "content": {"id": "{id}", "width": "{width}", "depth": "{depth}", "map": "sample.map.{id}", "scene": "scenes/{id}.json", "spawns": "{spawns}"}},
        {"path": "trips/{id}.json", "register": {"type": "text", "id": "sample.trip.{id}"}, "index": {"file": "trips/trips.json", "member": "trips"},
         "content": {"id": "{id}", "name": "{name}", "legs": [{"map": "{id}", "stage": "field"}]}}],
        "terrain": {"map": "sample.map.{id}", "region": "sample.map.{id}.{file}", "folder": "maps/{id}", "source": "maps-src/{id}", "cell": 0.5}}, )"));
    WriteFile(ContentFolder(root) / "trips/trips.json", R"({"version": 1, "trips": []})");
}

// What the game answers of one called inn (InspectProbe.cpp), and of what is saved beside it.
inline void AnswerInn(const std::filesystem::path& folder, const std::string& problems) {
    WriteFile(folder / "given_answer.json", R"({"schema": "gyo.check_answer", "version": 1, "checked": ["scenes/inn.json", "maps/inn.json",
        "trips/inn.json", "maps/arenas.json", "trips/trips.json", "scenes/town.json", "weapons/nailer/weapon.json"], "problems": [)" + problems + "]}");
}

} // namespace editor_tests
