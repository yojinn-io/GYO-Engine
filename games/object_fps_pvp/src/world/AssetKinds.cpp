#include "world/AssetKinds.hpp"

#include "data/AmbienceFields.hpp"
#include "object_fps_pvp/sim/PlayerAnimation.hpp"

#include <algorithm>

namespace object_fps_pvp::world {

namespace {

// Whether the path is written this way: {owner} is a whole folder where it is first and the same after, {file} or {name} is the rest.
bool IsWrittenAs(std::string_view way, std::string_view path) {
    constexpr std::string_view kOwner = "{owner}";
    std::string_view owner;
    while (!way.empty()) {
        if (way == "{file}" || way == "{name}") return !path.empty() && path.find('/') == std::string_view::npos;
        const bool isOwner = way.starts_with(kOwner);
        if (isOwner && owner.empty()) owner = path.substr(0, path.find('/'));
        const std::string_view next = isOwner ? owner : way.substr(0, 1);
        if (next.empty() || !path.starts_with(next)) return false;
        path.remove_prefix(next.size());
        way.remove_prefix(isOwner ? kOwner.size() : 1);
    }
    return path.empty();
}

} // namespace

const std::vector<AssetKind>& AssetKinds() {
    static const std::vector<AssetKind> kinds = [] {
        const data::Words weapon{"武器", "Weapon"};
        constexpr double kGround = 0.001;
        // A gun is more than its files: its rules, its item and how it is held. None of these can be added to yet.
        std::vector<AssetKind> all;
        all.push_back({.name = "player_model", .label = {"プレイヤーのモデル", "Player model"}, .holds = "model",
                       .place = {"characters/player/models/{file}", "object_fps_pvp.model.character.{name}"}, .canAdd = false, .checkedWith = CheckedWith::Characters,
                       .pictures = AssetPlace{"characters/player/textures/{file}", "object_fps_pvp.texture.player.{name}"},
                       .rules = ModelRules{.bones = true, .groundMetres = kGround,
                                           .nodes = {{std::string(sim::kWeaponNode), {"「weapon_r」がありません。ほかの人の手に武器が出なくなります", "There is no \"weapon_r\": others are seen without their weapon"}}}}});
        all.push_back({.name = "arms_model", .label = {"腕のモデル", "Arms model"}, .holds = "model",
                       .place = {"characters/player/arms/models/{file}", "object_fps_pvp.model.player.{name}"}, .canAdd = false,
                       .pictures = AssetPlace{"characters/player/arms/textures/{file}", "object_fps_pvp.texture.player.arms.{name}"}, .rules = ModelRules{.bones = true}});
        all.push_back({.name = "viewmodel", .label = {"手元の武器のモデル", "First-person weapon model"}, .holds = "model", .owner = weapon,
                       .place = {"weapons/{owner}/viewmodel/models/{file}", "object_fps_pvp.model.{owner}"}, .canAdd = false,
                       .pictures = AssetPlace{"weapons/{owner}/viewmodel/textures/{file}", "object_fps_pvp.texture.{owner}.{name}"}, .rules = ModelRules{}});
        all.push_back({.name = "world_weapon", .label = {"ほかの人が持つ武器のモデル", "Third-person weapon model"}, .holds = "model", .owner = weapon,
                       .place = {"weapons/{owner}/world/models/{file}", "object_fps_pvp.model.weapon.{owner}.world"}, .canAdd = false,
                       .pictures = AssetPlace{"weapons/{owner}/world/textures/{file}", "object_fps_pvp.texture.weapon.{owner}.world.{name}"},
                       .rules = ModelRules{.nodes = {{std::string(sim::kGripNode), {"「grip」がありません。モデルの原点を手で持つことになります", "There is no \"grip\": it is held at its origin"}}}}});
        // After the player's: its folder is one of these by its path alone.
        all.push_back({.name = "monster_model", .label = {"モンスターのモデル", "Monster model"}, .holds = "model", .owner = data::Words{"まとまりの名前", "Set name"},
                       .place = {"characters/{owner}/models/{file}", "object_fps_pvp.model.monster.{owner}"}, .checkedWith = CheckedWith::Characters,
                       .pictures = AssetPlace{"characters/{owner}/textures/{file}", "object_fps_pvp.texture.monster.{owner}.{name}"},
                       .rules = ModelRules{.bones = true, .front = true, .groundMetres = kGround}});
        all.push_back({.name = "body_clip", .label = {"全身の動き", "Full-body animation"}, .holds = "clips",
                       .place = {"animations/ual_mannequin/{file}", "object_fps_pvp.model.animation.{name}"}, .canAdd = false, .checkedWith = CheckedWith::Characters, .moves = {"player_model"}});
        all.push_back({.name = "player_clip", .label = {"全身の動き（プレイヤー用）", "Full-body animation (the player's own)"}, .holds = "clips",
                       .place = {"characters/player/animations/{file}", "object_fps_pvp.model.player.{name}"}, .canAdd = false, .checkedWith = CheckedWith::Characters, .moves = {"player_model"}});
        all.push_back({.name = "viewmodel_clip", .label = {"手元の武器の動き", "First-person animation"}, .holds = "clips", .owner = weapon,
                       .place = {"weapons/{owner}/viewmodel/animations/{file}", "object_fps_pvp.model.animation.{owner}.viewmodel.{name}"}, .canAdd = false,
                       .moves = {"viewmodel", "arms_model"},
                       .markers = AssetKind::Markers{
                           .place = {"weapons/{owner}/viewmodel/viewmodel.anim_events.json", "object_fps_pvp.anim_events.{owner}.viewmodel"},
                           .events = {{.event = "magazine_in", .label = {"弾倉が入る", "Magazine goes in"},
                                       .help = data::Words{"リロードの音を、この時刻に合わせます", "The reload's sound is timed to it"}, .once = true}}},
                       .sounds = AssetKind::Sounds{
                           .place = {"weapons/{owner}/viewmodel/viewmodel.event_sounds.json", "object_fps_pvp.event_sounds.{owner}.viewmodel"},
                           .groups = {"effects"},
                           .events = {{.event = "shoot", .label = {"撃った時", "When it is fired"}, .help = {}, .once = false, .at = "Shoot"}},
                           .from = "weapons/{owner}/viewmodel/{owner}_viewmodel.json",
                           .markersMember = "animation_events_asset_id",
                           .soundsMember = "event_sounds_asset_id"}});
        all.push_back({.name = "sound", .label = {"音", "Sound"}, .holds = "sound", .place = {"audio/{file}", "object_fps_pvp.audio.{name}"}});
        all.push_back({.name = "music", .label = {"BGM", "Music"}, .help = data::Words{"ゲームではまだ流れません", "The game does not play it yet"}, .holds = "sound", .place = {"audio/{file}", "object_fps_pvp.bgm.{name}"}});
        all.push_back({.name = data::kAmbienceKind, .label = {"環境音", "Ambience"}, .holds = "sound",
                       .place = {"audio/{file}", "object_fps_pvp.ambience.{name}"}});
        // What stands in a map and is only there: no person and no weapon (world/Props.hpp).
        all.push_back({.name = std::string(kPropModel), .label = {"小道具のモデル", "Prop model"}, .holds = "model",
                       .place = {"props/models/{file}", "object_fps_pvp.model.prop.{name}"}, .checkedWith = CheckedWith::Scenes,
                       .pictures = AssetPlace{"props/textures/{file}", "object_fps_pvp.texture.prop.{name}"}, .rules = ModelRules{.front = true}});
        return all;
    }();
    return kinds;
}

bool IsOfKind(const std::string_view kind, const std::string_view id, const std::string_view path) {
    const auto found = std::ranges::find(AssetKinds(), kind, &AssetKind::name);
    return found != AssetKinds().end() && IsWrittenAs(found->place.path, path) && IsWrittenAs(found->place.id, id);
}

bool IsAssetFile(const std::string_view path) {
    // Data can be beside the raw material, and is read: how loud the sounds are is in their folder.
    const bool isData = path.ends_with(".json");
    return std::ranges::any_of(AssetKinds(), [&](const AssetKind& kind) {
        return (!isData && (IsWrittenAs(kind.place.path, path) || (kind.pictures && IsWrittenAs(kind.pictures->path, path)))) ||
               (kind.markers && IsWrittenAs(kind.markers->place.path, path)) ||
               (kind.sounds && (IsWrittenAs(kind.sounds->place.path, path) || IsWrittenAs(kind.sounds->from, path)));
    });
}

std::optional<CheckedWith> CheckedWithOf(const std::string_view path) {
    const auto kind = std::ranges::find_if(AssetKinds(), [&](const AssetKind& its) { return its.checkedWith && IsWrittenAs(its.place.path, path); });
    return kind != AssetKinds().end() ? kind->checkedWith : std::nullopt;
}

} // namespace object_fps_pvp::world
