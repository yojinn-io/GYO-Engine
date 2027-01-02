#include "object_fps_pvp/character/CharacterDefinition.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/character/MonsterModel.hpp"
#include "object_fps_pvp/sim/BlockColors.hpp"
#include "object_fps_pvp/sim/CharacterList.hpp"

#include "character/ModelFiles.hpp"
#include "data/FieldTable.hpp"
#include "data/JsonFields.hpp"
#include "sim/EquipmentSlotsJson.hpp"

#include "engine/base/Assert.hpp"
#include "engine/base/Result.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/io/helpers/ReadAllBytes.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::character {

namespace Base = GYO::Engine::Base;
namespace IO = GYO::Engine::IO;
namespace Json = GYO::Engine::Json;

namespace {

// One shape of hitbox.json.
HitShapeDefinition ReadHitShape(const Json::Value& value, const sim::BodyParts& parts,
                                const std::function<std::optional<std::uint32_t>(std::string_view)>& node) {
    const auto json = data::AsObject(value, "a hit shape");
    const auto bone = [&](const std::string_view key) {
        const std::string name = data::String(data::Member(json, key), key);
        const std::optional<std::uint32_t> found = node(name);
        if (!found) throw std::runtime_error("the body has no node '" + name + "'");
        return *found;
    };
    HitShapeDefinition shape;
    const std::string part = data::String(data::Member(json, "part"), "part");
    shape.part = parts.Named(part);
    if (shape.part == sim::HitPart::None) throw std::runtime_error("the character has no part '" + part + "'");
    const std::string kind = data::String(data::Member(json, "kind"), "kind");
    if (kind == "sphere") {
        data::OnlyMembers(json, {"part", "kind", "bone", "offset", "radius"}, "a sphere");
        shape.kind = HitShapeDefinition::Kind::Ball;
        if (data::HasMember(json, "bone")) shape.bones = HitShapeDefinition::Bones{bone("bone"), 0};
        shape.offset = data::Vector3(data::Member(json, "offset"), "offset");
        shape.radius = data::Positive(data::Member(json, "radius"), "radius");
    } else if (kind == "capsule") {
        shape.kind = HitShapeDefinition::Kind::Capsule;
        if (data::HasMember(json, "from") || data::HasMember(json, "to")) {
            data::OnlyMembers(json, {"part", "kind", "from", "to", "offset", "offset_to", "radius"}, "a capsule on bones");
            shape.bones = HitShapeDefinition::Bones{bone("from"), bone("to")};
            // Left out: at the bone itself.
            if (data::HasMember(json, "offset")) shape.offset = data::Vector3(data::Member(json, "offset"), "offset");
            if (data::HasMember(json, "offset_to")) shape.offsetTo = data::Vector3(data::Member(json, "offset_to"), "offset_to");
        } else {
            data::OnlyMembers(json, {"part", "kind", "offset", "offset_to", "radius"}, "a capsule on the entity");
            shape.offset = data::Vector3(data::Member(json, "offset"), "offset");
            shape.offsetTo = data::Vector3(data::Member(json, "offset_to"), "offset_to");
        }
        shape.radius = data::Positive(data::Member(json, "radius"), "radius");
    } else if (kind == "box") {
        data::OnlyMembers(json, {"part", "kind", "offset", "half"}, "a box");
        shape.kind = HitShapeDefinition::Kind::Box;
        shape.offset = data::Vector3(data::Member(json, "offset"), "offset");
        shape.half = data::Vector3(data::Member(json, "half"), "half");
        if (!(shape.half.x > 0 && shape.half.y > 0 && shape.half.z > 0)) throw std::runtime_error("a half extent is not positive");
    } else {
        throw std::runtime_error("unknown kind '" + kind + "'");
    }
    return shape;
}

std::string ReadText(IO::FS::NativeFileSystem& fs, const std::string& path) {
    auto uri = IO::FS::NativeFileUri(path);
    if (!uri) throw std::runtime_error(path + ": " + Base::Describe(uri.error()));
    auto bytes = IO::Helpers::ReadAllBytes(fs, *uri);
    if (!bytes) throw std::runtime_error(path + ": " + Base::Describe(bytes.error()));
    return std::string(reinterpret_cast<const char*>(bytes->data()), bytes->size());
}

// What one of the readers of character.json's members gives; its error thrown.
template <class T>
T Taken(std::optional<T> read, const std::string& error) {
    if (!read) throw std::runtime_error(error);
    return std::move(*read);
}

// character.json's names, each read as an item's is; the members beside them are their own readers'.
struct NameFields final {
    std::optional<sim::ItemLine> own, corpse;
};
NameFields ReadNames(const Json::ObjectView& character) {
    static const auto kFields = data::FieldTable<NameFields, data::NoTables>()
                                    .Line("name", &NameFields::own, {"名前", "Name"},
                                          {.line = "character.{id}.name", .maxBytes = sim::kMaxItemNameBytes, .lineMaxBytes = sim::kMaxLineBytes})
                                    .Line("corpse_name", &NameFields::corpse, {"死体の名前", "Corpse name"},
                                          {.line = "character.{id}.corpse_name", .maxBytes = sim::kMaxItemNameBytes, .lineMaxBytes = sim::kMaxLineBytes})
                                    .Others(&data::AnyOther);
    return kFields.Read(character, {}, "the character");
}

// Whether the file names a model: every one of the members of a model, or none.
bool NamesModel(const Json::ObjectView& character) {
    constexpr std::array<std::string_view, 3> kMembers{"model_asset_id", "animation_profile_asset_id", "bone_masks_asset_id"};
    const auto written = [&character](const std::string_view member) { return data::HasMember(character, member); };
    if (std::none_of(kMembers.begin(), kMembers.end(), written)) return false;
    const auto missing = std::find_if_not(kMembers.begin(), kMembers.end(), written);
    if (missing != kMembers.end()) throw std::runtime_error("a model without its " + std::string(*missing));
    return true;
}

// The part that stands in the way, of a kind whose other members are read. (A box that moved would push who is there: there
// is no rule for it.)
sim::HitPart ReadSolidPart(const Json::ObjectView& character, const CharacterDefinition& kind) {
    const std::string name = data::String(data::Member(character, "solid_part"), "solid_part");
    if (kind.movementAbility) throw std::runtime_error("solid_part with movement: what moves stops nobody");
    if (kind.blocks.empty()) throw std::runtime_error("solid_part with a model: its shapes move with its pose");
    const sim::HitPart part = kind.parts.Named(name);
    if (part == sim::HitPart::None) throw std::runtime_error("solid_part: the character has no part '" + name + "'");
    for (const sim::MeleeAttack& attack : kind.attacks) {
        if (std::any_of(attack.moves.begin(), attack.moves.end(), [&](const sim::PartMove& move) { return move.part == part; })) {
            throw std::runtime_error("solid_part '" + name + "' is moved by the attack '" + attack.name + "'");
        }
    }
    return part;
}

// The id of its model, of a monster whose other members are read. (What moves a part of the blocks, or covers one, has none of
// the model's to move yet.)
std::string ReadMonsterModelName(const Json::ObjectView& character, const CharacterDefinition& kind) {
    std::string name = data::String(data::Member(character, "model"), "model");
    if (kind.blocks.empty()) throw std::runtime_error("model with model_asset_id: a monster's model is of monster_models/");
    if (kind.solidPart != sim::HitPart::None) throw std::runtime_error("model with solid_part: its shapes move with its pose");
    for (const sim::MeleeAttack& attack : kind.attacks) {
        if (!attack.moves.empty()) throw std::runtime_error("model with the attack '" + attack.name + "', which moves a part: its pose moves them");
        if (attack.exposes) throw std::runtime_error("model with the attack '" + attack.name + "', which exposes a part: only blocks cover one");
    }
    return name;
}

HealthBar ReadHealthBar(const Json::ObjectView& character) {
    const std::string bar = data::String(data::Member(character, "health_bar"), "health_bar");
    if (bar != "overhead" && bar != "screen") throw std::runtime_error("health_bar '" + bar + "' is neither overhead nor screen");
    return bar == "screen" ? HealthBar::Screen : HealthBar::Overhead;
}

// By the model's id. Without its clips (MonsterModels) whole is nullptr, and body when that was not read either.
struct LoadedModel final {
    std::shared_ptr<const Model::ModelData> body;
    std::shared_ptr<const MonsterModel> whole;
};
using LoadedModels = std::map<std::string, LoadedModel>;

// The content's own files. What is wrong with its catalog is said without the path, which the refusal has.
ModelFiles ReadContentFiles(const std::string& root, data::FileRefusal& refusal) {
    refusal.path = "asset_catalog.json";
    try {
        return ModelFiles(root);
    } catch (const std::runtime_error& failure) {
        const std::string its = root + "/" + refusal.path + ": ";
        const std::string_view why = failure.what();
        throw std::runtime_error(std::string(why.starts_with(its) ? why.substr(its.size()) : why));
    }
}

LoadedModels LoadModels(const std::string& root, const MonsterModels& models, data::FileRefusal& refusal) {
    LoadedModels loaded;
    if (models.files.empty()) return loaded;
    ModelFiles content = ReadContentFiles(root, refusal);
    const auto* const whole = std::get_if<MonsterModels::Whole>(&models.privates);
    std::optional<ModelFiles> withPack;
    if (whole && whole->pack) withPack.emplace(root, whole->pack);
    for (const MonsterModelFile& file : models.files) {
        refusal.path = file.path;
        const auto [place, added] = loaded.emplace(file.id, LoadedModel{});
        if (!added) throw data::FieldRefused("id", "another monster model has the id '" + file.id + "'");
        const bool isPrivate = file.isPrivate.value_or(false);
        if (isPrivate && std::holds_alternative<MonsterModels::Skipped>(models.privates)) continue;
        data::Refusal wrong;
        if (isPrivate && !whole) {
            place->second.body = LoadMonsterBody(content, file, wrong);
            if (!place->second.body) throw data::FieldRefused(wrong.member, wrong.detail);
            continue;
        }
        // One that does not say it is private is not to be right by the pack: a build without it would not have its clips.
        auto model = LoadMonsterModel(isPrivate && withPack ? *withPack : content, file, wrong);
        if (!model) throw data::FieldRefused(wrong.member, wrong.detail);
        place->second.whole = std::make_shared<const MonsterModel>(std::move(*model));
        place->second.body = place->second.whole->body;
    }
    return loaded;
}

// An attack of a model that none of the kinds with it has is misspelt. One no kind has yet has nothing to be held against.
void CheckAttackNames(const MonsterModels& models, const std::vector<CharacterDefinition>& kinds, data::FileRefusal& refusal) {
    for (const MonsterModelFile& file : models.files) {
        const auto has = [&file](const CharacterDefinition& kind) { return kind.model == file.id; };
        if (!file.attacks || std::ranges::none_of(kinds, has)) continue;
        for (std::size_t i = 0; i < file.attacks->size(); ++i) {
            const std::string& name = (*file.attacks)[i].attack;
            const auto strikes = [&](const CharacterDefinition& kind) {
                return has(kind) && std::ranges::find(kind.attacks, name, &sim::MeleeAttack::name) != kind.attacks.end();
            };
            if (std::ranges::any_of(kinds, strikes)) continue;
            refusal.path = file.path;
            const std::string at = "attacks[" + std::to_string(i) + "]";
            throw data::FieldRefused(at + ".attack", at + ": no character with this model has the attack '" + name + "'");
        }
    }
}

// The kind on its model: its attacks' clips, and what it is struck on.
MonsterRig RigOf(const CharacterDefinition& kind, std::shared_ptr<const MonsterModel> model, std::optional<std::vector<HitShapeDefinition>> shapes) {
    MonsterRig rig;
    for (const sim::MeleeAttack& attack : kind.attacks) {
        const auto found = std::ranges::find(model->attacks, attack.name, &MonsterModel::Attack::name);
        rig.attacks.push_back(found == model->attacks.end() ? std::nullopt : std::optional(static_cast<std::size_t>(found - model->attacks.begin())));
    }
    rig.enclosing = shapes ? EnclosingCapsule(*model, *shapes) : EnclosingCapsule(kind.hitShapes);
    rig.shapes = shapes ? std::move(*shapes) : kind.hitShapes;
    rig.model = std::move(model);
    return rig;
}

CharacterDefinition LoadCharacter(IO::FS::NativeFileSystem& fs, const std::string& root, const std::string& name, const bool player,
                                  const std::vector<sim::WeaponDefinition>& weapons, const LoadedModels& models, data::FileRefusal& refusal) {
    const std::string dir = root + "/characters/" + name + "/";
    std::string error;
    const std::string text = ReadText(fs, dir + "character.json");
    data::Refusal wrong;
    auto kind = ParseCharacter(text, player, wrong);
    if (!kind) throw data::FieldRefused(wrong.member, "character.json: " + wrong.detail, wrong.message);
    kind->name = name;
    const bool model = kind->blocks.empty();
    if (model) {
        auto rig = LoadCharacterRig(root, *kind, text, weapons, refusal);
        if (!rig) throw data::FieldRefused(refusal.what.member, refusal.what.detail);
        kind->rig = std::make_shared<const CharacterRig>(std::move(*rig));
    }
    LoadedModel monster;
    if (kind->model) {
        const auto found = models.find(*kind->model);
        if (found == models.end()) {
            throw data::FieldRefused("model", "character.json: model '" + *kind->model + "' is not in monster_models/monster_models.json");
        }
        monster = found->second;
    }
    const auto node = [&](const std::string_view bone) -> std::optional<std::uint32_t> {
        if (kind->rig) return kind->rig->body->FindNode(bone);
        // Without the model there is none to look in: its shapes are read, and not used.
        return monster.body ? monster.body->FindNode(bone) : std::optional<std::uint32_t>(0U);
    };
    auto hits = ParseHitShapes(ReadText(fs, dir + "hitbox.json"), kind->parts, node, error);
    if (!hits) throw std::runtime_error("hitbox.json: " + error);
    const auto box = [](const HitShapeDefinition& shape) { return shape.kind == HitShapeDefinition::Kind::Box; };
    if (!model && !std::all_of(hits->shapes.begin(), hits->shapes.end(), box)) {
        throw std::runtime_error("hitbox.json: a shape that is not a box, of a character without a model (it is drawn as boxes)");
    }
    kind->hitShapes = std::move(hits->shapes);
    kind->labelShape = hits->label;
    if (kind->solidPart != sim::HitPart::None &&
        std::count_if(kind->hitShapes.begin(), kind->hitShapes.end(), [&](const auto& shape) { return shape.part == kind->solidPart; }) != 1) {
        throw std::runtime_error("hitbox.json: the solid_part of character.json has more than one shape");
    }
    if (model && hits->modelShapes) throw std::runtime_error("hitbox.json: model_shapes of the players' character: its shapes are its model's");
    if (!model) kind->enclosing = EnclosingCapsule(kind->hitShapes);
    if (monster.whole) kind->monster = std::make_shared<const MonsterRig>(RigOf(*kind, std::move(monster.whole), std::move(hits->modelShapes)));
    return std::move(*kind);
}

} // namespace

UprightCapsule EnclosingCapsule(const std::vector<HitShapeDefinition>& boxes) {
    // More than a placed shape, or a ray some hundred metres long, is off by.
    constexpr float kSlack = 0.02F;
    GYO_ASSERT(!boxes.empty() && "a kind has a shape of each of its parts, one at least");
    UprightCapsule around{boxes.front().offset.y, boxes.front().offset.y, 0.0F};
    for (const HitShapeDefinition& box : boxes) {
        GYO_ASSERT(box.kind == HitShapeDefinition::Kind::Box && !box.bones);
        around.bottom = std::min(around.bottom, box.offset.y - box.half.y);
        around.top = std::max(around.top, box.offset.y + box.half.y);
        // Its corner the farthest from the axis.
        around.radius = std::max(around.radius, std::hypot(std::abs(box.offset.x) + box.half.x, std::abs(box.offset.z) + box.half.z));
    }
    around.radius += kSlack;
    return around;
}

std::optional<HitShapes> ParseHitShapes(const std::string_view text, const sim::BodyParts& parts,
                                        const std::function<std::optional<std::uint32_t>(std::string_view)>& node, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the hit shapes");
        data::OnlyMembers(json, {"version", "character_asset_id", "shapes", "model_shapes", "label_part"}, "the file");
        if (data::Integer(data::Member(json, "version"), "version") != 4) throw std::runtime_error("unsupported version");
        // The first shape of a part.
        const auto first = [](const std::vector<HitShapeDefinition>& shapes, const sim::HitPart part) -> std::optional<std::size_t> {
            const auto found = std::ranges::find(shapes, part, &HitShapeDefinition::part);
            return found == shapes.end() ? std::nullopt : std::optional(static_cast<std::size_t>(found - shapes.begin()));
        };
        const auto read = [&](const std::string& member) {
            const auto list = data::Member(json, member).AsArray();
            if (!list) throw std::runtime_error(member + " is not an array");
            std::vector<HitShapeDefinition> shapes;
            for (const auto item : list.value()) shapes.push_back(ReadHitShape(item, parts, node));
            for (const sim::BodyPart& part : parts.list) {
                if (!first(shapes, parts.Named(part.name))) throw std::runtime_error((member == "shapes" ? "" : member + ": ") + "no shape is of the part '" + part.name + "'");
            }
            return shapes;
        };
        HitShapes hits;
        hits.shapes = read("shapes");
        if (data::HasMember(json, "model_shapes")) {
            hits.modelShapes = read("model_shapes");
            if (std::ranges::find(*hits.modelShapes, HitShapeDefinition::Kind::Box, &HitShapeDefinition::kind) != hits.modelShapes->end()) {
                throw std::runtime_error("model_shapes has a box: a ball or a capsule goes with a bone");
            }
        }
        if (data::HasMember(json, "label_part")) {
            const std::string label = data::String(data::Member(json, "label_part"), "label_part");
            hits.label = first(hits.shapes, parts.Named(label));
            if (!hits.label) throw std::runtime_error("the character has no part '" + label + "' for its label");
        }
        return hits;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<CharacterDefinition> ParseCharacter(const std::string_view text, const bool player, data::Refusal& refusal) {
    return data::ReadOrRefuse(refusal, [&] {
        std::string error;
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the character");
        if (data::Integer(data::Member(json, "version"), "version") != 21) throw std::runtime_error("unsupported version");
        // A member left out has a meaning (it does not move, does not crouch, has no slots): a misspelt one is refused.
        data::OnlyMembers(json, {"version", "model", "model_asset_id", "animation_profile_asset_id", "bone_masks_asset_id", "body", "movement",
                                 "default_weapon", "equipment_slots", "health", "blocks", "remains_seconds", "corpse_slots", "corpse_name", "attacks",
                                 "solid_part", "health_bar", "name", "moods", "sounds"}, "the character");
        CharacterDefinition kind;
        kind.bodySize = Taken(sim::ParseBodySize(text, error), error);
        if (player || data::HasMember(json, "movement")) kind.movementAbility = Taken(sim::ParseMovementAbility(text, player, error), error);
        sim::CharacterHealth health = Taken(sim::ParseHealth(text, error), error);
        kind.stats = health.stats;
        kind.parts = std::move(health.parts);
        if (player || data::HasMember(json, "equipment_slots")) {
            kind.equipmentSlots = sim::ReadEquipmentSlots(data::Member(json, "equipment_slots"), "equipment_slots");
        }
        if (player || data::HasMember(json, "default_weapon")) {
            kind.defaultWeapon = data::ContentPath(data::Member(json, "default_weapon"), "default_weapon");
        }
        if (data::HasMember(json, "attacks")) {
            if (player) throw std::runtime_error("attacks of the players' character: it fights with what is in its hand");
            kind.attacks = Taken(sim::ParseAttacks(text, kind.parts, error), error);
        }
        if (player && data::HasMember(json, "moods")) throw std::runtime_error("moods of the players' character: they are a monster's brain's");
        kind.moods = Taken(sim::ParseMoods(text, error), error);
        if (NamesModel(json)) {
            if (data::HasMember(json, "blocks")) throw std::runtime_error("blocks with a model: its shapes are not drawn");
        } else {
            if (player) throw std::runtime_error("the players' character without a model");
            kind.blocks = Taken(sim::ParseBlockColors(text, kind.parts, error), error);
        }
        if (player) {
            if (data::HasMember(json, "remains_seconds")) throw std::runtime_error("remains_seconds of the players' character: its dead respawn");
        } else {
            kind.remainsSeconds = data::Finite(data::Member(json, "remains_seconds"), "remains_seconds");
            if (!(*kind.remainsSeconds >= kLeastRemainsSeconds)) throw std::runtime_error("remains_seconds is under 0.5");
        }
        if (data::HasMember(json, "corpse_slots")) {
            if (player || !kind.equipmentSlots.empty()) throw std::runtime_error("corpse_slots with equipment_slots: those are its corpse's");
            kind.corpseSlots = data::Unsigned32(data::Member(json, "corpse_slots"), "corpse_slots");
            if (kind.corpseSlots < 1 || kind.corpseSlots > sim::kMaxNumberedSlots) {
                throw std::runtime_error("corpse_slots is not 1 to " + std::to_string(sim::kMaxNumberedSlots));
            }
        }
        NameFields names = ReadNames(json);
        kind.shownName = std::move(names.own);
        kind.corpseName = std::move(names.corpse);
        // A corpse that can be searched is searched under its name.
        if (!kind.corpseName && (kind.corpseSlots != 0 || !kind.equipmentSlots.empty())) {
            throw data::FieldRefused("corpse_name", "missing member corpse_name");
        }
        if (data::HasMember(json, "solid_part")) kind.solidPart = ReadSolidPart(json, kind);
        if (data::HasMember(json, "model")) {
            if (player) throw std::runtime_error("model of the players' character: its model is its model_asset_id");
            kind.model = ReadMonsterModelName(json, kind);
        }
        if (data::HasMember(json, "health_bar")) {
            if (player) throw std::runtime_error("health_bar of the players' character: it is a monster's");
            kind.healthBar = ReadHealthBar(json);
        }
        // A bar on the screen says whose it is.
        if (kind.healthBar == HealthBar::Screen && !kind.shownName) throw data::FieldRefused("name", "missing member name");
        // What it sounds like is the picture's alone (present::ParseMonsterCues reads it).
        if (player && data::HasMember(json, "sounds")) throw std::runtime_error("sounds of the players' character: they are a monster's");
        return kind;
    });
}

std::optional<CharacterDefinition> ParseCharacter(const std::string_view text, const bool player, std::string& error) {
    data::Refusal refusal;
    auto kind = ParseCharacter(text, player, refusal);
    error = std::move(refusal.detail);
    return kind;
}

std::optional<data::Refusal> AddLines(sim::LineTexts& lines, const CharacterDefinition& kind) {
    if (kind.shownName) {
        if (auto wrong = lines.Add(kind.shownName->line, kind.shownName->text, "name")) return wrong;
    }
    return kind.corpseName ? lines.Add(kind.corpseName->line, kind.corpseName->text, "corpse_name") : std::nullopt;
}

const HitShapeDefinition* SolidShape(const CharacterDefinition& kind) noexcept {
    if (kind.solidPart == sim::HitPart::None) return nullptr;
    const auto found = std::find_if(kind.hitShapes.begin(), kind.hitShapes.end(), [&](const HitShapeDefinition& shape) { return shape.part == kind.solidPart; });
    return found == kind.hitShapes.end() ? nullptr : &*found;
}

const CharacterDefinition& CharacterTable::Of(const std::size_t kind) const {
    static const CharacterDefinition kNone;
    return kind < kinds.size() ? kinds[kind] : kNone;
}

std::optional<CharacterTable> LoadCharacters(const std::string& root, const std::vector<sim::WeaponDefinition>& weapons,
                                             const MonsterModels& models, data::FileRefusal& refusal) {
    return data::ReadOrRefuse(refusal.what, [&] {
        std::string error;
        IO::FS::NativeFileSystem fs;
        const LoadedModels loaded = LoadModels(root, models, refusal);
        refusal.path = "characters/characters.json";
        const sim::CharacterList list = Taken(sim::ParseCharacterList(ReadText(fs, root + "/characters/characters.json"), error), error);
        CharacterTable table;
        table.player = list.player;
        for (std::size_t i = 0; i < list.names.size(); ++i) {
            refusal.path = "characters/" + list.names[i];
            table.kinds.push_back(LoadCharacter(fs, root, list.names[i], i == list.player, weapons, loaded, refusal));
        }
        CheckAttackNames(models, table.kinds, refusal);
        return table;
    });
}

std::optional<CharacterTable> LoadCharacters(const std::string& root, const std::vector<sim::WeaponDefinition>& weapons, std::string& error,
                                             const MonsterModels& models) {
    data::FileRefusal refusal;
    auto table = LoadCharacters(root, weapons, models, refusal);
    error = table ? std::string() : root + "/" + refusal.path + ": " + refusal.what.detail;
    return table;
}

} // namespace object_fps_pvp::character
