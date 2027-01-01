#include "object_fps_pvp/character/CharacterDefinition.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/sim/CharacterList.hpp"

#include "data/FieldTable.hpp"
#include "data/JsonFields.hpp"
#include "sim/CharacterFile.hpp"

#include "engine/base/Assert.hpp"
#include "engine/base/Result.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/io/helpers/ReadAllBytes.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <set>
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::character {

namespace Base = GYO::Engine::Base;
namespace IO = GYO::Engine::IO;
namespace Json = GYO::Engine::Json;

namespace {

// The parts of a character and its hit shapes are not of one another: which of its members to look at.
class PartsDiffer final : public std::runtime_error {
public:
    PartsDiffer(std::string member, const std::string& detail) : std::runtime_error(detail), member_(std::move(member)) {}
    [[nodiscard]] const std::string& Member() const noexcept { return member_; }

private:
    std::string member_;
};

std::string NameOfPart(const std::size_t index) { return "health.parts[" + std::to_string(index) + "].name"; }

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
    shape.part = parts.Named(part); // whether there is one of this name: CheckParts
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

[[noreturn]] void Refuse(const std::string& member, const std::string& detail, data::Words words) {
    throw data::FieldRefused(member, detail, std::move(words));
}

// Whether the file names a model: every one of the members of a model, or none.
bool NamesModel(const sim::CharacterFile& file) {
    const std::array<std::pair<const char*, bool>, 3> members{{{"model_asset_id", file.model.has_value()},
                                                               {"animation_profile_asset_id", file.animationProfile.has_value()},
                                                               {"bone_masks_asset_id", file.boneMasks.has_value()}}};
    const auto written = [](const auto& member) { return member.second; };
    if (std::none_of(members.begin(), members.end(), written)) return false;
    const auto missing = std::find_if_not(members.begin(), members.end(), written);
    if (missing != members.end()) {
        Refuse(missing->first, "a model without its " + std::string(missing->first),
               {"モデルの三つの設定は、全部書くか、全部書かないかです", "The three settings of a model go together: all of them, or none"});
    }
    return true;
}

// What the players' character must say, and what is only another's.
void CheckPlayers(const sim::CharacterFile& file, const bool model) {
    const auto must = [](const char* member, const bool written) {
        if (!written) Refuse(member, "missing member " + std::string(member), {"プレイヤーのキャラクターには必要です", "The players' character needs it"});
    };
    const auto others = [](const char* member, const bool written, const std::string& why = {}) {
        if (written) {
            Refuse(member, std::string(member) + " of the players' character" + why,
                   {"プレイヤーのキャラクターには使えません", "The players' character cannot have it"});
        }
    };
    must("movement", file.movement.has_value());
    // How a step feels with the view and the prediction on it is not tried; it turns with the view, at once.
    others("movement.step_height", file.movement->stepHeight.has_value());
    others("movement.turn_degrees_per_second", file.movement->turnDegreesPerSecond.has_value());
    must("equipment_slots", file.equipmentSlots.has_value());
    must("default_weapon", file.defaultWeapon.has_value());
    others("attacks", file.attacks.has_value(), ": it fights with what is in its hand");
    others("moods", file.moods.has_value(), ": they are a monster's brain's");
    others("sounds", file.sounds.has_value(), ": they are a monster's");
    others("remains_seconds", file.remainsSeconds.has_value(), ": its dead respawn");
    others("health_bar", file.healthOnScreen.has_value(), ": it is a monster's");
    if (!model) {
        Refuse("model_asset_id", "the players' character without a model",
               {"プレイヤーのキャラクターには、モデルが必要です", "The players' character needs a model"});
    }
}
void CheckAnothers(const sim::CharacterFile& file) {
    if (file.movement && !file.movement->turnDegreesPerSecond) {
        Refuse("movement.turn_degrees_per_second", "missing member turn_degrees_per_second in movement",
               {"動くモンスターには必要です", "A monster that moves needs it"});
    }
    if (!file.remainsSeconds) Refuse("remains_seconds", "missing member remains_seconds", {"モンスターには必要です", "A monster needs it"});
}

// The color of each part, of a kind without a model; with one there is none, for its shapes are not drawn.
std::vector<Math::Vec3> ColorsOf(const std::vector<sim::PartFields>& parts, const bool model) {
    std::vector<Math::Vec3> colors;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        const std::string at = "health.parts[" + std::to_string(i) + "].color";
        if (model && parts[i].color) {
            Refuse(at, at + " with a model: its shapes are not drawn", {"モデルのあるキャラクターでは使えません", "Not for a character with a model"});
        }
        if (!model && !parts[i].color) {
            Refuse(at, "missing member color in health.parts[" + std::to_string(i) + "], of a character without a model",
                   {"モデルのないキャラクターは箱で描くので、色が必要です", "A character without a model is drawn as boxes, which need a color"});
        }
        if (!model) colors.push_back(*parts[i].color);
    }
    return colors;
}

// The part that stands in the way, of a kind whose other members are read. (A box that moved would push who is there: there
// is no rule for it.)
sim::HitPart SolidPartOf(const std::string& name, const CharacterDefinition& kind) {
    const auto refuse = [](const std::string& detail, data::Words words) { Refuse("solid_part", detail, std::move(words)); };
    if (kind.movementAbility) {
        refuse("solid_part with movement: what moves stops nobody", {"移動するキャラクターでは使えません", "Not for a character that moves"});
    }
    if (kind.blocks.empty()) {
        refuse("solid_part with a model: its shapes move with its pose", {"モデルのあるキャラクターでは使えません", "Not for a character with a model"});
    }
    const sim::HitPart part = kind.parts.Named(name);
    if (part == sim::HitPart::None) {
        refuse("solid_part: the character has no part '" + name + "'", {"この名前の部位はありません", "It has no part of this name"});
    }
    for (const sim::MeleeAttack& attack : kind.attacks) {
        if (std::any_of(attack.moves.begin(), attack.moves.end(), [&](const sim::PartMove& move) { return move.part == part; })) {
            refuse("solid_part '" + name + "' is moved by the attack '" + attack.name + "'",
                   {"攻撃「" + attack.name + "」で動く部位です。動かない部位を選んでください", "The attack '" + attack.name + "' moves this part: take one that stays"});
        }
    }
    return part;
}

CharacterDefinition DefinitionOf(const sim::CharacterFile& file, const bool player) {
    const bool model = NamesModel(file);
    if (player) {
        CheckPlayers(file, model);
    } else {
        CheckAnothers(file);
    }
    CharacterDefinition kind;
    kind.name = file.id;
    kind.bodySize = sim::BodyOf(file.body);
    if (file.movement) kind.movementAbility = sim::AbilityOf(*file.movement);
    kind.stats.maximumHp = file.health.maximumHp;
    kind.parts = sim::PartsOf(file.health.parts);
    kind.blocks = ColorsOf(file.health.parts, model);
    kind.equipmentSlots = file.equipmentSlots.value_or(std::vector<sim::EquipmentSlot>{});
    kind.defaultWeapon = file.defaultWeapon.value_or(std::string());
    if (file.attacks) kind.attacks = sim::MeleeAttacksOf(*file.attacks, kind.parts);
    if (file.moods) {
        for (const sim::MoodFields& mood : *file.moods) kind.moods.push_back(mood.name);
    }
    kind.remainsSeconds = file.remainsSeconds;
    if (file.corpseSlots && (player || !kind.equipmentSlots.empty())) {
        Refuse("corpse_slots", "corpse_slots with equipment_slots: those are its corpse's",
               {"「身につける枠」があるキャラクターでは使えません。死体の枠も、それになります", "Not with equipment slots: its corpse has those"});
    }
    kind.corpseSlots = file.corpseSlots.value_or(0);
    kind.shownName = file.name;
    kind.corpseName = file.corpseName;
    // A corpse that can be searched is searched under its name.
    if (!kind.corpseName && (kind.corpseSlots != 0 || !kind.equipmentSlots.empty())) {
        Refuse("corpse_name", "missing member corpse_name", {"死体を調べられるキャラクターには必要です", "A character whose corpse can be searched needs it"});
    }
    if (file.solidPart) kind.solidPart = SolidPartOf(*file.solidPart, kind);
    kind.healthBar = file.healthOnScreen.value_or(false) ? HealthBar::Screen : HealthBar::Overhead;
    // A bar on the screen says whose it is.
    if (kind.healthBar == HealthBar::Screen && !kind.shownName) {
        Refuse("name", "missing member name", {"体力を画面の上に出すキャラクターには必要です", "A character whose health shows on the screen needs it"});
    }
    return kind;
}

// Where a file is in characters/, up to and with the last slash; and its own name.
std::pair<std::string, std::string> SplitPath(const std::string& file) {
    const std::size_t slash = file.rfind('/');
    return slash == std::string::npos ? std::pair{std::string(), file} : std::pair{file.substr(0, slash + 1), file.substr(slash + 1)};
}

// A file of the list, read as far as the table goes: which of them is the players' is known once all are.
struct ListedCharacter final {
    std::string path;
    std::string text;
    sim::CharacterFile file;
};
std::string TextOf(const FileText& text, const std::string& path) {
    std::string why;
    auto read = text(path, why);
    if (!read) throw std::runtime_error(why);
    return std::move(*read);
}

Json::ArrayView ShapesIn(const Json::ObjectView& json) {
    data::OnlyMembers(json, {"version", "character_asset_id", "shapes", "label_part"}, "the file");
    if (data::Integer(data::Member(json, "version"), "version") != 3) throw std::runtime_error("unsupported version");
    const auto list = data::Member(json, "shapes").AsArray();
    if (!list) throw std::runtime_error("shapes is not an array");
    return list.value();
}

// Every shape is of a part, and every part has a shape.
void CheckParts(const Json::ArrayView& shapes, const sim::BodyParts& parts) {
    std::set<std::string, std::less<>> named;
    std::optional<std::string> nobodys;
    for (const auto item : shapes) {
        std::string part = data::String(data::Member(data::AsObject(item, "a hit shape"), "part"), "part");
        if (!nobodys && parts.Named(part) == sim::HitPart::None) nobodys = part;
        named.insert(std::move(part));
    }
    const auto bare = std::ranges::find_if(parts.list, [&](const sim::BodyPart& part) { return !named.contains(part.name); });
    const bool isBare = bare != parts.list.end();
    const std::string at = isBare ? NameOfPart(static_cast<std::size_t>(bare - parts.list.begin())) : "health.parts";
    if (nobodys) throw PartsDiffer(at, "the character has no part '" + *nobodys + "'");
    if (isBare) throw PartsDiffer(at, "no shape is of the part '" + bare->name + "'");
}

HitShapes ReadHitShapes(const std::string_view text, const sim::BodyParts& parts,
                        const std::function<std::optional<std::uint32_t>(std::string_view)>& node) {
    const auto document = data::ParseDocument(text);
    const auto json = data::AsObject(document.Root(), "the hit shapes");
    const Json::ArrayView list = ShapesIn(json);
    HitShapes hits;
    for (const auto item : list) hits.shapes.push_back(ReadHitShape(item, parts, node));
    CheckParts(list, parts); // after what is wrong with a shape itself
    // The first shape of a part.
    const auto first = [&hits](const sim::HitPart part) -> std::optional<std::size_t> {
        for (std::size_t i = 0; i < hits.shapes.size(); ++i) {
            if (hits.shapes[i].part == part) return i;
        }
        return std::nullopt;
    };
    if (data::HasMember(json, "label_part")) {
        const std::string label = data::String(data::Member(json, "label_part"), "label_part");
        hits.label = first(parts.Named(label));
        if (!hits.label) throw std::runtime_error("the character has no part '" + label + "' for its label");
    }
    return hits;
}

// What is wrong is the character's file's to mend where its parts and its hit shapes do not go together: the shapes have no
// page of their own yet.
[[noreturn]] void RefuseHitShapes(const ListedCharacter& listed, const std::string& member, const std::string& detail, data::Words words,
                                  data::FileRefusal& refusal) {
    refusal.path = "characters/" + listed.path;
    Refuse(member, SplitPath(listed.file.hitbox).second + ": " + detail, std::move(words));
}

// The text of the hit shapes, which are of the parts of this kind.
std::string HitShapesOf(const ListedCharacter& listed, const FileText& text, const sim::BodyParts& parts, data::FileRefusal& refusal) {
    refusal.path = "characters/" + listed.file.hitbox;
    std::string its = TextOf(text, refusal.path);
    const auto document = data::ParseDocument(its);
    try {
        CheckParts(ShapesIn(data::AsObject(document.Root(), "the hit shapes")), parts);
    } catch (const PartsDiffer& differ) {
        RefuseHitShapes(listed, differ.Member(), differ.what(),
                        {"部位の追加・削除・名前の変更には、当たり判定の変更も必要です。まだここではできません",
                         "To add, remove or rename a part its hit shapes must change too, which is not done here yet"},
                        refusal);
    }
    return its;
}

// The shapes of a kind whose other members are read.
void TakeHitShapes(const ListedCharacter& listed, const std::string_view text, CharacterDefinition& kind, data::FileRefusal& refusal) {
    const auto refuse = [&](const std::string& member, const std::string& detail, data::Words words) {
        RefuseHitShapes(listed, member, detail, std::move(words), refusal);
    };
    const auto node = [&kind](const std::string_view bone) -> std::optional<std::uint32_t> {
        if (!kind.rig) return std::nullopt;
        return kind.rig->body->FindNode(bone);
    };
    refusal.path = "characters/" + listed.file.hitbox;
    HitShapes hits = ReadHitShapes(text, kind.parts, node);
    if (!kind.rig) {
        for (const HitShapeDefinition& shape : hits.shapes) {
            if (shape.kind == HitShapeDefinition::Kind::Box) continue;
            refuse(NameOfPart(sim::IndexOf(shape.part)), "a shape that is not a box, of a character without a model (it is drawn as boxes)",
                   {"モデルのないキャラクターの当たり判定は、箱だけです。まだここでは変えられません",
                    "The hit shapes of a character without a model are boxes only; they are not changed here yet"});
        }
    }
    kind.hitShapes = std::move(hits.shapes);
    kind.labelShape = hits.label;
    const auto solid = [&kind](const HitShapeDefinition& shape) { return shape.part == kind.solidPart; };
    if (kind.solidPart != sim::HitPart::None && std::ranges::count_if(kind.hitShapes, solid) != 1) {
        refuse("solid_part", "the solid_part of character.json has more than one shape",
               {"当たり判定が一つだけの部位を選んでください", "Take a part of one hit shape"});
    }
}

CharacterDefinition LoadCharacter(const std::string& root, const ListedCharacter& listed, const bool player,
                                  const std::vector<sim::WeaponDefinition>& weapons, const FileText& text, data::FileRefusal& refusal) {
    refusal.path = "characters/" + listed.path;
    CharacterDefinition kind = DefinitionOf(listed.file, player);
    kind.file = listed.path;
    const bool model = kind.blocks.empty();
    // Before the model's files: they name parts too, and do not say which.
    const std::string shapes = HitShapesOf(listed, text, kind.parts, refusal);
    if (model) {
        refusal.path = "characters/" + listed.path;
        auto rig = LoadCharacterRig(root, kind, listed.text, weapons, refusal);
        if (!rig && refusal.what.member.empty()) {
            // Of the model or of a file beside it, which have no page; a weapon's says its member.
            Refuse("model_asset_id", refusal.what.detail,
                   {"モデルか、一緒に使うファイルが読めないか、このキャラクターと合いません。コピーで増やしたキャラクターには、そのファイルがありません",
                    "The model or a file that goes with it does not read, or does not suit this character. One made as a copy has no such files"});
        }
        if (!rig) throw data::FieldRefused(refusal.what.member, refusal.what.detail, refusal.what.message);
        kind.rig = std::make_shared<const CharacterRig>(std::move(*rig));
    }
    TakeHitShapes(listed, shapes, kind, refusal);
    if (!model) kind.enclosing = EnclosingCapsule(kind.hitShapes);
    return kind;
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
        return ReadHitShapes(text, parts, node);
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::string FolderOf(const CharacterDefinition& kind) { return "characters/" + SplitPath(kind.file).first; }

std::optional<CharacterDefinition> ParseCharacter(const std::string_view text, const bool player, data::Refusal& refusal) {
    return data::ReadOrRefuse(refusal, [&] { return DefinitionOf(sim::ReadCharacterFile(text), player); });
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

std::optional<CharacterTable> LoadCharacters(const std::string& root, const std::vector<sim::WeaponDefinition>& weapons, const FileText& text,
                                             data::FileRefusal& refusal) {
    const std::string index = "characters/characters.json";
    refusal.path = index;
    return data::ReadOrRefuse(refusal.what, [&] {
        std::string error;
        const auto list = sim::ParseCharacterList(TextOf(text, index), error);
        if (!list) throw std::runtime_error(error);
        std::vector<ListedCharacter> read;
        for (const std::string& path : list->files) {
            refusal.path = "characters/" + path;
            std::string its = TextOf(text, refusal.path);
            sim::CharacterFile file = sim::ReadCharacterFile(its);
            const auto same = [&file](const ListedCharacter& before) { return before.file.id == file.id; };
            if (std::any_of(read.begin(), read.end(), same)) {
                Refuse("id", "another character is '" + file.id + "'", {"同じIDのキャラクターがいます", "Another character has this id"});
            }
            read.push_back({path, std::move(its), std::move(file)});
        }
        const auto played = std::find_if(read.begin(), read.end(), [&list](const ListedCharacter& one) { return one.file.id == list->player; });
        if (played == read.end()) {
            refusal.path = index;
            Refuse("player", "player names '" + list->player + "', none of the characters",
                   {"プレイヤーのキャラクター「" + list->player + "」がいません", "The players' character '" + list->player + "' is not there"});
        }
        CharacterTable table;
        table.player = static_cast<std::uint8_t>(played - read.begin());
        for (std::size_t i = 0; i < read.size(); ++i) {
            table.kinds.push_back(LoadCharacter(root, read[i], i == table.player, weapons, text, refusal));
        }
        return table;
    });
}

std::optional<CharacterTable> LoadCharacters(const std::string& root, const std::vector<sim::WeaponDefinition>& weapons, std::string& error) {
    IO::FS::NativeFileSystem fs;
    const auto text = [&](const std::string& path, std::string& why) -> std::optional<std::string> {
        const auto uri = IO::FS::NativeFileUri(root + "/" + path);
        if (!uri) {
            why = Base::Describe(uri.error());
            return std::nullopt;
        }
        const auto bytes = IO::Helpers::ReadAllBytes(fs, *uri);
        if (!bytes) {
            why = Base::Describe(bytes.error());
            return std::nullopt;
        }
        return std::string(reinterpret_cast<const char*>(bytes->data()), bytes->size());
    };
    data::FileRefusal refusal;
    auto table = LoadCharacters(root, weapons, text, refusal);
    error = table ? std::string() : root + "/" + refusal.path + ": " + refusal.what.detail;
    return table;
}

} // namespace object_fps_pvp::character
