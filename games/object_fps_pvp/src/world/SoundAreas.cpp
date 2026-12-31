#include "object_fps_pvp/world/SoundAreas.hpp"

#include "data/AmbienceFields.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "world/AreaFields.hpp"
#include "world/Placeables.hpp"
#include "world/SceneFields.hpp"

#include <any>
#include <array>
#include <optional>
#include <string>
#include <tuple>

namespace object_fps_pvp::world {

namespace {

const FieldTable<SoundArea>& SoundAreaTable() {
    static const FieldTable<SoundArea> table =
        FieldTable<SoundArea>()
            .Part(&SoundArea::box, AreaTable())
            .Group("ambience", &SoundArea::ambience, {"環境音", "Ambience"}, data::AmbienceTable<SceneTables>())
            .Help({"この中では、マップの環境音のかわりにこれが流れます。マップと同じ音なら、音量だけが変わります",
                   "Heard in here in place of the map's ambience. If it is the same sound, only its volume changes"});
    return table;
}

std::optional<SceneData> ReadSoundArea(const Json::ObjectView& data, const SceneTables& tables, SceneProblem& problem) {
    return ReadObject(SoundAreaTable(), data, tables, "a sound area", problem, [](const SoundArea& area) {
        K::Hasher h;
        HashValue(h, std::string("gyo.object_fps_pvp.sound_area/1"));
        return SceneData{.digest = Digest64(h), .put = [](K::World&, K::EntityId) {}, .read = area};
    });
}

} // namespace

std::vector<SoundArea> SoundAreasOf(const SceneContent& scene) {
    std::vector<SoundArea> areas;
    for (const SceneObject& object : scene.objects) {
        if (object.kind != kSoundAreasKind) continue;
        areas.push_back(std::any_cast<const SoundArea&>(object.data.read));
        areas.back().id = object.id;
    }
    return areas;
}

const SoundArea* SoundAreaAt(const std::span<const SoundArea> areas, const Math::Vec3& ear, const std::optional<std::uint32_t> last) noexcept {
    constexpr float kHoldsMetres = 0.5F;
    const auto order = [](const SoundArea& area) { return std::tuple{area.box.size.x * area.box.size.y * area.box.size.z, area.id}; };
    const SoundArea* heard = nullptr;
    for (const SoundArea& area : areas) {
        if (!area.box.Holds(ear, area.id == last ? kHoldsMetres : 0.0F)) continue;
        if (heard == nullptr || order(area) < order(*heard)) heard = &area;
    }
    return heard;
}

Placeable PlaceableSoundArea() {
    return {.label = {"音のエリア", "Sound area"},
            .icon = "sound_area",
            .firstId = 1301,
            .at = "at",
            .yaw = "yaw",
            .box = {.size = std::string("size"), .pivot = {0.5, 0.0, 0.5}, .color = std::array<double, 3>{0.95, 0.65, 0.2}},
            .fields = SoundAreaTable().Notes()};
}

SceneKind SoundAreasKind() {
    SceneKind kind;
    kind.name = kSoundAreasKind;
    kind.build = [](O::WorldSetup&) {};
    kind.readScene = &ReadSoundArea;
    return kind;
}

} // namespace object_fps_pvp::world
