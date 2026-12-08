#include "object_fps_pvp/character/CharacterRig.hpp"

#include "data/JsonFields.hpp"
#include "sim/EquipmentSlotsJson.hpp"

#include "engine/asset/LoadContext.hpp"
#include "engine/base/Assert.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/io/helpers/ReadAllBytes.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/animation_model/BoneMasks.hpp"
#include "engine/model/Animation.hpp"
#include "engine/model/FbxLoader.hpp"
#include "engine/model/Retarget.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <stdexcept>
#include <string_view>

namespace object_fps_pvp::character {

namespace A = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace IO = GYO::Engine::IO;

namespace {

constexpr std::array<std::string_view, kClipCount> kClipNames{
    "idle", "walk", "jog", "shoot", "reload", "jump_start", "jump_loop", "jump_land", "death",
    "aim_up", "aim_neutral", "aim_down", "hit", "hit_head", "crouch_idle", "crouch_move", "lowered"};

// The roles a weapon's table may give: what the hands do. The gait, the jumps, the crouch and the death stay the
// character's (the gait's clips set the cycle distances every player's Locomotion carries; the death owns the body).
constexpr std::array kWeaponRoles{Clip::Idle, Clip::AimUp, Clip::AimNeutral, Clip::AimDown, Clip::Lowered,
                                  Clip::Shoot, Clip::Reload, Clip::Hit, Clip::HitHead};

std::size_t At(const Clip role) { return static_cast<std::size_t>(role); }

std::optional<Clip> RoleNamed(const std::string_view name) {
    for (std::size_t i = 0; i < kClipCount; ++i) {
        if (kClipNames[i] == name) return static_cast<Clip>(i);
    }
    return std::nullopt;
}

std::vector<std::byte> ReadBytes(IO::FS::NativeFileSystem& fs, const std::string& path) {
    auto uri = IO::FS::NativeFileUri(path);
    if (!uri) throw std::runtime_error(path + ": " + Base::Describe(uri.error()));
    auto bytes = IO::Helpers::ReadAllBytes(fs, *uri);
    if (!bytes) throw std::runtime_error(path + ": " + Base::Describe(bytes.error()));
    return std::move(*bytes);
}

std::string ReadText(IO::FS::NativeFileSystem& fs, const std::string& path) {
    const std::vector<std::byte> bytes = ReadBytes(fs, path);
    return std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

// One catalog entry the character names: its path under the content root and its settings (asset_catalog.json, the
// game's Data Contract with the asset Module).
struct CatalogEntry final {
    std::string path;
    bool meshes = true;
};

std::map<std::string, CatalogEntry> ReadCatalog(IO::FS::NativeFileSystem& fs, const std::string& root) {
    const std::string text = ReadText(fs, root + "/asset_catalog.json");
    const auto document = data::ParseDocument(text);
    const auto catalog = data::AsObject(document.Root(), "asset_catalog.json");
    const auto assets = data::Member(catalog, "assets").AsArray();
    if (!assets) throw std::runtime_error("asset_catalog.json: assets is not an array");
    std::map<std::string, CatalogEntry> entries;
    for (const auto item : assets.value()) {
        const auto asset = data::AsObject(item, "a catalog entry");
        CatalogEntry entry;
        entry.path = data::String(data::Member(asset, "path"), "path");
        if (data::HasMember(asset, "settings")) {
            const auto settings = data::AsObject(data::Member(asset, "settings"), "settings");
            if (data::HasMember(settings, "meshes")) {
                const auto meshes = data::Member(settings, "meshes").AsBool();
                entry.meshes = meshes ? *meshes : true;
            }
        }
        entries[data::String(data::Member(asset, "id"), "id")] = entry;
    }
    return entries;
}

Model::ModelData LoadFbx(IO::FS::NativeFileSystem& fs, const std::string& root, const std::map<std::string, CatalogEntry>& catalog,
                         const std::string& id) {
    const auto found = catalog.find(id);
    if (found == catalog.end()) throw std::runtime_error("asset_catalog.json has no '" + id + "'");
    const std::string path = root + "/" + found->second.path;
    const std::vector<std::byte> bytes = ReadBytes(fs, path);
    Model::FbxLoader loader;
    Model::FbxSettings settings;
    settings.textures = false;  // no texture is needed here (the Client draws the store's copy, which has them)
    settings.meshes = found->second.meshes;
    A::LoadContext context(A::AssetId(id), found->second.path, bytes.size());
    auto model = loader.Load(bytes, settings, context);
    if (!model) throw std::runtime_error(path + ": " + Base::Describe(model.error()));
    return std::move(*model);
}

// The text of a catalog entry the character names.
std::string CatalogText(IO::FS::NativeFileSystem& fs, const std::string& root, const std::map<std::string, CatalogEntry>& catalog,
                        const std::string& id) {
    const auto found = catalog.find(id);
    if (found == catalog.end()) throw std::runtime_error("asset_catalog.json has no '" + id + "'");
    return ReadText(fs, root + "/" + found->second.path);
}

// The clips the sets and the profile name, each retargeted onto the body once: each library read once and bound to the
// body by node name with the character's animation_binding (its ignored source nodes, its unanimated nodes and its
// translation scale).
class ClipPool final {
public:
    ClipPool(IO::FS::NativeFileSystem& fs, const std::string& root, const std::map<std::string, CatalogEntry>& catalog,
             const Model::ModelData& body, const Model::RetargetSettings settings, std::vector<std::string> ignored,
             std::vector<std::string> unanimated, std::vector<Model::AnimationClip>& clips)
        : fs_(fs), root_(root), catalog_(catalog), body_(body), settings_(settings), ignored_(std::move(ignored)),
          unanimated_(std::move(unanimated)), clips_(clips) {}

    // The pool index of a clip, retargeting it the first time.
    std::uint32_t Index(const sim::ClipRef& ref) {
        const auto key = std::make_pair(ref.model, ref.clip);
        if (const auto found = indices_.find(key); found != indices_.end()) return found->second;
        const Library& library = LibraryOf(ref.model);
        const auto clip = library.model.FindClip(ref.clip);
        if (!clip) throw std::runtime_error("the animation library '" + ref.model + "' has no clip '" + ref.clip + "'");
        auto retargeted = Model::Retarget(library.model.nodes, body_.nodes, library.model.clips[*clip], library.bindings, settings_);
        if (!retargeted) throw std::runtime_error("retargeting '" + ref.clip + "': " + Base::Describe(retargeted.error()));
        clips_.push_back(std::move(*retargeted));
        const auto index = static_cast<std::uint32_t>(clips_.size() - 1);
        indices_.emplace(key, index);
        return index;
    }

    std::vector<std::uint32_t> Indices(const std::vector<sim::ClipRef>& refs) {
        std::vector<std::uint32_t> indices;
        for (const sim::ClipRef& ref : refs) indices.push_back(Index(ref));
        return indices;
    }

private:
    struct Library final {
        Model::ModelData model;
        std::vector<Model::JointBinding> bindings;
    };

    const Library& LibraryOf(const std::string& id) {
        if (const auto found = libraries_.find(id); found != libraries_.end()) return found->second;
        Library library{LoadFbx(fs_, root_, catalog_, id), {}};
        auto bound = Model::BindByName(library.model.nodes, body_.nodes);
        if (!bound) throw std::runtime_error("binding the nodes of '" + id + "': " + Base::Describe(bound.error()));
        for (const Model::JointBinding& b : bound->bindings) {
            if (std::find(ignored_.begin(), ignored_.end(), library.model.nodes[b.source].name) == ignored_.end()) library.bindings.push_back(b);
        }
        // Every body node the library animates, or one the character says it does not (a library of another skeleton
        // stops here instead of leaving the body still).
        Model::NameBinding kept;
        kept.bindings = library.bindings;
        if (auto covered = AnimationModel::CheckCoverage(kept, body_.nodes, unanimated_); !covered) {
            throw std::runtime_error("the nodes of '" + id + "': " + Base::Describe(covered.error()));
        }
        return libraries_.emplace(id, std::move(library)).first->second;
    }

    IO::FS::NativeFileSystem& fs_;
    const std::string& root_;
    const std::map<std::string, CatalogEntry>& catalog_;
    const Model::ModelData& body_;
    const Model::RetargetSettings settings_;
    const std::vector<std::string> ignored_;
    const std::vector<std::string> unanimated_;
    std::vector<Model::AnimationClip>& clips_;
    std::map<std::string, Library> libraries_;
    std::map<std::pair<std::string, std::string>, std::uint32_t> indices_;
};

// A weapon's set: its table's roles (none: every role the character's). Throws for a role it does not know or may not
// give. A shot or a reload neither it nor the character's set has a clip for plays the idle's motion (Pose).
ClipSet WeaponSet(ClipPool& pool, const sim::WeaponDefinition& weapon) {
    const std::string where = "weapons/" + weapon.path + ": ";
    ClipSet set;
    if (weapon.thirdPerson) {
        for (const sim::RoleClips& role : weapon.thirdPerson->roles) {
            const std::optional<Clip> found = RoleNamed(role.role);
            if (!found) throw std::runtime_error(where + "third_person: no role '" + role.role + "'");
            if (std::find(kWeaponRoles.begin(), kWeaponRoles.end(), *found) == kWeaponRoles.end()) {
                throw std::runtime_error(where + "third_person: the role '" + role.role + "' is the character's");
            }
            try {
                set.roles[At(*found)] = pool.Indices(role.clips);
            } catch (const std::exception& e) {
                throw std::runtime_error(where + "third_person: the role '" + role.role + "': " + e.what());
            }
        }
    }
    return set;
}

// The rules of a profile, as a weapon's table becomes them.
Animation::ClipName NameOf(const sim::ClipRef& ref) { return {ref.model, ref.clip}; }

Animation::TimeSpec Clocked(const Animation::TimeMode mode, std::string clock, const std::optional<Math::TimeWrap> wrap = std::nullopt) {
    Animation::TimeSpec time;
    time.mode = mode;
    time.clock = std::move(clock);
    time.wrap = wrap;
    return time;
}

Animation::TimeSpec FirstFrame() {
    Animation::TimeSpec time;
    time.mode = Animation::TimeMode::Still;
    return time;
}

Animation::SourceSpec ClipSource(const sim::ClipRef& clip, Animation::TimeSpec time) {
    Animation::SourceSpec source;
    source.clips = {NameOf(clip)};
    source.time = std::move(time);
    return source;
}

// A rule of a layer; additive ones move from their clip's first frame.
Animation::RuleSpec RuleOf(std::string id, std::string layer, std::vector<std::pair<std::string, std::vector<std::string>>> when,
                           const std::int32_t priority, Animation::SourceSpec source, const bool additive) {
    Animation::RuleSpec rule;
    rule.id = std::move(id);
    rule.layer = std::move(layer);
    rule.when = std::move(when);
    rule.priority = priority;
    rule.source = std::move(source);
    if (additive) rule.reference = Animation::ReferenceSpec{Animation::ReferenceKind::SameClipAt, 0.0F, {}};
    return rule;
}

// pvp-profile's bridge (animation-profile declaration 6.1; pvp-hold takes it away): a weapon's third-person table as rules
// of the character's profile, which Compile scopes to the weapon. Each role the table gives plays where the profile's
// own rule of that role does, the first of its clips (a shot's: the one the variant picks); an aim the table gives in
// part takes the character's clips for the rest, as RoleClip falls back role by role. own is the character's set as
// its file gives it.
Animation::RulesDocument TableRules(const sim::ThirdPersonTable& table, const std::vector<sim::RoleClips>& own) {
    const auto clipsOf = [](const std::vector<sim::RoleClips>& roles, const std::string_view role) -> const std::vector<sim::ClipRef>* {
        for (const sim::RoleClips& r : roles) {
            if (r.role == role) return &r.clips;
        }
        return nullptr;
    };
    const auto given = [&](const std::string_view role) { return clipsOf(table.roles, role); };
    const auto aimClip = [&](const std::string_view role) -> const sim::ClipRef& {
        const std::vector<sim::ClipRef>* clips = given(role);
        if (clips == nullptr) clips = clipsOf(own, role);
        if (clips == nullptr) throw std::runtime_error("animations.animset.json: the role '" + std::string(role) + "' is missing");
        return clips->front();
    };
    const auto lifeLoop = [] { return Clocked(Animation::TimeMode::Seconds, "life", Math::TimeWrap::Loop); };
    const auto progress = [](std::string clock) { return Clocked(Animation::TimeMode::Progress, std::move(clock)); };
    Animation::RulesDocument rules;
    if (const auto* idle = given("idle")) {
        rules.rules.push_back(RuleOf("base.idle", "base", {}, 0, ClipSource(idle->front(), lifeLoop()), false));
        rules.rules.push_back(RuleOf("action.idle", "action", {}, 0, ClipSource(idle->front(), lifeLoop()), true));
    }
    if (given("aim_up") != nullptr || given("aim_neutral") != nullptr || given("aim_down") != nullptr) {
        Animation::SourceSpec aim;
        aim.kind = Animation::SourceKind::Blend1D;
        aim.param = "aim";
        aim.points = {{-1.0F, NameOf(aimClip("aim_up"))}, {0.0F, NameOf(aimClip("aim_neutral"))}, {1.0F, NameOf(aimClip("aim_down"))}};
        aim.time = FirstFrame();
        rules.rules.push_back(RuleOf("aim", "aim", {}, 0, std::move(aim), false));
    }
    if (const auto* lowered = given("lowered")) {
        rules.rules.push_back(RuleOf("lowered", "lowered", {}, 0, ClipSource(lowered->front(), FirstFrame()), false));
    }
    if (const auto* shoot = given("shoot")) {
        Animation::SourceSpec shots;
        shots.kind = Animation::SourceKind::Variants;
        shots.variant = "shot";
        for (const sim::ClipRef& clip : *shoot) shots.clips.push_back(NameOf(clip));
        shots.time = progress("shot");
        rules.rules.push_back(RuleOf("action.shoot", "action", {{"firing", {"yes"}}}, 10, std::move(shots), true));
    }
    if (const auto* reload = given("reload")) {
        rules.rules.push_back(RuleOf("action.reload", "action", {{"reloading", {"yes"}}}, 20, ClipSource(reload->front(), progress("reload")), true));
    }
    if (const auto* hit = given("hit")) {
        rules.rules.push_back(RuleOf("action.hit_body", "action", {{"hit", {"body"}}}, 30, ClipSource(hit->front(), progress("hit")), true));
    }
    if (const auto* hit = given("hit_head")) {
        rules.rules.push_back(RuleOf("action.hit_head", "action", {{"hit", {"head"}}}, 30, ClipSource(hit->front(), progress("hit")), true));
    }
    return rules;
}

// Where the game's values go in the profile (ProfileSlots). Throws for a name the profile lacks, and for a dimension,
// parameter, clock or variant the game does not give (the profile needs a value for each, every step).
// weaponValues: the weapon dimension's value by holding.
ProfileSlots FindSlots(const Animation::CompiledProfile& profile, const std::vector<std::string>& weaponValues) {
    const auto missing = [](const std::string_view what, const std::string_view name) {
        return std::runtime_error("animation_profile.json: no " + std::string(what) + " '" + std::string(name) + "'");
    };
    const auto dimension = [&](const std::string_view name, const std::vector<std::string>& values) {
        ProfileSlots::Dimension slot;
        const auto id = Animation::FindDimension(profile, name);
        if (!id) throw missing("dimension", name);
        slot.id = *id;
        for (const std::string& value : values) {
            const auto found = Animation::FindValue(profile, *id, value);
            if (!found) throw missing("value of " + std::string(name), value);
            slot.values.push_back(*found);
        }
        return slot;
    };
    const auto param = [&](const std::string_view name) {
        const auto id = Animation::FindParam(profile, name);
        if (!id) throw missing("param", name);
        return *id;
    };
    const auto clock = [&](const std::string_view name) {
        const auto id = Animation::FindClock(profile, name);
        if (!id) throw missing("clock", name);
        return *id;
    };
    ProfileSlots slots;
    slots.life = dimension("life", {"alive", "dead"});
    slots.jump = dimension("jump", {"none", "start", "airborne", "land"});
    slots.stance = dimension("stance", {"stand", "crouch"});
    slots.hit = dimension("hit", {"none", "body", "head"});
    slots.reloading = dimension("reloading", {"no", "yes"});
    slots.firing = dimension("firing", {"no", "yes"});
    slots.weapon = dimension("weapon", weaponValues);
    slots.move = param("move");
    slots.run = param("run");
    slots.aim = param("aim");
    slots.lowered = param("lowered");
    slots.lifeSeconds = clock("life");
    slots.deathSeconds = clock("death");
    slots.gaitCycles = clock("gait");
    slots.jumpStart = clock("jump_start");
    slots.jumpAir = clock("jump_air");
    slots.jumpLand = clock("jump_land");
    slots.hitProgress = clock("hit");
    slots.reloadProgress = clock("reload");
    slots.shotProgress = clock("shot");
    const auto shot = Animation::FindVariant(profile, "shot");
    if (!shot) throw missing("variant", "shot");
    slots.shotClip = *shot;
    // Each name the profile declares has a value from the game: one it does not give would stay at its default.
    const auto given = [](const std::string_view what, const std::size_t declared, const std::size_t gives) {
        if (declared != gives) {
            throw std::runtime_error("animation_profile.json: " + std::to_string(declared) + " " + std::string(what) + ", the game gives " +
                                     std::to_string(gives));
        }
    };
    given("dimensions", profile.dimensions.size(), 7);
    given("params", profile.params.size(), 4);
    given("clocks", profile.clocks.size(), 9);
    given("variants", profile.variants.size(), 1);
    return slots;
}

std::uint32_t NodeOf(const Model::ModelData& model, const std::string& name, const std::string_view what) {
    const auto found = model.FindNode(name);
    if (!found) throw std::runtime_error(std::string{what} + ": the body has no node '" + name + "'");
    return *found;
}

Math::Vec3 Triple(const Json::Value& value, const std::string_view what) {
    const auto array = value.AsArray();
    if (!array || array.value().Size() != 3) throw std::runtime_error(std::string{what} + " is three numbers");
    float v[3]{};
    std::size_t i = 0;
    for (const auto item : array.value()) v[i++] = static_cast<float>(data::Number(item, what));
    return {v[0], v[1], v[2]};
}

// The model's height and lowest point in its rest pose, skinned as render skins it (model.zh-Hant.md 2.1).
void RestBounds(const Model::ModelData& model, float& minimum, float& maximum) {
    std::vector<Model::LocalTransform> rest(model.nodes.size());
    Model::RestPose(model.nodes, rest);
    std::vector<Math::Matrix4> nodes(model.nodes.size());
    Model::ComputeModelSpace(model.nodes, rest, nodes);
    minimum = std::numeric_limits<float>::max();
    maximum = -minimum;
    for (const Model::Mesh& mesh : model.meshes) {
        for (std::size_t v = 0; v < mesh.positions.size(); ++v) {
            Math::Vec3 p{};
            if (mesh.skin != Model::kNoSkin) {
                const Model::Skin& skin = model.skins[mesh.skin];
                for (std::size_t w = 0; w < 4; ++w) {
                    const float weight = mesh.vertexWeights[v][w];
                    if (weight == 0.0F) continue;
                    const std::uint16_t joint = mesh.vertexJoints[v][w];
                    const Math::Matrix4 m = Math::Multiply(nodes[skin.joints[joint]], skin.inverseBindMatrices[joint]);
                    p = p + Math::TransformPoint(m, mesh.positions[v]) * weight;
                }
            } else {
                p = Math::TransformPoint(nodes[mesh.node], mesh.positions[v]);
            }
            minimum = std::min(minimum, p.y);
            maximum = std::max(maximum, p.y);
        }
    }
}

// A whole number from least to 2^32 - 1 (of milli-points: written in points, times scale).
std::uint32_t WholeOf(const Json::Value& value, const double scale, const double least, const std::string_view what) {
    const double number = data::Number(value, what) * scale;
    if (!std::isfinite(number) || number < least || number > 4'294'967'295.0 || number != std::floor(number)) {
        throw std::runtime_error("character.json: " + std::string(what) + " is not a whole number" +
                                 (scale == 1.0 ? "" : " of milli-points") + " from " + std::to_string(static_cast<int>(least)) + " to 2^32 - 1");
    }
    return static_cast<std::uint32_t>(number);
}

// character.json's health: maximum_hp in points, read as milli-points, and part_permille's head, body and leg.
sim::CharacterStats ReadHealth(const Json::ObjectView& health) {
    sim::CharacterStats stats;
    stats.maximumHp = WholeOf(data::Member(health, "maximum_hp"), 1000.0, 1.0, "health.maximum_hp");
    const auto parts = data::AsObject(data::Member(health, "part_permille"), "character.json: health.part_permille");
    stats.headPermille = WholeOf(data::Member(parts, "head"), 1.0, 0.0, "health.part_permille.head");
    stats.bodyPermille = WholeOf(data::Member(parts, "body"), 1.0, 0.0, "health.part_permille.body");
    stats.legPermille = WholeOf(data::Member(parts, "leg"), 1.0, 0.0, "health.part_permille.leg");
    return stats;
}

} // namespace

std::optional<CharacterRig> LoadCharacterRig(const std::string& root, const std::vector<sim::WeaponDefinition>& weapons, std::string& error) {
    error.clear();
    try {
        IO::FS::NativeFileSystem fs;
        const std::string dir = root + "/characters/player/";
        CharacterRig rig;
        const std::map<std::string, CatalogEntry> catalog = ReadCatalog(fs, root);
        // character.json: the body model, and how the clips are carried over.
        const std::string characterText = ReadText(fs, dir + "character.json");
        const auto characterDocument = data::ParseDocument(characterText);
        const auto character = data::AsObject(characterDocument.Root(), "character.json");
        if (data::Integer(data::Member(character, "version"), "version") != 6) throw std::runtime_error("character.json: unsupported version");
        auto bodySize = sim::ParseBodySize(characterText, error);
        if (!bodySize) throw std::runtime_error("character.json: " + error);
        rig.bodySize = *bodySize;
        auto movementAbility = sim::ParseMovementAbility(characterText, error);
        if (!movementAbility) throw std::runtime_error("character.json: " + error);
        rig.movementAbility = *movementAbility;
        rig.equipmentSlots = sim::ReadEquipmentSlots(data::Member(character, "equipment_slots"), "character.json: equipment_slots");
        rig.stats = ReadHealth(data::AsObject(data::Member(character, "health"), "character.json: health"));
        rig.defaultWeapon = data::ContentPath(data::Member(character, "default_weapon"), "character.json: default_weapon");
        rig.bodyAssetId = data::String(data::Member(character, "model_asset_id"), "model_asset_id");
        auto body = std::make_shared<Model::ModelData>(LoadFbx(fs, root, catalog, rig.bodyAssetId));
        const auto binding = data::AsObject(data::Member(character, "animation_binding"), "animation_binding");
        Model::RetargetSettings settings;
        settings.translationScale = static_cast<float>(data::Number(data::Member(binding, "translation_scale"), "translation_scale"));
        const auto names = [&binding](const std::string_view key, const std::string_view what) {
            std::vector<std::string> list;
            const auto array = data::Member(binding, key).AsArray();
            if (!array) throw std::runtime_error("character.json: animation_binding." + std::string(key) + " is not an array");
            for (const auto item : array.value()) list.push_back(data::String(item, what));
            return list;
        };
        std::vector<std::string> ignored = names("ignored_source_nodes", "an ignored node");
        std::vector<std::string> unanimated = names("unanimated_nodes", "an unanimated node");
        // animations.animset.json: the character's set; then each weapon's.
        auto roles = sim::ParseAnimationSet(ReadText(fs, dir + "animations.animset.json"), error);
        if (!roles) throw std::runtime_error("animations.animset.json: " + error);
        ClipPool pool(fs, root, catalog, *body, settings, std::move(ignored), std::move(unanimated), rig.clips);
        ClipSet own;
        for (const sim::RoleClips& role : *roles) {
            const std::optional<Clip> found = RoleNamed(role.role);
            if (!found) throw std::runtime_error("animations.animset.json: no role '" + role.role + "'");
            own.roles[At(*found)] = pool.Indices(role.clips);
        }
        for (std::size_t i = 0; i < kClipCount; ++i) {
            const auto role = static_cast<Clip>(i);
            if (role != Clip::Shoot && role != Clip::Reload && own.roles[i].empty()) {
                throw std::runtime_error("animations.animset.json: the role '" + std::string(kClipNames[i]) + "' is missing");
            }
        }
        // presentation.json: the rules and the upper body.
        auto presentation = sim::ParsePresentation(ReadText(fs, dir + "presentation.json"), error);
        if (!presentation) throw std::runtime_error("presentation.json: " + error);
        rig.presentation = *presentation;
        rig.rules = sim::MakeAnimationRules(*presentation, rig.clips[own.roles[At(Clip::Walk)].front()].duration,
                                            rig.clips[own.roles[At(Clip::Jog)].front()].duration);
        // The sets, each with its shot's span: the character's (the presentation's span), then each weapon's (its
        // table's span, else the presentation's).
        rig.sets.reserve(weapons.size() + 1);
        rig.rules.setShotSeconds.reserve(weapons.size() + 1);
        rig.sets.push_back(std::move(own));
        rig.rules.setShotSeconds.push_back(rig.rules.shotSeconds);
        for (const sim::WeaponDefinition& weapon : weapons) {
            rig.sets.push_back(WeaponSet(pool, weapon));
            rig.rules.setShotSeconds.push_back(weapon.thirdPerson && weapon.thirdPerson->shotSeconds ? *weapon.thirdPerson->shotSeconds
                                                                                                     : rig.rules.shotSeconds);
        }
        // The animation profile, with each weapon's table as rules of its own (scoped to the weapon), bound to the
        // body, the pool and the masks.
        auto profile = Animation::ParseProfile(CatalogText(fs, root, catalog, data::String(data::Member(character, "animation_profile_asset_id"),
                                                                                             "animation_profile_asset_id")));
        if (!profile) throw std::runtime_error("animation_profile.json: " + Base::Describe(profile.error()));
        std::vector<Animation::RulesDocument> tables;
        tables.reserve(weapons.size());
        std::vector<std::string> weaponValues{"none"};
        for (const sim::WeaponDefinition& weapon : weapons) {
            tables.push_back(weapon.thirdPerson ? TableRules(*weapon.thirdPerson, *roles) : Animation::RulesDocument{});
            weaponValues.push_back(tables.back().rules.empty() ? "none" : weapon.path);
        }
        std::vector<Animation::Fragment> fragments;
        for (std::size_t w = 0; w < weapons.size(); ++w) {
            if (!tables[w].rules.empty()) fragments.push_back({&tables[w], {{"weapon", weapons[w].path}}, weapons[w].path + "/"});
        }
        auto compiled = Animation::Compile(*profile, fragments);
        if (!compiled) throw std::runtime_error("animation_profile.json: " + Base::Describe(compiled.error()));
        rig.profile = std::move(*compiled);
        rig.slots = FindSlots(rig.profile, weaponValues);
        auto masks = AnimationModel::ParseBoneMasks(
            CatalogText(fs, root, catalog, data::String(data::Member(character, "bone_masks_asset_id"), "bone_masks_asset_id")));
        if (!masks) throw std::runtime_error("bone_masks.json: " + Base::Describe(masks.error()));
        auto weights = AnimationModel::BuildMasks(*masks, body->nodes);
        if (!weights) throw std::runtime_error("bone_masks.json: " + Base::Describe(weights.error()));
        // Every clip the profile names in the pool first (Bind reads the pool as it is).
        std::map<Animation::ClipName, std::uint32_t> pooled;
        for (const Animation::ClipName& name : rig.profile.clips) pooled.emplace(name, pool.Index(sim::ClipRef{name.library, name.clip}));
        auto bound = AnimationModel::Bind(
            rig.profile, body->nodes, *weights,
            [&pooled](const Animation::ClipName& name) -> Base::Result<std::uint32_t, AnimationModel::BindFailure> { return pooled.at(name); },
            rig.clips);
        if (!bound) throw std::runtime_error("animation_profile.json: " + Base::Describe(bound.error()));
        rig.binding = std::move(*bound);
        const std::uint32_t upperRoot = NodeOf(*body, presentation->upperBodyRoot, "upper_body_root");
        rig.upperMask.assign(body->nodes.size(), 0);
        for (std::size_t i = 0; i < body->nodes.size(); ++i) {
            const std::uint32_t parent = body->nodes[i].parent;
            rig.upperMask[i] = i == upperRoot || (parent != Model::kNoParent && rig.upperMask[parent] != 0) ? 1 : 0;
        }
        for (const auto& [socket, node] : presentation->sockets) {
            rig.sockets.emplace_back(socket, NodeOf(*body, node, "socket '" + socket + "' node"));
        }
        // The body's height over the model's.
        float minimum = 0, maximum = 0;
        RestBounds(*body, minimum, maximum);
        if (!(maximum - minimum > 1e-3F)) throw std::runtime_error("the body model has no usable height");
        rig.scale = rig.bodySize.height / (maximum - minimum);
        rig.anchor = {0.0F, minimum, 0.0F};
        // hitbox.json: the shapes on the bones.
        const std::string hitText = ReadText(fs, dir + "hitbox.json");
        const auto hitDocument = data::ParseDocument(hitText);
        const auto hits = data::AsObject(hitDocument.Root(), "hitbox.json");
        const auto shapes = data::Member(hits, "shapes").AsArray();
        if (!shapes) throw std::runtime_error("hitbox.json: shapes is not an array");
        for (const auto item : shapes.value()) {
            const auto shape = data::AsObject(item, "a hit shape");
            HitShapeDefinition definition;
            const std::string part = data::String(data::Member(shape, "part"), "part");
            definition.part = part == "head" ? sim::HitPart::Head : part == "leg" ? sim::HitPart::Leg : sim::HitPart::Body;
            if (part != "head" && part != "body" && part != "leg") throw std::runtime_error("hitbox.json: unknown part '" + part + "'");
            definition.radius = static_cast<float>(data::Number(data::Member(shape, "radius"), "radius"));
            if (!(definition.radius > 0)) throw std::runtime_error("hitbox.json: a radius is not positive");
            const std::string kind = data::String(data::Member(shape, "kind"), "kind");
            if (kind == "sphere") {
                definition.ball = true;
                definition.node = NodeOf(*body, data::String(data::Member(shape, "bone"), "bone"), "hitbox.json");
                definition.offset = Triple(data::Member(shape, "offset"), "offset");
            } else if (kind == "capsule") {
                definition.node = NodeOf(*body, data::String(data::Member(shape, "from"), "from"), "hitbox.json");
                definition.nodeTo = NodeOf(*body, data::String(data::Member(shape, "to"), "to"), "hitbox.json");
            } else {
                throw std::runtime_error("hitbox.json: unknown kind '" + kind + "'");
            }
            rig.hitShapes.push_back(definition);
        }
        rig.body = std::move(body);
        return rig;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

const Model::AnimationClip* RoleClip(const CharacterRig& rig, const std::uint32_t holding, const Clip role, const std::uint32_t pick) {
    GYO_ASSERT(holding < rig.sets.size());
    const std::vector<std::uint32_t>* clips = &rig.sets[holding].roles[At(role)];
    if (clips->empty()) clips = &rig.sets.front().roles[At(role)];
    if (clips->empty()) return nullptr;
    return &rig.clips[(*clips)[pick % clips->size()]];
}

void ComposeBody(const CharacterRig& rig, const sim::Locomotion& locomotion, const sim::ActionPose& actions, const bool crouched,
                 const double idleSeconds, std::vector<Model::LocalTransform>& out) {
    const auto& nodes = rig.body->nodes;
    const std::size_t count = nodes.size();
    out.resize(count);
    // The set's clip for each role (a weapon's set gives only the hands' roles: the rest are the character's): one every
    // set has, and one a set may lack (shoot, reload).
    const auto clipFor = [&rig, &actions](const Clip c) -> const Model::AnimationClip& { return *RoleClip(rig, actions.holding, c); };
    const auto clipIfAny = [&rig, &actions](const Clip c, const std::uint32_t pick = 0) { return RoleClip(rig, actions.holding, c, pick); };
    const auto sample = [&](const Model::AnimationClip& clip, const double seconds, const Model::Wrap wrap, std::vector<Model::LocalTransform>& pose) {
        pose.resize(count);
        Model::SampleClip(nodes, clip, static_cast<float>(seconds), wrap, pose);
    };
    const auto progress = [](const Model::AnimationClip& clip, const double p) { return std::clamp(p, 0.0, 1.0) * clip.duration; };
    std::vector<Model::LocalTransform> lower(count), upper(count), scratch(count), other(count);
    if (actions.lower == sim::LowerClip::Death) {
        // The death owns the whole body.
        sample(clipFor(Clip::Death), actions.lowerSeconds, Model::Wrap::Clamp, out);
        return;
    }
    // The lower body: the gait (its phase is the cycles walked), eased in from standing; or a jump phase.
    const double phase = locomotion.cycles - std::floor(locomotion.cycles);
    switch (actions.lower) {
    case sim::LowerClip::JumpStart: sample(clipFor(Clip::JumpStart), progress(clipFor(Clip::JumpStart), actions.lowerSeconds), Model::Wrap::Clamp, lower); break;
    case sim::LowerClip::JumpLoop: sample(clipFor(Clip::JumpLoop), actions.lowerSeconds, Model::Wrap::Loop, lower); break;
    case sim::LowerClip::JumpLand: sample(clipFor(Clip::JumpLand), progress(clipFor(Clip::JumpLand), actions.lowerSeconds), Model::Wrap::Clamp, lower); break;
    default:
        if (crouched) {
            sample(clipFor(Clip::CrouchIdle), idleSeconds, Model::Wrap::Loop, lower);
            sample(clipFor(Clip::CrouchMove), phase * clipFor(Clip::CrouchMove).duration, Model::Wrap::Loop, other);
        } else {
            sample(clipFor(Clip::Idle), idleSeconds, Model::Wrap::Loop, lower);
            sample(clipFor(Clip::Walk), phase * clipFor(Clip::Walk).duration, Model::Wrap::Loop, scratch);
            sample(clipFor(Clip::Jog), phase * clipFor(Clip::Jog).duration, Model::Wrap::Loop, other);
            Model::Blend(scratch, other, static_cast<float>(locomotion.jogWeight), other);
        }
        Model::Blend(lower, other, static_cast<float>(locomotion.moveWeight), lower);
        break;
    }
    // The upper body: the aim between neutral and up or down, toward the lowered pose while a weapon is put away or
    // taken out, plus the motion of the action (or of the idle) since its first frame, in each node's own space
    // (master's AddMotion, PlayerPose.cpp:44-52, 570-588: the aim stays while the action plays, so the head keeps
    // following the pitch during a shot).
    sample(clipFor(Clip::AimNeutral), 0.0, Model::Wrap::Clamp, upper);
    if (actions.aim != 0.0F) {
        sample(clipFor(actions.aim < 0 ? Clip::AimUp : Clip::AimDown), 0.0, Model::Wrap::Clamp, scratch);
        Model::Blend(upper, scratch, std::abs(actions.aim), upper);
    }
    if (actions.lowered > 0.0F) {
        sample(clipFor(Clip::Lowered), 0.0, Model::Wrap::Clamp, scratch);
        Model::Blend(upper, scratch, actions.lowered, upper);
    }
    // The action's clip (a shot or a reload the set has no clip for plays the idle's motion).
    const Model::AnimationClip* motion = nullptr;
    switch (actions.upper) {
    case sim::UpperClip::Shoot: motion = clipIfAny(Clip::Shoot, actions.shotClip); break;
    case sim::UpperClip::Reload: motion = clipIfAny(Clip::Reload); break;
    case sim::UpperClip::Hit: motion = &clipFor(Clip::Hit); break;
    case sim::UpperClip::HitHead: motion = &clipFor(Clip::HitHead); break;
    case sim::UpperClip::Aim: break;
    }
    double motionSeconds = idleSeconds;
    Model::Wrap motionWrap = Model::Wrap::Loop;
    if (motion != nullptr) {
        motionSeconds = progress(*motion, actions.upperProgress);
        motionWrap = Model::Wrap::Clamp;
    } else {
        motion = &clipFor(Clip::Idle);
    }
    sample(*motion, motionSeconds, motionWrap, other);
    sample(*motion, 0.0, Model::Wrap::Clamp, scratch);
    for (std::size_t i = 0; i < count; ++i) {
        if (rig.upperMask[i] == 0) {
            out[i] = lower[i];
            continue;
        }
        const Model::LocalTransform& base = upper[i];
        const Math::Quaternion delta =
            Math::Multiply(Math::Inverse(Math::NormalizeOrIdentity(scratch[i].rotation)), Math::NormalizeOrIdentity(other[i].rotation));
        out[i].translation = base.translation + (other[i].translation - scratch[i].translation);
        out[i].rotation = Math::NormalizeOrIdentity(Math::Multiply(Math::NormalizeOrIdentity(base.rotation), delta));
        out[i].scale = base.scale;
    }
}

BodyPoser MakeBodyPoser(const CharacterRig& rig) {
    BodyPoser poser;
    poser.values.resize(rig.profile.dimensions.size());
    poser.params.resize(rig.profile.params.size());
    poser.clocks.resize(rig.profile.clocks.size());
    poser.variants.resize(rig.profile.variants.size());
    poser.plan = Animation::MakePlan(rig.profile, kFadesPerLayer);
    poser.scratch = AnimationModel::MakeScratch(rig.binding);
    poser.local.resize(rig.body->nodes.size());
    return poser;
}

const Animation::PlaybackPlan& ResolveBody(const CharacterRig& rig, const sim::Locomotion& locomotion, const sim::AnimationInput& input,
                                           Animation::LayerFades& fades, BodyPoser& poser) {
    const sim::ProfileValues v = sim::ProfileValuesOf(locomotion, input, rig.rules);
    const ProfileSlots& slots = rig.slots;
    const auto put = [&poser](const ProfileSlots::Dimension& dimension, const std::size_t value) {
        GYO_ASSERT(value < dimension.values.size());
        poser.values[static_cast<std::size_t>(dimension.id)] = dimension.values[value];
    };
    put(slots.life, v.dead ? 1 : 0);
    put(slots.jump, static_cast<std::size_t>(v.jump));
    put(slots.stance, v.crouched ? 1 : 0);
    put(slots.hit, static_cast<std::size_t>(v.hit));
    put(slots.reloading, v.reloading ? 1 : 0);
    put(slots.firing, v.firing ? 1 : 0);
    put(slots.weapon, v.holding);
    const auto param = [&poser](const Animation::ParamId id, const float value) { poser.params[static_cast<std::size_t>(id)] = value; };
    param(slots.move, v.move);
    param(slots.run, v.run);
    param(slots.aim, v.aim);
    param(slots.lowered, v.lowered);
    const auto clock = [&poser](const Animation::ClockId id, const double value) { poser.clocks[static_cast<std::size_t>(id)] = value; };
    clock(slots.lifeSeconds, v.lifeSeconds);
    clock(slots.deathSeconds, v.deathSeconds);
    clock(slots.gaitCycles, v.gaitCycles);
    clock(slots.jumpStart, v.jumpStartProgress);
    clock(slots.jumpAir, v.jumpAirSeconds);
    clock(slots.jumpLand, v.jumpLandProgress);
    clock(slots.hitProgress, v.hitProgress);
    clock(slots.reloadProgress, v.reloadProgress);
    clock(slots.shotProgress, v.shotProgress);
    poser.variants[static_cast<std::size_t>(slots.shotClip)] = v.shotClip;
    if (fades.layers.empty()) fades = Animation::MakeFades(rig.profile, kFadesPerLayer);
    Animation::Resolve(rig.profile, Animation::ResolveInput{input.seconds, poser.values, poser.params, poser.clocks, poser.variants}, fades,
                       poser.plan);
    return poser.plan;
}

void PoseBody(const CharacterRig& rig, BodyPoser& poser, std::vector<Math::Matrix4>& modelSpace) {
    AnimationModel::Evaluate(rig.binding, rig.clips, poser.plan, rig.body->nodes, poser.local, poser.scratch);
    ModelSpace(rig, poser.local, modelSpace);
}

void ModelSpace(const CharacterRig& rig, const std::vector<Model::LocalTransform>& local, std::vector<Math::Matrix4>& out) {
    out.resize(rig.body->nodes.size());
    Model::ComputeModelSpace(rig.body->nodes, local, out);
}

Math::Matrix4 BodyToWorld(const CharacterRig& rig, const Math::Vec3& feet, const float yaw) {
    const Math::Matrix4 place = Math::Multiply(Math::MakeTranslation(feet), Math::MakeRotationY(yaw));
    return Math::Multiply(Math::Multiply(place, Math::MakeScale({rig.scale, rig.scale, rig.scale})),
                          Math::MakeTranslation(Math::Vec3{0.0F, 0.0F, 0.0F} - rig.anchor));
}

std::vector<HitShape> PlaceHitShapes(const CharacterRig& rig, const std::vector<Math::Matrix4>& modelSpace, const Math::Vec3& feet,
                                     const float yaw) {
    const Math::Matrix4 world = BodyToWorld(rig, feet, yaw);
    std::vector<HitShape> placed;
    placed.reserve(rig.hitShapes.size());
    for (const HitShapeDefinition& shape : rig.hitShapes) {
        HitShape out;
        out.part = shape.part;
        out.radius = shape.radius;
        if (shape.ball) {
            out.a = out.b = Math::TransformPoint(world, Math::TransformPoint(modelSpace[shape.node], shape.offset));
        } else {
            out.a = Math::TransformPoint(world, Math::TransformPoint(modelSpace[shape.node], {}));
            out.b = Math::TransformPoint(world, Math::TransformPoint(modelSpace[shape.nodeTo], {}));
        }
        placed.push_back(out);
    }
    return placed;
}

std::optional<std::uint32_t> SocketNode(const CharacterRig& rig, const std::string_view socket) {
    for (const auto& [name, node] : rig.sockets) {
        if (name == socket) return node;
    }
    return std::nullopt;
}

Math::Matrix4 GripMatrix(const sim::WeaponGrip& grip) {
    const float* r = grip.rotation;
    return Math::ComposeTRS(grip.translation, Math::Quaternion{r[0], r[1], r[2], r[3]}, Math::Vec3{grip.scale, grip.scale, grip.scale});
}

Math::Matrix4 WeaponToWorld(const CharacterRig& rig, const std::vector<Math::Matrix4>& modelSpace, const Math::Vec3& feet, const float yaw,
                            const std::uint32_t socketNode, const Math::Matrix4& grip) {
    return Math::Multiply(Math::Multiply(BodyToWorld(rig, feet, yaw), modelSpace[socketNode]), grip);
}

} // namespace object_fps_pvp::character
