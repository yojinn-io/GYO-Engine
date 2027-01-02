#pragma once

// The fields of a scene object's data: a kind's field table (data/FieldTable.hpp) is read against the tables a scene's
// objects may name something of.

#include "data/FieldTable.hpp"
#include "object_fps_pvp/world/SceneKinds.hpp"
#include "world/ContentLists.hpp"

#include <optional>
#include <string_view>

namespace object_fps_pvp::world {

namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;

using data::FieldNote;
using data::FieldRefused;

template <typename Fields>
using FieldTable = data::FieldTable<Fields, SceneTables>;

// How far the editor's buttons turn a thing: fifteen degrees, as its ring does.
inline constexpr double kYawStep = 0.2617994;

// A kind's reader (SceneReader) by its table: make has the fields read, and makes of them what the scene has of the
// object. nullopt with problem: the first thing wrong.
template <typename Fields, typename Make>
[[nodiscard]] std::optional<SceneData> ReadObject(const FieldTable<Fields>& table, const Json::ObjectView& object, const SceneTables& tables,
                                                  const std::string_view what, SceneProblem& problem, Make&& make) {
    return data::ReadOrRefuse(problem, [&] { return make(table.Read(object, tables, what)); });
}

} // namespace object_fps_pvp::world
