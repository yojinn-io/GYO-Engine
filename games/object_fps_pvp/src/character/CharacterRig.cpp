#include "object_fps_pvp/character/CharacterRig.hpp"

#include "data/FieldTable.hpp"
#include "data/JsonFields.hpp"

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
namespace IO = GYO::Engine::IO;

namespace {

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

// The bones of the model, by node: the nodes a skin moves, and those between two of them (one with no vertex of its own
// still carries what hangs from it).
std::vector<bool> BonesOf(const Model::ModelData& model) {
    std::vector<bool> joints(model.nodes.size(), false);
    for (const Model::Skin& skin : model.skins) {
        for (const std::uint32_t joint : skin.joints) joints[joint] = true;
    }
    std::vector<bool> bones = joints;
    for (std::uint32_t joint = 0; joint < joints.size(); ++joint) {
        if (!joints[joint]) continue;
        std::uint32_t above = model.nodes[joint].parent;
        while (above != Model::kNoParent && !joints[above]) above = model.nodes[above].parent;
        if (above == Model::kNoParent) continue;
        for (std::uint32_t between = model.nodes[joint].parent; between != above; between = model.nodes[between].parent) bones[between] = true;
    }
    return bones;
}

// How much larger the body is than the skeleton its clips were made on. 1 when the bones both have stand at the same
// places at rest; else the ratio of the heights of the first such bone, in the body's order, that is off the ground in both.
// No bone is known by its name: skeletons call their hips differently. nullopt: no such bone.
std::optional<float> LibraryScale(const Model::ModelData& library, const Model::ModelData& body) {
    // The same pose, but for what an exporter rounds off.
    constexpr float kSamePlace = 1e-4F;
    // Lower, a root on the ground: how much larger one is does not show in it.
    constexpr float kOffGround = 0.01F;
    const std::vector<bool> bones = BonesOf(body);
    const std::vector<Math::Matrix4> from = RestNodes(library), to = RestNodes(body);
    const auto at = [](const Math::Matrix4& m) { return Math::Vec3{m.values[12], m.values[13], m.values[14]}; };
    bool shared = false, same = true;
    std::optional<float> scale;
    for (std::size_t i = 0; i < body.nodes.size(); ++i) {
        if (!bones[i]) continue;
        const std::optional<std::uint32_t> source = library.FindNode(body.nodes[i].name);
        if (!source) continue;
        shared = true;
        const Math::Vec3 a = at(from[*source]), b = at(to[i]);
        same = same && Math::Length(b - a) <= kSamePlace;
        if (!scale && a.y > kOffGround && b.y > kOffGround) scale = b.y / a.y;
    }
    return shared && same ? 1.0F : scale;
}

// The clips the profile and the presentation's gait name, each retargeted onto the body once: each library read once and
// bound to the body by node name with the character's animation_binding.
class ClipPool final {
public:
    ClipPool(IO::FS::NativeFileSystem& fs, const std::string& root, const std::map<std::string, CatalogEntry>& catalog,
             const Model::ModelData& body, LibraryRules rules, std::vector<Model::AnimationClip>& clips)
        : fs_(fs), root_(root), catalog_(catalog), body_(body), rules_(std::move(rules)), clips_(clips) {}

    // The pool index of a clip, retargeting it the first time.
    std::uint32_t Index(const sim::ClipRef& ref) {
        const auto key = std::make_pair(ref.model, ref.clip);
        if (const auto found = indices_.find(key); found != indices_.end()) return found->second;
        const Library& library = LibraryOf(ref.model);
        const auto clip = library.model.FindClip(ref.clip);
        if (!clip) throw std::runtime_error("the animation library '" + ref.model + "' has no clip '" + ref.clip + "'");
        auto retargeted = Model::Retarget(library.model.nodes, body_.nodes, library.model.clips[*clip], library.binding.bindings, library.binding.settings);
        if (!retargeted) throw std::runtime_error("retargeting '" + ref.clip + "': " + Base::Describe(retargeted.error()));
        clips_.push_back(std::move(*retargeted));
        const auto index = static_cast<std::uint32_t>(clips_.size() - 1);
        indices_.emplace(key, index);
        return index;
    }

private:
    struct Library final {
        Model::ModelData model;
        LibraryBinding binding;
    };

    const Library& LibraryOf(const std::string& id) {
        if (const auto found = libraries_.find(id); found != libraries_.end()) return found->second;
        Library library{LoadFbx(fs_, root_, catalog_, id), {}};
        std::string error;
        auto binding = BindLibrary(library.model, body_, rules_, error);
        if (!binding) throw std::runtime_error("the animation library '" + id + "' (" + catalog_.at(id).path + "): " + error);
        library.binding = std::move(*binding);
        return libraries_.emplace(id, std::move(library)).first->second;
    }

    IO::FS::NativeFileSystem& fs_;
    const std::string& root_;
    const std::map<std::string, CatalogEntry>& catalog_;
    const Model::ModelData& body_;
    const LibraryRules rules_;
    std::vector<Model::AnimationClip>& clips_;
    std::map<std::string, Library> libraries_;
    std::map<std::pair<std::string, std::string>, std::uint32_t> indices_;
};

// The player's state the profile picks by: each dimension, its values, and which of them a player's values mean.
struct StateDimension final {
    std::string_view name;
    std::vector<std::string_view> values;
    std::size_t (*of)(const sim::ProfileValues&);
};
const std::vector<StateDimension>& StateDimensions() {
    using V = sim::ProfileValues;
    static const std::vector<StateDimension> table{
        {"life", {"alive", "dead"}, [](const V& v) -> std::size_t { return v.dead ? 1 : 0; }},
        {"jump", {"none", "start", "airborne", "land"},
         [](const V& v) -> std::size_t {
             switch (v.jump) {
             case sim::JumpPhase::Grounded: return 0;
             case sim::JumpPhase::Start: return 1;
             case sim::JumpPhase::Airborne: return 2;
             case sim::JumpPhase::Land: return 3;
             }
             GYO_UNREACHABLE();
         }},
        {"stance", {"stand", "crouch"}, [](const V& v) -> std::size_t { return v.crouched ? 1 : 0; }},
        {"reloading", {"no", "yes"}, [](const V& v) -> std::size_t { return v.reloading ? 1 : 0; }},
        {"firing", {"no", "yes"}, [](const V& v) -> std::size_t { return v.firing ? 1 : 0; }},
    };
    return table;
}
// The dimension of the hit: its values are the character's parts' (ProfileSlots::hit).
constexpr std::string_view kHit = "hit";
constexpr std::string_view kNoHit = "none";
constexpr std::string_view kAnyPart = "any";
// The dimensions of what a player holds (by holding, not by name: their values are the weapons').
constexpr std::string_view kEquipment = "equipment";
constexpr std::string_view kWeapon = "weapon";
// The parameters and clocks, each the profile's name and the player's value.
constexpr std::pair<std::string_view, float sim::ProfileValues::*> kParams[] = {
    {"move", &sim::ProfileValues::move},
    {"run", &sim::ProfileValues::run},
    {"aim", &sim::ProfileValues::aim},
    {"lowered", &sim::ProfileValues::lowered},
};
constexpr std::pair<std::string_view, double sim::ProfileValues::*> kClocks[] = {
    {"life", &sim::ProfileValues::lifeElapsedSeconds},
    {"death", &sim::ProfileValues::deathSeconds},
    {"gait", &sim::ProfileValues::gaitCycles},
    {"jump_start", &sim::ProfileValues::jumpStartProgress},
    {"jump_air", &sim::ProfileValues::jumpAirSeconds},
    {"jump_land", &sim::ProfileValues::jumpLandProgress},
    {"hit", &sim::ProfileValues::hitProgress},
    {"reload", &sim::ProfileValues::reloadProgress},
    {"shot", &sim::ProfileValues::shotProgress},
};
constexpr std::string_view kShotVariant = "shot";

// Where the game's values go in the profile (ProfileSlots). Throws for a name the profile lacks, and for a dimension,
// parameter, clock or variant the game does not give (the profile needs a value for each, every step), naming it.
// parts: the character's; equipment and weapon: those dimensions' values by holding.
ProfileSlots FindSlots(const Animation::CompiledProfile& profile, const sim::BodyParts& parts, const std::vector<std::string>& equipment,
                       const std::vector<std::string>& weapon) {
    const auto missing = [](const std::string_view what, const std::string_view name) {
        return std::runtime_error("animation_profile.json: no " + std::string(what) + " '" + std::string(name) + "'");
    };
    const auto dimension = [&](const std::string_view name, const auto& values) {
        ProfileSlots::Dimension slot;
        const auto id = Animation::FindDimension(profile, name);
        if (!id) throw missing("dimension", name);
        slot.id = *id;
        for (const std::string_view value : values) {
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
    for (const StateDimension& state : StateDimensions()) slots.states.push_back(dimension(state.name, state.values));
    std::vector<std::string_view> hits{kNoHit};
    const auto hitDimension = Animation::FindDimension(profile, kHit);
    for (const sim::BodyPart& part : parts.list) {
        if (part.name == kNoHit) throw std::runtime_error("character.json: a part is named '" + part.name + "', the profile's word for no hit");
        hits.push_back(hitDimension && Animation::FindValue(profile, *hitDimension, part.name) ? std::string_view(part.name) : kAnyPart);
    }
    hits.push_back(kAnyPart);
    slots.hit = dimension(kHit, hits);
    slots.equipment = dimension(kEquipment, equipment);
    slots.weapon = dimension(kWeapon, weapon);
    for (const auto& [name, value] : kParams) slots.params.push_back(param(name));
    for (const auto& [name, value] : kClocks) slots.clocks.push_back(clock(name));
    const auto shot = Animation::FindVariant(profile, kShotVariant);
    if (!shot) throw missing("variant", kShotVariant);
    slots.shotClip = *shot;
    // Each name the profile declares has a value from the game: one it does not give would stay at its default.
    const auto given = [](const std::string_view what, const std::string& name, const bool gives) {
        if (!gives) throw std::runtime_error("animation_profile.json: " + std::string(what) + " '" + name + "' the game does not give");
    };
    const auto named = [](const auto& table, const std::string& name) {
        return std::any_of(std::begin(table), std::end(table), [&name](const auto& entry) { return entry.first == name; });
    };
    for (const Animation::CompiledDimension& declared : profile.dimensions) {
        const bool state = std::any_of(StateDimensions().begin(), StateDimensions().end(),
                                       [&declared](const StateDimension& entry) { return entry.name == declared.name; });
        given("dimension", declared.name, state || declared.name == kHit || declared.name == kEquipment || declared.name == kWeapon);
        if (declared.name != kHit) continue;
        // A part's name misspelt would play the clip of any part.
        for (const std::string& value : declared.values) {
            given("hit", value, value == kNoHit || value == kAnyPart || parts.Named(value) != sim::HitPart::None);
        }
    }
    for (const std::string& declared : profile.params) given("param", declared, named(kParams, declared));
    for (const std::string& declared : profile.clocks) given("clock", declared, named(kClocks, declared));
    for (const std::string& declared : profile.variants) given("variant", declared, declared == kShotVariant);
    return slots;
}

std::uint32_t NodeOf(const Model::ModelData& model, const std::string& name, const std::string_view what) {
    const auto found = model.FindNode(name);
    if (!found) throw std::runtime_error(std::string{what} + ": the body has no node '" + name + "'");
    return *found;
}

// The model's height and lowest point in its rest pose, skinned as render skins it (model.zh-Hant.md 2.1).
void RestBounds(const Model::ModelData& model, float& minimum, float& maximum) {
    const std::vector<Math::Matrix4> nodes = RestNodes(model);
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

} // namespace

std::vector<Math::Matrix4> RestNodes(const Model::ModelData& model) {
    std::vector<Model::LocalTransform> rest(model.nodes.size());
    Model::RestPose(model.nodes, rest);
    std::vector<Math::Matrix4> nodes(model.nodes.size());
    Model::ComputeModelSpace(model.nodes, rest, nodes);
    return nodes;
}

std::optional<LibraryBinding> BindLibrary(const Model::ModelData& library, const Model::ModelData& body, const LibraryRules& rules,
                                          std::string& error) {
    error.clear();
    auto bound = Model::BindByName(library.nodes, body.nodes);
    if (!bound) {
        error = "binding the nodes: " + Base::Describe(bound.error());
        return std::nullopt;
    }
    LibraryBinding binding;
    for (const Model::JointBinding& b : bound->bindings) {
        if (std::find(rules.ignored.begin(), rules.ignored.end(), library.nodes[b.source].name) == rules.ignored.end()) binding.bindings.push_back(b);
    }
    std::vector<std::string> still;
    if (rules.unanimated) {
        still = *rules.unanimated;
    } else {
        const std::vector<bool> bones = BonesOf(body);
        for (std::size_t i = 0; i < bones.size(); ++i) {
            if (!bones[i]) still.push_back(body.nodes[i].name);
        }
    }
    // Every body node the library animates, or one that may stay still (a library of another skeleton stops here instead
    // of leaving the body still).
    Model::NameBinding kept;
    kept.bindings = binding.bindings;
    if (auto covered = AnimationModel::CheckCoverage(kept, body.nodes, still); !covered) {
        error = "the nodes: " + Base::Describe(covered.error());
        return std::nullopt;
    }
    const std::optional<float> scale = rules.translationScale ? rules.translationScale : LibraryScale(library, body);
    if (!scale) {
        error = "it and the body share no bone off the ground: how much larger one is cannot be told";
        return std::nullopt;
    }
    binding.settings.translationScale = *scale;
    return binding;
}

std::optional<CharacterRig> LoadCharacterRig(const std::string& root, const CharacterDefinition& kind, const std::string_view characterText,
                                             const std::vector<sim::WeaponDefinition>& weapons, data::FileRefusal& refusal) {
    return data::ReadOrRefuse(refusal.what, [&] {
        // A weapon does not go with this kind: that is wrong in the weapon's file.
        const auto refuse = [&refusal](const sim::WeaponDefinition& weapon, const std::string& member, const std::string& value, const std::string& why) {
            refusal.path = "weapons/" + weapon.path;
            throw data::FieldRefused("third_person." + member, "third_person " + member + " '" + value + "'" + why);
        };
        std::string error;
        IO::FS::NativeFileSystem fs;
        const std::string dir = root + "/characters/" + kind.name + "/";
        CharacterRig rig;
        const std::map<std::string, CatalogEntry> catalog = ReadCatalog(fs, root);
        // character.json: the body model, and how the clips are carried over.
        const auto characterDocument = data::ParseDocument(characterText);
        const auto character = data::AsObject(characterDocument.Root(), "character.json");
        rig.bodyAssetId = data::String(data::Member(character, "model_asset_id"), "model_asset_id");
        auto body = std::make_shared<Model::ModelData>(LoadFbx(fs, root, catalog, rig.bodyAssetId));
        const auto binding = data::AsObject(data::Member(character, "animation_binding"), "animation_binding");
        LibraryRules binds;
        if (data::HasMember(binding, "translation_scale")) {
            binds.translationScale = static_cast<float>(data::Number(data::Member(binding, "translation_scale"), "translation_scale"));
        }
        const auto names = [&binding](const std::string_view key, const std::string_view what) {
            std::vector<std::string> list;
            const auto array = data::Member(binding, key).AsArray();
            if (!array) throw std::runtime_error("character.json: animation_binding." + std::string(key) + " is not an array");
            for (const auto item : array.value()) list.push_back(data::String(item, what));
            return list;
        };
        if (data::HasMember(binding, "ignored_source_nodes")) binds.ignored = names("ignored_source_nodes", "an ignored node");
        if (data::HasMember(binding, "unanimated_nodes")) binds.unanimated = names("unanimated_nodes", "an unanimated node");
        ClipPool pool(fs, root, catalog, *body, std::move(binds), rig.clips);
        // presentation.json: the rules; its gait's clips set the cycle distances.
        auto presentation = sim::ParsePresentation(ReadText(fs, dir + "presentation.json"), error);
        if (!presentation) throw std::runtime_error("presentation.json: " + error);
        rig.presentation = *presentation;
        const auto gaitSeconds = [&pool, &rig](const sim::ClipRef& clip, const std::string& what) {
            try {
                return static_cast<double>(rig.clips[pool.Index(clip)].duration);
            } catch (const std::exception& e) {
                throw std::runtime_error("presentation.json: locomotion." + what + ": " + e.what());
            }
        };
        rig.rules = sim::MakeAnimationRules(*presentation, gaitSeconds(presentation->walkClip, "walk"), gaitSeconds(presentation->jogClip, "jog"));
        // The animation profile, with each weapon's own rules joined for it alone (scoped to its hold and to the
        // weapon: more specific than the hold's rules), bound to the body, the pool and the masks. By what a player
        // holds (sim::AnimationInput::holding: 0 no weapon, w + 1 weapon w): the equipment, none without a weapon or a
        // weapon's third_person, else its hold; the weapon, none unless it has rules of its own; the shot's span, a
        // weapon's third_person's, else the presentation's.
        auto profile = Animation::ParseProfile(CatalogText(fs, root, catalog, data::String(data::Member(character, "animation_profile_asset_id"),
                                                                                             "animation_profile_asset_id")));
        if (!profile) throw std::runtime_error("animation_profile.json: " + Base::Describe(profile.error()));
        std::vector<Animation::RulesDocument> owned(weapons.size());
        std::vector<Animation::Fragment> fragments;
        std::vector<std::string> equipmentValues{"none"};
        std::vector<std::string> weaponValues{"none"};
        rig.rules.shotSecondsByHolding = {rig.rules.shotSeconds};
        for (std::size_t w = 0; w < weapons.size(); ++w) {
            const sim::WeaponDefinition& weapon = weapons[w];
            equipmentValues.push_back(weapon.thirdPerson ? weapon.thirdPerson->hold : "none");
            const bool ownRules = weapon.thirdPerson && weapon.thirdPerson->rules;
            weaponValues.push_back(ownRules ? weapon.path : "none");
            rig.rules.shotSecondsByHolding.push_back(weapon.thirdPerson && weapon.thirdPerson->shotSeconds ? *weapon.thirdPerson->shotSeconds
                                                                                                           : rig.rules.shotSeconds);
            if (!ownRules) continue;
            const auto refuseRules = [&](const std::string& why) { refuse(weapon, "rules", *weapon.thirdPerson->rules, ": " + why); };
            std::string text;
            try {
                text = CatalogText(fs, root, catalog, *weapon.thirdPerson->rules);
            } catch (const std::exception& e) {
                refuseRules(e.what());
            }
            auto read = Animation::ParseRules(text);
            if (!read) refuseRules(Base::Describe(read.error()));
            owned[w] = std::move(*read);
            // Its clips in the pool now, before the profile joins them: a library or a clip the models do not have is
            // named with the weapon.
            try {
                const auto put = [&pool](const Animation::ClipName& name) { pool.Index(sim::ClipRef{name.library, name.clip}); };
                for (const Animation::RuleSpec& rule : owned[w].rules) {
                    for (const Animation::ClipName& name : rule.source.clips) put(name);
                    for (const Animation::BlendPoint& point : rule.source.points) put(point.clip);
                    if (rule.reference && rule.reference->kind == Animation::ReferenceKind::ClipAt) put(rule.reference->clip);
                }
            } catch (const std::exception& e) {
                refuseRules(e.what());
            }
            fragments.push_back({&owned[w], {{"equipment", weapon.thirdPerson->hold}, {"weapon", weapon.path}}, weapon.path + "/"});
        }
        auto compiled = Animation::Compile(*profile, fragments);
        if (!compiled) throw std::runtime_error("animation_profile.json: " + Base::Describe(compiled.error()));
        rig.profile = std::move(*compiled);
        // Each hold a value of the profile's equipment (its own, or one a weapon's rules add).
        if (const auto equipment = Animation::FindDimension(rig.profile, kEquipment)) {
            for (const sim::WeaponDefinition& weapon : weapons) {
                if (weapon.thirdPerson && !Animation::FindValue(rig.profile, *equipment, weapon.thirdPerson->hold)) {
                    refuse(weapon, "hold", weapon.thirdPerson->hold, " is no equipment of animation_profile.json");
                }
            }
        }
        rig.slots = FindSlots(rig.profile, kind.parts, equipmentValues, weaponValues);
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
        for (const auto& [socket, node] : presentation->sockets) {
            rig.sockets.emplace_back(socket, NodeOf(*body, node, "socket '" + socket + "' node"));
        }
        // The body's height over the model's.
        float minimum = 0, maximum = 0;
        RestBounds(*body, minimum, maximum);
        if (!(maximum - minimum > 1e-3F)) throw std::runtime_error("the body model has no usable height");
        rig.scale = kind.bodySize.height / (maximum - minimum);
        rig.anchor = {0.0F, minimum, 0.0F};
        rig.body = std::move(body);
        return rig;
    });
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
    for (std::size_t d = 0; d < slots.states.size(); ++d) put(slots.states[d], StateDimensions()[d].of(v));
    put(slots.hit, std::min(static_cast<std::size_t>(v.hit), slots.hit.values.size() - 1));
    put(slots.equipment, v.holding);
    put(slots.weapon, v.holding);
    for (std::size_t p = 0; p < slots.params.size(); ++p) poser.params[static_cast<std::size_t>(slots.params[p])] = v.*kParams[p].second;
    for (std::size_t c = 0; c < slots.clocks.size(); ++c) poser.clocks[static_cast<std::size_t>(slots.clocks[c])] = v.*kClocks[c].second;
    poser.variants[static_cast<std::size_t>(slots.shotClip)] = v.shotClip;
    if (fades.layers.empty()) fades = Animation::MakeFades(rig.profile, kFadesPerLayer);
    Animation::Resolve(rig.profile, Animation::ResolveInput{input.seconds, poser.values, poser.params, poser.clocks, poser.variants}, fades,
                       poser.plan);
    return poser.plan;
}

BodyPoser& PoserFor(KeptPoser& kept, const std::shared_ptr<const CharacterRig>& rig) {
    GYO_ASSERT(rig != nullptr);
    if (kept.rig != rig) {
        kept.poser = MakeBodyPoser(*rig);
        kept.rig = rig;
    }
    return kept.poser;
}

const Animation::PlaybackPlan& AnimateBody(const CharacterRig& rig, sim::Locomotion& locomotion, Animation::LayerFades& fades,
                                           const sim::AnimationInput& input, BodyPoser& poser) {
    if (sim::Advance(locomotion, input, rig.rules)) fades = {};
    return ResolveBody(rig, locomotion, input, fades, poser);
}

void PoseBody(const CharacterRig& rig, BodyPoser& poser, std::vector<Math::Matrix4>& modelSpace) {
    AnimationModel::Evaluate(rig.binding, rig.clips, poser.plan, rig.body->nodes, poser.local, poser.scratch);
    ModelSpace(rig, poser.local, modelSpace);
}

std::vector<Math::Matrix4> FinalDeathPose(const CharacterRig& rig) {
    sim::AnimationInput input;
    input.dead = true;
    for (const auto& clip : rig.clips) input.seconds = std::max(input.seconds, static_cast<double>(clip.duration));
    BodyPoser poser = MakeBodyPoser(rig);
    Animation::LayerFades fades;
    ResolveBody(rig, sim::Locomotion{}, input, fades, poser);
    std::vector<Math::Matrix4> modelSpace;
    PoseBody(rig, poser, modelSpace);
    return modelSpace;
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

std::vector<HitShape> PlaceHitShapes(const std::span<const HitShapeDefinition> shapes, const PosedBody* const posed, const Math::Vec3& feet,
                                     const float yaw) {
    const Math::Matrix4 entity = Math::Multiply(Math::MakeTranslation(feet), Math::MakeRotationY(yaw));
    const Math::Matrix4 world = posed != nullptr ? BodyToWorld(posed->rig, feet, yaw) : entity;
    // A point of a shape: in a node's space, or the entity's.
    const auto onBone = [&](const std::uint32_t node, const Math::Vec3& offset) {
        GYO_ASSERT(posed != nullptr && "a shape on a bone is placed from a posed body");
        return Math::TransformPoint(world, Math::TransformPoint(posed->modelSpace[node], offset));
    };
    std::vector<HitShape> placed;
    placed.reserve(shapes.size());
    for (const HitShapeDefinition& shape : shapes) {
        HitShape out;
        out.part = shape.part;
        out.radius = shape.radius;
        const bool capsule = shape.kind == HitShapeDefinition::Kind::Capsule;
        out.a = shape.bones ? onBone(shape.bones->from, shape.offset) : Math::TransformPoint(entity, shape.offset);
        out.b = !capsule ? out.a : shape.bones ? onBone(shape.bones->to, shape.offsetTo) : Math::TransformPoint(entity, shape.offsetTo);
        if (shape.kind == HitShapeDefinition::Kind::Box) {
            out.box = HitShape::Box{shape.half, Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, yaw)};
        }
        placed.push_back(out);
    }
    return placed;
}

std::vector<HitShape> PlaceHitShapes(const CharacterDefinition& kind, const std::vector<Math::Matrix4>& modelSpace, const Math::Vec3& feet,
                                     const float yaw) {
    if (!kind.rig) return PlaceHitShapes(kind.hitShapes, nullptr, feet, yaw);
    const PosedBody posed{*kind.rig, modelSpace};
    return PlaceHitShapes(kind.hitShapes, &posed, feet, yaw);
}

std::optional<std::uint32_t> SocketNode(const CharacterRig& rig, const std::string_view socket) {
    for (const auto& [name, node] : rig.sockets) {
        if (name == socket) return node;
    }
    return socket == sim::kWeaponNode ? rig.body->FindNode(socket) : std::nullopt;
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
