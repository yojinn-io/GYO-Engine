// The weapons as items in the equipment slots (inventory-i1 declaration 2, 3): the shipped content's values, what the
// content may not say, the character digest, the entry's lists (world/Carried.hpp), a weapon's own table at work
// (fire, reload, range, damage; one without a magazine), the reload taking rounds from the stacks a player carries,
// the final values (the character's health, the death rules), and what each Client is sent of the items.
#include <doctest/doctest.h>

#include "CarriedTestSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <numbers>
#include <set>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

using List = std::vector<PW::CarriedItem>;

// A lone Match of a content, on the stage given (an index into its stages): players put in by the test with the lists it
// gives, their input written directly.
struct InventoryMatch : PlayedMatch {
    explicit InventoryMatch(std::shared_ptr<const PW::GameContent> content = ShippedContent(), const std::size_t stage = 0)
        : PlayedMatch(std::move(content), 0, 0, {}, stage) {}
    void RunTo(const std::uint64_t tick) {
        while (TickOf(World()) < tick) Run(1);
    }
    const PW::ShotRecord& Shot(const K::EntityId id) { return *World().Get<PW::ShotRecord>(id); }
    // The count of the stack in a player's slot (nullopt: no stack there).
    std::optional<std::uint32_t> StackIn(const K::EntityId player, const std::uint32_t slot) {
        const K::EntityId item = PW::ItemInSlot(World(), player, slot);
        const PW::Stack* stack = item != 0 ? World().Get<PW::Stack>(item) : nullptr;
        if (stack == nullptr) return std::nullopt;
        return stack->count;
    }
};

PW::PlayerInput Input(const float yaw, const float pitch = 0.0F) {
    PW::PlayerInput input;
    input.present = 1;
    input.yaw = yaw;
    input.pitch = pitch;
    return input;
}
PW::PlayerInput Pressing(const PW::PressKey key, const float yaw, const float pitch = 0.0F) {
    PW::PlayerInput input = Input(yaw, pitch);
    input.Press(key, true);
    return input;
}
PW::PlayerInput Ready(PW::PlayerInput input) {
    input.Hold(PW::kHoldReady, true);
    return input;
}

// From the eye (1.6) at the chest (1.2) of a player `distance` ahead.
float ChestPitch(const float distance) { return -std::atan2(1.2F - 1.6F, distance); }

std::uint64_t Ticks(const double seconds) { return sim::TicksFor(seconds, static_cast<std::uint64_t>(kStep)); }

std::uint32_t ItemIndex(const std::vector<sim::ItemDefinition>& items, const std::string& id) {
    const auto found = std::find_if(items.begin(), items.end(), [&](const sim::ItemDefinition& item) { return item.id == id; });
    REQUIRE_MESSAGE(found != items.end(), id);
    return static_cast<std::uint32_t>(found - items.begin());
}

// The shipped content with a weapon added to the weapon table and an item for it (in the slot kinds given).
std::shared_ptr<PW::GameContent> WithWeapon(std::shared_ptr<PW::GameContent> content, const std::string& id, const sim::WeaponRules& rules,
                                            const std::vector<std::string>& slots = {"weapon"}) {
    sim::WeaponDefinition weapon;
    weapon.path = id + "/weapon.json";
    weapon.rules = rules;
    weapon.viewmodel = "viewmodel/" + id + ".json";
    content->weapons.push_back(weapon);
    sim::ItemDefinition item;
    item.id = id;
    item.slots = slots;
    item.weaponPath = weapon.path;
    item.weapon = static_cast<std::uint32_t>(content->weapons.size() - 1);
    content->items.push_back(item);
    // The character as LoadGameContent makes it: loaded with the weapon table, so the added weapon is a set of it.
    std::string error;
    auto characters = object_fps_pvp::character::LoadCharacters(PVP_CONTENT_ROOT, content->weapons, error);
    REQUIRE_MESSAGE(characters.has_value(), error);
    content->characters = std::move(*characters);
    content->characterDigest = PW::CharacterDigest(content->characters);
    return content;
}
// ... and an ammunition item of a caliber.
std::shared_ptr<PW::GameContent> WithAmmo(std::shared_ptr<PW::GameContent> content, const std::string& id, const std::string& caliber,
                                          const std::uint32_t stack) {
    sim::ItemDefinition item;
    item.id = id;
    item.slots = {"pocket"};
    item.stack = stack;
    item.ammoCaliber = caliber;
    content->items.push_back(item);
    return content;
}
std::shared_ptr<PW::GameContent> Shipped() { return std::make_shared<PW::GameContent>(*ShippedContent()); }

// A riveter: other damage, range, cooldown, and a magazine of three rivets.
sim::WeaponRules Riveter() {
    sim::WeaponRules rules;
    rules.shotDamage = 40'000;
    rules.maximumShotDamage = 80'000;
    rules.shotRange = 6.0F;
    rules.cooldownSeconds = 0.5;
    rules.magazine = sim::MagazineRules{3, 0.5, "rivet"};
    return rules;
}

// A weapon without a magazine.
sim::WeaponRules Knife() {
    sim::WeaponRules rules;
    rules.shotDamage = 10'000;
    rules.maximumShotDamage = 20'000;
    rules.shotRange = 100.0F;
    rules.cooldownSeconds = 0.25;
    return rules;
}

std::set<K::EntityId> HeldSet(K::World& world, const K::EntityId holder) {
    std::set<K::EntityId> set;
    if (const PW::HeldItems* held = world.Get<PW::HeldItems>(holder)) set.insert(held->begin(), held->end());
    return set;
}

// The entities of a World whose ItemIn names the holder.
std::size_t ItemsHeldBy(K::World& world, const K::EntityId holder) {
    std::size_t count = 0;
    for (const K::EntityId id : world.Entities()) {
        const PW::ItemIn* in = world.Get<PW::ItemIn>(id);
        count += in != nullptr && in->holder == holder ? 1 : 0;
    }
    return count;
}

const std::string kShippedSlots =
    R"("equipment_slots": [{"name": "primary", "kind": "weapon"}, {"name": "secondary", "kind": "weapon"},)"
    R"( {"name": "pocket_1", "kind": "pocket"}, {"name": "pocket_2", "kind": "pocket"}, {"name": "pocket_3", "kind": "pocket"},)"
    R"( {"name": "pocket_4", "kind": "pocket"}, {"name": "backpack", "kind": "backpack"}, {"name": "quick", "kind": "quick"}])";
// A character's health of the shipped four parts, with these permilles (the arm's as shipped).
std::string HealthOf(const std::string& maximum, const std::string& head, const std::string& body, const std::string& leg) {
    return R"("health": {"maximum_hp": )" + maximum + R"(, "parts": [{"name": "body", "permille": )" + body + R"(, "rank": 2}, {"name": "head", "permille": )" + head +
           R"(, "rank": 3, "critical": true}, {"name": "leg", "permille": )" + leg + R"(, "rank": 1},)" +
           R"( {"name": "arm", "permille": 1000, "rank": 1}]})";
}
const std::string kShippedHealth = HealthOf("100", "2000", "1000", "750");

// The folder's character.json with its equipment slots and health replaced by the text given.
void CharacterTail(const ContentFolder& folder, const std::string& tail) {
    const std::string text = ContentFolder::ReadText(std::filesystem::path(PVP_CONTENT_ROOT) / "characters" / "player" / "character.json");
    const std::size_t at = text.find("\"equipment_slots\"");
    REQUIRE(at != std::string::npos);
    folder.Write("characters/player/character.json", text.substr(0, at) + tail + "\n}\n");
}

} // namespace

// ---- The shipped content

TEST_CASE("world: the shipped content: the weapons and items as their files say, in the tables' order; the character's health and slots; death after 3 s") {
    const PW::GameContent& content = *ContentAsShipped();
    // Each file read on its own: what the content holds is all of it, nothing of the test's (a value is its author's).
    const std::filesystem::path root = PVP_SHIPPED_ROOT;
    std::string error;
    const auto weapons = sim::ParseWeaponList(ContentFolder::ReadText(root / "weapons" / "weapons.json"), error);
    REQUIRE_MESSAGE(weapons.has_value(), error);
    REQUIRE_MESSAGE(content.weapons.size() == weapons->size(), "[pvp-shipped-weapon]");
    for (std::size_t i = 0; i < weapons->size(); ++i) {
        CAPTURE(weapons->at(i));
        auto file = sim::ParseWeapon(ContentFolder::ReadText(root / "weapons" / weapons->at(i)), error);
        REQUIRE_MESSAGE(file.has_value(), error);
        file->path = weapons->at(i);
        CHECK_MESSAGE(content.weapons[i] == *file, "[pvp-shipped-weapon]");
    }
    const auto items = sim::ParseItemList(ContentFolder::ReadText(root / "items" / "items.json"), error);
    REQUIRE_MESSAGE(items.has_value(), error);
    REQUIRE_MESSAGE(content.items.size() == items->size(), "[pvp-shipped-item]");
    for (std::size_t i = 0; i < items->size(); ++i) {
        CAPTURE(items->at(i));
        auto file = sim::ParseItem(ContentFolder::ReadText(root / "items" / items->at(i)), error);
        REQUIRE_MESSAGE(file.has_value(), error);
        REQUIRE_MESSAGE(content.items[i].weapon.has_value() == file->weaponPath.has_value(), "[pvp-shipped-item-weapon]");
        if (file->weaponPath) {
            CHECK_MESSAGE(content.weapons.at(*content.items[i].weapon).path == *file->weaponPath, "[pvp-shipped-item-weapon] resolved to the table's index");
        }
        file->weapon = content.items[i].weapon;
        // An effect it names is resolved to that effect's place in the table, by which it is given and cured.
        const auto resolve = [&](sim::NamedEffect& named) {
            CAPTURE(named.id);
            const auto found = std::ranges::find(content.effects, named.id, &sim::EffectDefinition::id);
            REQUIRE_MESSAGE(found != content.effects.end(), "[pvp-shipped-item-effect] of the table");
            named.effect = static_cast<std::uint16_t>(found - content.effects.begin());
        };
        if (file->take) {
            for (sim::GivenEffect& given : file->take->gives) resolve(given.effect);
            for (sim::NamedEffect& cured : file->take->cures) resolve(cured);
        }
        CHECK_MESSAGE(content.items[i] == *file, "[pvp-shipped-item]");
    }
    // No item gives the character's default weapon; an empty hand fires it.
    CHECK_MESSAGE(content.weapons.at(content.defaultWeapon).path == content.characters.Player().defaultWeapon, "[pvp-shipped-default-weapon] resolved to the table's index");
    CHECK_MESSAGE(content.characters.Player().stats == sim::CharacterStats{100'000}, "[pvp-shipped-health]");
    // The numbers are exchanged and recorded: the body 1, the head 2, the leg 3, the arm 4. None has HP of its own.
    const auto number = [&](const std::string_view name) { return static_cast<int>(content.characters.Player().parts.Named(name)); };
    CHECK_MESSAGE(number("body") == 1, "[lt-part-number]");
    CHECK_MESSAGE(number("head") == 2, "[lt-part-number]");
    CHECK_MESSAGE(number("leg") == 3, "[lt-part-number]");
    CHECK_MESSAGE(number("arm") == 4, "[lt-part-number]");
    CHECK_MESSAGE(content.characters.Player().parts.Find(sim::HitPart{2}) == &content.characters.Player().parts.list[1], "[lt-part-number]");
    CHECK_MESSAGE(content.characters.Player().parts.Find(sim::HitPart::None) == nullptr, "[lt-part-number] no part");
    CHECK_MESSAGE(content.characters.Player().parts == (sim::BodyParts{{{.name = "body", .permille = 1000, .rank = 2},
                                                               {.name = "head", .permille = 2000, .rank = 3, .critical = true},
                                                               {.name = "leg", .permille = 750, .rank = 1},
                                                               {.name = "arm", .permille = 1000, .rank = 1}}}),
                  "[pvp-shipped-health]");
    const std::vector<sim::EquipmentSlot> slots = {{"primary", "weapon", true}, {"secondary", "weapon", true}, {"pocket_1", "pocket"},
                                                   {"pocket_2", "pocket"}, {"pocket_3", "pocket"},       {"pocket_4", "pocket"},
                                                   {"backpack", "backpack", false, true}, {"pocket_5", "pocket"}, {"pocket_6", "pocket"},
                                                   {"quick", "quick"}};
    CHECK_MESSAGE(content.characters.Player().equipmentSlots == slots, "[pvp-shipped-slots] ten slots in order, each one added after those there were");
    REQUIRE_FALSE(content.rules.teamRules.empty());
    for (std::size_t index = 0; index < content.rules.teamRules.size(); ++index) {
        CAPTURE(content.rules.teamRules[index].id);
        CHECK_MESSAGE(MatchTables(content, index).death.afterSeconds == 3.0, "[pvp-shipped-death]");
    }
    CHECK_MESSAGE(content.RulesOf(PW::WorldEnd::Local, 0, 0).tables.death.afterSeconds == 3.0, "[pvp-shipped-death]");
    // A World's rules carry them.
    const PW::GameRules rules = MatchRules(content);
    CHECK_MESSAGE(rules.weapons == content.weapons, "[pvp-rules-weapons]");
    CHECK_MESSAGE(rules.items == content.items, "[pvp-rules-items]");
    CHECK_MESSAGE(rules.characters.Player().stats == content.characters.Player().stats, "[pvp-rules-stats]");
    CHECK_MESSAGE(rules.characters.Player().equipmentSlots == slots, "[pvp-rules-slots]");
    CHECK_MESSAGE(rules.defaultWeapon == content.defaultWeapon, "[pvp-rules-default-weapon]");
    CHECK_MESSAGE(rules.tables.death == MatchTables(content).death, "[pvp-rules-death]");
}

TEST_CASE("world: content whose item names a weapon not in the table, a slot kind the character lacks, another item's id or another "
          "text for a line does not load") {
    ContentFolder folder;
    const std::string nailer = ContentFolder::ReadText(folder.root / "items" / "nailer_v2" / "item.json");
    const std::string ammo = ContentFolder::ReadText(folder.root / "items" / "nail_ammo" / "item.json");
    std::string error;
    // The shipped ammunition goes in the backpack too: a kind only a container has.
    REQUIRE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-content-item-container-kind] shipped: " << error);
    const auto refused = [&](const std::string& path, const std::string& text, const std::string& named, const std::string& tag) {
        CAPTURE(text);
        const std::string before = ContentFolder::ReadText(folder.root / path);
        folder.Write(path, text);
        CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), tag << " loaded: " << text);
        CHECK_MESSAGE(error.find(named) != std::string::npos, tag << " " << error << " names " << named);
        folder.Write(path, before);
    };
    refused("items/nailer_v2/item.json", R"({"version": 6, "id": "nailer_v2", "name": {"line": "item.nailer_v2.name", "text": "N"}, "counter": {"line": "item.nailer_v2.counter", "text": "c"}, "slots": ["primary"], "weapon": "rifle/weapon.json", "ground": {"size": [0.5, 0.1, 0.2]}})",
            "items/nailer_v2/item.json: its weapon 'rifle/weapon.json' is not in weapons/weapons.json", "[pvp-content-item-weapon]");
    refused("items/nail_ammo/item.json", R"({"version": 6, "id": "nail_ammo", "name": {"line": "item.nail_ammo.name", "text": "A"}, "counter": {"line": "item.nail_ammo.counter", "text": "c"}, "slots": ["holster"], "stack": 60, "ammo": {"caliber": "nail"}, "ground": {"size": [0.5, 0.1, 0.2]}})",
            "items/nail_ammo/item.json: the character has no equipment slot of the kind 'holster', nor does any item's container", "[pvp-content-item-slot-kind]");
    refused("items/nail_ammo/item.json", R"({"version": 6, "id": "nailer_v2", "name": {"line": "item.nail_ammo.name", "text": "A"}, "counter": {"line": "item.nailer_v2.counter", "text": "c"}, "slots": ["pocket"], "stack": 60, "ground": {"size": [0.5, 0.1, 0.2]}})",
            "items/nail_ammo/item.json: another item has the id 'nailer_v2'", "[pvp-content-item-id-twice]");
    // The effects it gives and cures are the content's.
    folder.Write("effects/effects.json", R"({"version": 1, "effects": ["a.json", "b.json"]})");
    folder.Write("effects/a.json", R"({"version": 1, "id": "a", "name": {"line": "effect.a.name", "text": "A"}, "good": true, "changes": {"movement_speed": 1}})");
    folder.Write("effects/b.json", R"({"version": 1, "id": "b", "name": {"line": "effect.b.name", "text": "B"}, "good": true, "changes": {"movement_speed": 1}})");
    const auto taken = [](const std::string& take) {
        return R"({"version": 6, "id": "nail_ammo", "name": {"line": "item.nail_ammo.name", "text": "A"}, "counter": {"line": "item.nail_ammo.counter", "text": "c"}, "slots": ["pocket"], "stack": 60, "use": {"take": {"seconds": 1, "walk": 1000, )" +
               take + R"(}}, "ground": {"size": [0.5, 0.1, 0.2]}})";
    };
    refused("items/nail_ammo/item.json", taken(R"("gives": [{"effect": "a"}, {"effect": "c"}])"),
            "items/nail_ammo/item.json: its effect 'c' is not in effects/effects.json", "[pvp-use-effect]");
    refused("items/nail_ammo/item.json", taken(R"("cures": ["b", "d"])"), "items/nail_ammo/item.json: its effect 'd' is not in effects/effects.json", "[pvp-use-effect]");
    {
        folder.Write("items/nail_ammo/item.json", taken(R"("gives": [{"effect": "b"}], "cures": ["b", "a"])"));
        const auto read = PW::LoadGameContent(folder.root.string(), error);
        REQUIRE_MESSAGE(read.has_value(), error);
        const auto item = std::ranges::find(read->items, "nail_ammo", &sim::ItemDefinition::id);
        REQUIRE((item != read->items.end() && item->take));
        CHECK_MESSAGE((item->take->gives.at(0).effect.effect == std::uint16_t{1} && item->take->cures.at(0).effect == std::uint16_t{1} && item->take->cures.at(1).effect == std::uint16_t{0}), "[pvp-use-effect] by the content's list");
        folder.Write("items/nail_ammo/item.json", ammo);
    }
    // A line id names one text (focus-card declaration 3.1): another item's name, or an item's own description, with
    // the same line and another text does not load; the same line with the same text does.
    refused("items/nail_ammo/item.json",
            R"({"version": 6, "id": "nail_ammo", "name": {"line": "item.nailer_v2.name", "text": "釘"}, "counter": {"line": "item.nail_ammo.counter", "text": "c"}, "slots": ["pocket"], "stack": 60, "ground": {"size": [0.5, 0.1, 0.2]}})",
            "items/nail_ammo/item.json: the line 'item.nailer_v2.name' has another text in another place", "[pvp-content-item-line-twice]");
    refused("items/nail_ammo/item.json",
            R"({"version": 6, "id": "nail_ammo", "name": {"line": "item.nail_ammo.name", "text": "釘"}, "counter": {"line": "item.nail_ammo.counter", "text": "c"}, "description": {"line": "item.nail_ammo.name", "text": "釘の箱"}, "slots": ["pocket"], "stack": 60, "ground": {"size": [0.5, 0.1, 0.2]}})",
            "items/nail_ammo/item.json: the line 'item.nail_ammo.name' has another text in another place", "[pvp-content-item-line-twice] its own description");
    folder.Write("items/nail_ammo/item.json",
                 R"({"version": 6, "id": "nail_ammo", "name": {"line": "item.nailer_v2.name", "text": "ネイラー"}, "counter": {"line": "item.nail_ammo.counter", "text": "c"}, "slots": ["pocket"], "stack": 60, "ground": {"size": [0.5, 0.1, 0.2]}})");
    CHECK_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-content-item-line-twice] the same text: " << error);
    folder.Write("items/nail_ammo/item.json", ammo);
    // A character without slots: no item has a slot of its kind.
    CharacterTail(folder, R"("equipment_slots": [], )" + kShippedHealth);
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-content-item-slot-kind] no slots");
    CHECK_MESSAGE(error.find("the character has no equipment slot of the kind 'weapon'") != std::string::npos, "[pvp-content-item-slot-kind] " << error);
    // Restored, it loads.
    CharacterTail(folder, kShippedSlots + ", " + kShippedHealth);
    folder.Write("items/nailer_v2/item.json", nailer);
    folder.Write("items/nail_ammo/item.json", ammo);
    CHECK_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), error);
    // A kind only a container has is somewhere to go (inventory-i4-data declaration 4.1): the ammunition only in the
    // backpack loads, the container listed after it; without the backpack's slots of that kind, it does not.
    folder.Write("items/nail_ammo/item.json", R"({"version": 6, "id": "nail_ammo", "name": {"line": "item.nail_ammo.name", "text": "A"}, "counter": {"line": "item.nail_ammo.counter", "text": "c"}, "slots": ["pack"], "stack": 60, "ammo": {"caliber": "nail"}, "ground": {"size": [0.5, 0.1, 0.2]}})");
    CHECK_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-content-item-container-kind] " << error);
    const std::string pack = ContentFolder::ReadText(folder.root / "items" / "pack_basic" / "item.json");
    folder.Write("items/pack_basic/item.json", R"({"version": 6, "id": "pack_basic", "name": {"line": "item.pack_basic.name", "text": "P"}, "counter": {"line": "item.pack_basic.counter", "text": "c"}, "slots": ["backpack"], "container": [{"name": "pack_1", "kind": "pouch"}], "ground": {"size": [0.4, 0.5, 0.25]}})");
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-content-item-container-kind] no slot of the kind");
    CHECK_MESSAGE(error.find("item.json: the character has no equipment slot of the kind 'pack', nor does any item's container") != std::string::npos,
                  "[pvp-content-item-container-kind] " << error);
    folder.Write("items/pack_basic/item.json", pack);
    folder.Write("items/nail_ammo/item.json", ammo);
    CHECK_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), error);
}

// What only the shipped data keeps: the readers take a file that breaks it. No backpack in a backpack is the user's decision
// (v8-product-pvp-no-nested-packs), made by the kinds of slot its file names.
TEST_CASE("world: the shipped content: a backpack goes into no container, and every magazine has an item of its rounds") {
    const PW::GameContent& content = *ContentAsShipped();
    std::size_t packs = 0;
    for (const sim::ItemDefinition& pack : content.items) {
        if (std::find(pack.slots.begin(), pack.slots.end(), "backpack") == pack.slots.end()) continue;
        ++packs;
        CAPTURE(pack.id);
        for (const sim::ItemDefinition& holder : content.items) {
            CAPTURE(holder.id);
            CHECK_MESSAGE(std::none_of(holder.container.begin(), holder.container.end(), [&](const sim::EquipmentSlot& slot) { return sim::GoesIn(pack, slot); }),
                          "[pvp-shipped-pack-not-nested]");
        }
    }
    CHECK_MESSAGE(packs > 0U, "[pvp-shipped-pack-not-nested] a backpack is worn in the slot of the kind 'backpack'");
    for (const sim::WeaponDefinition& weapon : content.weapons) {
        if (!weapon.rules.magazine) continue;
        CAPTURE(weapon.path);
        CHECK_MESSAGE(std::any_of(content.items.begin(), content.items.end(), [&](const sim::ItemDefinition& item) { return item.ammoCaliber == weapon.rules.magazine->caliber; }),
                      "[pvp-shipped-caliber] no item is rounds of the caliber '" << weapon.rules.magazine->caliber << "': it is never reloaded");
    }
}

TEST_CASE("world: a character's default weapon is read from its file: missing, not in the table or with a magazine does not load") {
    ContentFolder folder;
    std::string error;
    const std::string shipped = ContentFolder::ReadText(folder.root / "characters" / "player" / "character.json");
    const std::string member = R"("default_weapon": "fists/weapon.json",)";
    REQUIRE(shipped.find(member) != std::string::npos);
    const auto with = [&](const std::string& text) {
        std::string changed = shipped;
        changed.replace(changed.find(member), member.size(), text);
        folder.Write("characters/player/character.json", changed);
    };
    const auto refused = [&](const std::string& text, const std::string& named) {
        CAPTURE(text);
        with(text);
        CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-default-weapon-read] loaded");
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[pvp-default-weapon-read] " << error << " names " << named);
    };
    refused("", "missing member default_weapon");
    refused(R"("default_weapon": "../fists/weapon.json",)", "default_weapon");
    refused(R"("default_weapon": "rifle/weapon.json",)", "character.json: its default_weapon 'rifle/weapon.json' is not in weapons/weapons.json");
    refused(R"("default_weapon": "nailer_v2/weapon.json",)", "character.json: its default_weapon 'nailer_v2/weapon.json' has a magazine");
    // Another weapon of the table without a magazine: the empty hand fires it.
    std::string knife = ContentFolder::ReadText(folder.root / "weapons" / "fists" / "weapon.json");
    knife.replace(knife.find(R"("shot_range": 1.5)"), std::string(R"("shot_range": 1.5)").size(), R"("shot_range": 2.5)");
    std::filesystem::create_directories(folder.root / "weapons" / "knife");
    folder.Write("weapons/knife/weapon.json", knife);
    std::string list = ContentFolder::ReadText(folder.root / "weapons" / "weapons.json");
    list.insert(list.rfind(']'), R"(, "knife/weapon.json")");
    folder.Write("weapons/weapons.json", list);
    with(R"("default_weapon": "knife/weapon.json",)");
    const auto content = PW::LoadGameContent(folder.root.string(), error);
    REQUIRE_MESSAGE(content.has_value(), error);
    const auto last = static_cast<std::uint32_t>(content->weapons.size() - 1);
    CHECK_MESSAGE(content->defaultWeapon == last, "[pvp-default-weapon-read] the table's index");
    InventoryMatch match(std::make_shared<PW::GameContent>(*content));
    const K::EntityId player = match.AddPlayer({5, 0, 3}, 0.0F, {});
    const std::optional<PW::Wielded> wielded = PW::WieldedOf(match.World(), player);
    REQUIRE(wielded.has_value());
    CHECK_MESSAGE(wielded->weapon == last, "[pvp-default-weapon-final] the character's, not the fists");
    CHECK_MESSAGE(wielded->rules.shotRange == 2.5F, "[pvp-default-weapon-final] its own reach");
    CHECK_MESSAGE(content->characterDigest != ShippedContent()->characterDigest, "[pvp-default-weapon-digest]");
}

TEST_CASE("world: a character whose health or equipment slots the reader refuses does not load; one with other values loads them") {
    ContentFolder folder;
    std::string error;
    const auto slot = [](const std::string& name, const std::string& kind) { return R"({"name": ")" + name + R"(", "kind": ")" + kind + R"("})"; };
    const auto health = [](const std::string& maximum, const std::string& head = "2000") {
        return HealthOf(maximum, head, "1000", "750");
    };
    // The health with this one part (its members after the name).
    const auto part = [](const std::string& name, const std::string& rest) {
        return kShippedSlots + R"(, "health": {"maximum_hp": 100, "parts": [{"name": ")" + name + "\"" + rest + "}]}";
    };
    const std::vector<std::pair<std::string, std::string>> refused = {
        {kShippedSlots, "missing member health"},
        {health("100"), "missing member equipment_slots"},
        {kShippedSlots + ", " + health("0"), "health.maximum_hp is not a whole number of milli-points from 1"},
        {kShippedSlots + ", " + health("0.0005"), "health.maximum_hp is not a whole number of milli-points from 1"},
        {kShippedSlots + ", " + health("100", "-1"), "health.parts.head.permille is not a whole number from 0"},
        {part("body", ""), "missing member permille"},
        {kShippedSlots + R"(, "health": {"maximum_hp": 100})", "missing member parts"},
        // A file of the version before: a member it does not know is named, no default taken for it.
        {kShippedSlots + R"(, "health": {"maximum_hp": 100, "part_permille": {"head": 2000, "body": 1000, "leg": 750}})", "health takes no 'part_permille'"},
        {kShippedSlots + R"(, "health": {"maximum_hp": 100, "parts": []})", "health.parts does not have 1 to 255 parts"},
        {part("", R"(, "permille": 1000)"), "health.parts: a name is not of 1 to 32 bytes"},
        {part(std::string(33, 'n'), R"(, "permille": 1000)"), "health.parts: a name is not of 1 to 32 bytes"},
        {part("body", R"(, "permille": 1000}, {"name": "body", "permille": 1)"), "health.parts has two parts 'body'"},
        {part("body", R"(, "permille": 1000, "rank": -1)"), "health.parts.body.rank is not a whole number from 0"},
        {part("body", R"(, "permille": 1000, "maximum_hp": 0)"), "health.parts.body.maximum_hp is not a whole number of milli-points from 1"},
        {part("body", R"(, "permille": 1000, "lethal": true)"), "health.parts.body is lethal without a maximum_hp of its own"},
        {part("body", R"(, "permille": 1000, "armour": 1)"), "takes no 'armour'"},
        // The hit shapes name a part the list lacks.
        {part("body", R"(, "permille": 1000}, {"name": "head", "permille": 2000)"), "hitbox.json: the character has no part 'arm'"},
        {R"("equipment_slots": {}, )" + kShippedHealth, "equipment_slots is not an array"},
        {R"("equipment_slots": [)" + slot("", "primary") + "], " + kShippedHealth, "an equipment slot's name or kind is not 1 to 32 bytes"},
        {R"("equipment_slots": [)" + slot(std::string(33, 'n'), "primary") + "], " + kShippedHealth,
         "an equipment slot's name or kind is not 1 to 32 bytes"},
        {R"("equipment_slots": [)" + slot("primary", "") + "], " + kShippedHealth, "an equipment slot's name or kind is not 1 to 32 bytes"},
        {R"("equipment_slots": [)" + slot("primary", "primary") + ", " + slot("primary", "pocket") + "], " + kShippedHealth,
         "two equipment slots are named 'primary'"},
        // One reader with the containers' slots (inventory-i4-data declaration 4.1): a member it does not know is named.
        {R"("equipment_slots": [{"name": "primary", "kind": "primary", "size": 1}], )" + kShippedHealth, "size"},
        {R"("equipment_slots": [{"name": "primary", "kind": "primary", "wield": 1}], )" + kShippedHealth, "an equipment slot's wield"},
        {R"("equipment_slots": [{"name": "primary", "kind": "primary", "wear": 1}], )" + kShippedHealth, "an equipment slot's wear"},
    };
    for (const auto& pair : refused) {
        const std::string& tail = pair.first;
        const std::string& named = pair.second;
        CAPTURE(tail);
        CharacterTail(folder, tail);
        CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-character-health-slots-refused] " << tail);
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[pvp-character-health-slots-refused] " << error << " names " << named);
    }
    // Names of 32 bytes; other health values: read as given, and another character digest. (The shipped items need a
    // slot of each of their kinds: the guns a weapon one, the backpack a backpack one, the bandage a quick one.)
    const std::string longest(32, 'n');
    CharacterTail(folder, R"("equipment_slots": [)" + slot("primary", "weapon") + ", " + slot("secondary", "weapon") + ", " + slot(longest, "pocket") + ", " +
                              slot("backpack", "backpack") + ", " + slot("quick", "quick") + R"(], )" +
                              HealthOf("80", "1500", "900", "600"));
    const auto other = PW::LoadGameContent(folder.root.string(), error);
    REQUIRE_MESSAGE(other.has_value(), error);
    CHECK_MESSAGE(other->characters.Player().stats == sim::CharacterStats{80'000}, "[pvp-character-health-read]");
    CHECK_MESSAGE(other->characters.Player().parts == (sim::BodyParts{{{.name = "body", .permille = 900, .rank = 2},
                                                              {.name = "head", .permille = 1500, .rank = 3, .critical = true},
                                                              {.name = "leg", .permille = 600, .rank = 1},
                                                              {.name = "arm", .permille = 1000, .rank = 1}}}),
                  "[pvp-character-health-read]");
    CHECK_MESSAGE(other->characters.Player().equipmentSlots ==
                      (std::vector<sim::EquipmentSlot>{{"primary", "weapon"}, {"secondary", "weapon"}, {longest, "pocket"}, {"backpack", "backpack"}, {"quick", "quick"}}),
                  "[pvp-character-slots-read]");
    CHECK(other->characterDigest != ShippedContent()->characterDigest);
}

TEST_CASE("world: the character digest follows each health value and the equipment slots' count, names and kinds") {
    const auto& shipped = ShippedContent()->characters;
    const std::uint64_t base = PW::CharacterDigest(shipped);
    const auto changed = [&](const auto& change) {
        object_fps_pvp::character::CharacterTable characters = shipped;
        change(characters.kinds[characters.player]);
        return PW::CharacterDigest(characters);
    };
    CHECK_MESSAGE(changed([](auto& kind) { kind.stats.maximumHp += 1; }) != base, "[pvp-character-digest-health] maximum HP");
    CHECK_MESSAGE(changed([](auto& kind) { PartOf(kind, "head").permille += 1; }) != base, "[pvp-character-digest-health] head");
    CHECK_MESSAGE(changed([](auto& kind) { PartOf(kind, "body").permille += 1; }) != base, "[pvp-character-digest-health] body");
    CHECK_MESSAGE(changed([](auto& kind) { PartOf(kind, "leg").permille += 1; }) != base, "[pvp-character-digest-health] leg");
    CHECK_MESSAGE(changed([](auto& kind) { PartOf(kind, "leg").name = "tail"; }) != base, "[lt-digest-part] a part's name");
    CHECK_MESSAGE(changed([](auto& kind) { PartOf(kind, "leg").rank += 1; }) != base, "[lt-digest-part] a part's rank");
    CHECK_MESSAGE(changed([](auto& kind) { PartOf(kind, "leg").blocks = false; }) != base, "[lt-digest-part] whether a part blocks");
    CHECK_MESSAGE(changed([](auto& kind) { PartOf(kind, "leg").critical = true; }) != base, "[lt-digest-part] a part's strong colour");
    CHECK_MESSAGE(changed([](auto& kind) { PartOf(kind, "leg").maximumHp = 1; }) != base, "[lt-digest-part] a part's own HP");
    CHECK_MESSAGE(changed([](auto& kind) { PartOf(kind, "leg").lethal = true; }) != base, "[lt-digest-part] a part's end kills");
    CHECK_MESSAGE(changed([](auto& kind) { std::swap(kind.parts.list[0], kind.parts.list[2]); }) != base, "[lt-digest-part] the parts' order: their numbers");
    CHECK_MESSAGE(changed([](auto& kind) { kind.equipmentSlots.pop_back(); }) != base, "[pvp-character-digest-slots] the slots' count");
    CHECK_MESSAGE(changed([](auto& kind) { kind.equipmentSlots.back().name = "pocket_9"; }) != base, "[pvp-character-digest-slots] a slot's name");
    CHECK_MESSAGE(changed([](auto& kind) { kind.equipmentSlots.back().kind = "holster"; }) != base, "[pvp-character-digest-slots] a slot's kind");
    CHECK_MESSAGE(changed([](auto& kind) { kind.equipmentSlots.back().wield = true; }) != base, "[pvp-character-digest-slots] whether a slot wields");
    CHECK_MESSAGE(changed([](auto& kind) { kind.equipmentSlots.back().wear = true; }) != base, "[pvp-character-digest-slots] whether what is in a slot is worn");
    CHECK_MESSAGE(changed([](auto& kind) { std::swap(kind.equipmentSlots[0], kind.equipmentSlots[1]); }) != base,
                  "[pvp-character-digest-slots] the slots' order");
}

// ---- The entry

TEST_CASE("world: the entry's plan: an empty list is empty-handed; the first weapon slot is the active one") {
    const PW::GameRules rules = MatchRules(*ShippedContent());
    const PW::CarriedPlan empty = PW::PlanCarried(rules, 1, List{});
    CHECK_MESSAGE(empty.items.empty(), "[pvp-entry-empty]");
    CHECK(empty.refused.empty());
    CHECK_MESSAGE(empty.active.slot == 0U, "[pvp-entry-empty] empty-handed");
    const PW::CarriedPlan loadout = PW::PlanCarried(rules, 1, PlayerLoadout());
    CHECK(loadout.refused.empty());
    REQUIRE(loadout.items.size() == 5);
    CHECK_MESSAGE(loadout.active.slot == 1U, "[pvp-entry-active-primary]");
    const PW::PlannedItem& nailer = loadout.items[0];
    CHECK(nailer.item.definition == ItemIndex(rules.items, "nailer_v2"));
    CHECK(nailer.slot == 1U);
    CHECK(nailer.weapon);
    CHECK_MESSAGE(nailer.magazine == std::optional<PW::Magazine>{PW::Magazine{12}}, "[pvp-entry-magazine]");
    CHECK(!nailer.stack.has_value());
    for (std::size_t i = 1; i < 5; ++i) {
        CAPTURE(i);
        CHECK(loadout.items[i].item.definition == ItemIndex(rules.items, "nail_ammo"));
        CHECK_MESSAGE(loadout.items[i].slot == static_cast<std::uint32_t>(i + 2), "[pvp-entry-slot-index] pocket_n is slot n + 2");
        CHECK(!loadout.items[i].weapon);
        CHECK(!loadout.items[i].magazine.has_value());
        CHECK_MESSAGE(loadout.items[i].stack == std::optional<PW::Stack>{PW::Stack{60}}, "[pvp-entry-stack]");
    }
    // Stacks alone: no weapon, empty-handed.
    CHECK(PW::PlanCarried(rules, 1, List{{"nail_ammo", "pocket_1", 0, 1}}).active.slot == 0U);
    // A weapon only in the secondary slot: active 2; with one in the primary too (listed after it): active 1.
    PW::GameRules sidearm = rules;
    sim::ItemDefinition pistol = rules.items[ItemIndex(rules.items, "nailer_v2")];
    pistol.id = "sidearm";
    pistol.slots = {"weapon"};
    sidearm.items.push_back(pistol);
    const PW::CarriedPlan second = PW::PlanCarried(sidearm, 1, List{{"sidearm", "secondary", 12, 0}, {"nail_ammo", "pocket_1", 0, 60}});
    CHECK(second.refused.empty());
    CHECK_MESSAGE(second.active.slot == 2U, "[pvp-entry-active-secondary]");
    const PW::CarriedPlan both = PW::PlanCarried(sidearm, 1, List{{"sidearm", "secondary", 12, 0}, {"nailer_v2", "primary", 12, 0}});
    CHECK(both.refused.empty());
    CHECK_MESSAGE(both.active.slot == 1U, "[pvp-entry-active-first-slot] the slots' order, not the list's");
}

TEST_CASE("world: the entry's plan refuses each bad entry with its reason and makes the others") {
    const PW::GameRules rules = MatchRules(*ShippedContent());
    const PW::CarriedItem good{"nail_ammo", "pocket_1", 0, 60};
    const std::vector<std::pair<PW::CarriedItem, std::string>> bad = {
        {{"ghost", "primary", 0, 0}, "no item has this id"},
        {{"nail_ammo", "pocket_9", 0, 10}, "the character has no slot of this name"},
        {{"nail_ammo", "primary", 0, 10}, "the item does not go in a slot of kind 'weapon'"},
        {{"nail_ammo", "pocket_1", 0, 10}, "an earlier entry took the slot"},
        {{"nailer_v2", "primary", 13, 0}, "more rounds than the magazine holds"},
        {{"nail_ammo", "pocket_2", 1, 10}, "rounds for an item without a magazine"},
        {{"nail_ammo", "pocket_2", 0, 0}, "count is not from 1 to the item's stack"},
        {{"nail_ammo", "pocket_2", 0, 61}, "count is not from 1 to the item's stack"},
        {{"nailer_v2", "primary", 12, 1}, "count for an item that does not stack"},
    };
    for (const auto& pair : bad) {
        const PW::CarriedItem& entry = pair.first;
        const std::string& reason = pair.second;
        CAPTURE(entry.item);
        CAPTURE(entry.slot);
        CAPTURE(reason);
        const PW::CarriedPlan plan = PW::PlanCarried(rules, 7, List{good, entry, {"nailer_v2", "primary", 12, 0}});
        REQUIRE_MESSAGE(plan.refused.size() == 1, "[pvp-entry-refused] one entry refused");
        CHECK_MESSAGE(plan.refused.front() == (PW::CarriedRefusal{7, entry.item, entry.slot, reason, 1}), "[pvp-entry-refused] " << plan.refused.front().reason);
        // The others are made: the good stack and the Nailer after the bad entry.
        CHECK_MESSAGE(plan.items.size() == 2U, "[pvp-entry-others-made]");
        CHECK_MESSAGE(plan.items.front().stack == std::optional<PW::Stack>{PW::Stack{60}}, "[pvp-entry-others-made]");
        CHECK_MESSAGE(plan.active.slot == 1U, "[pvp-entry-others-made] the Nailer after it is made");
    }
    // At the edges: a magazine of 0 or of its capacity, a count of 1 or of the stack.
    const PW::CarriedPlan edges = PW::PlanCarried(rules, 7, List{{"nailer_v2", "primary", 0, 0}, {"nail_ammo", "pocket_1", 0, 1}, {"nail_ammo", "pocket_2", 0, 60}});
    CHECK_MESSAGE(edges.refused.empty(), "[pvp-entry-edges]");
    CHECK(edges.items.size() == 3);
    CHECK(PW::PlanCarried(rules, 7, List{{"nailer_v2", "primary", 12, 0}}).refused.empty());
}

TEST_CASE("world: an empty-handed player fires its default weapon: the fists' reach, damage and cooldown; no rounds; R ignored") {
    InventoryMatch match;
    const K::EntityId player = match.AddPlayer({5, 0, 3}, 0.0F, {});
    CHECK_MESSAGE(match.World().Get<PW::ActiveItem>(player)->slot == 0U, "[pvp-entry-empty]");
    CHECK(PW::HeldWeapon(match.World(), player) == 0);
    const sim::WeaponRules& fists = match.World().Resource<PW::GameRules>()->weapons.at(2).rules;
    const std::optional<PW::Wielded> wielded = PW::WieldedOf(match.World(), player);
    REQUIRE_MESSAGE(wielded.has_value(), "[pvp-default-weapon] an empty hand holds its default weapon");
    CHECK_MESSAGE(wielded->item == 0U, "[pvp-default-weapon] no item");
    CHECK_MESSAGE(wielded->state == player, "[pvp-default-weapon] its timing is on the holder");
    CHECK_MESSAGE(wielded->weapon == 2U, "[pvp-default-weapon] the fists");
    CHECK_MESSAGE(wielded->rules == fists, "[pvp-default-weapon] the fists' rules");
    match.Steer(player, Pressing(PW::kPressFire, 0.0F));
    match.Run(1);
    const std::uint64_t first = match.Shot(player).tick;
    CHECK_MESSAGE(match.Combat(player).shots == 1U, "[pvp-empty-handed-punch] a press fires the default weapon");
    CHECK_MESSAGE(first != 0U, "[pvp-empty-handed-punch] a ShotRecord");
    CHECK_MESSAGE(match.Shot(player).kind != sim::ShotHitKind::Body, "[pvp-empty-handed-punch] nobody within reach");
    CHECK_MESSAGE(match.Timing(player).nextShotTick == first + Ticks(fists.cooldownSeconds), "[pvp-empty-handed-cooldown] the fists' cooldown");
    // Pressed again within the cooldown: no punch; R: no reload (no magazine), nothing else changes.
    match.Steer(player, Pressing(PW::kPressFire, 0.0F));
    match.Run(1);
    CHECK_MESSAGE(match.Combat(player).shots == 1U, "[pvp-empty-handed-cooldown] none within the cooldown");
    match.Steer(player, Pressing(PW::kPressReload, 0.0F));
    match.Run(1);
    CHECK_MESSAGE(match.Timing(player).reloadEndTick == 0U, "[pvp-empty-handed-no-reload]");
    match.RunTo(match.Timing(player).nextShotTick);
    match.Steer(player, Pressing(PW::kPressFire, 0.0F));
    match.Run(1);
    CHECK_MESSAGE(match.Combat(player).shots == 2U, "[pvp-empty-handed-cooldown] after the cooldown");
}

TEST_CASE("world: the shot's clip is a hash of the user and its shots: the same everywhere, different between users, both in time") {
    const auto clip = [](const std::uint64_t user, const std::uint32_t shots) {
        PW::PlayerCombat combat;
        combat.shots = shots;
        return PW::ShotClipOf(PW::Owner{user}, combat) % 2U;
    };
    // The same user and shots: the same clip, whatever else the combat holds.
    PW::PlayerCombat other;
    other.shots = 4;
    other.hp = 1;
    other.lives = 9;
    other.lastShotTick = 77;
    CHECK_MESSAGE(PW::ShotClipOf(PW::Owner{11}, other) % 2U == clip(11, 4), "[pvp-shot-clip-of] the user and the shots alone");
    // The animation's input carries it.
    const sim::AnimationInput input = PW::AnimationInputOf(PW::Owner{11}, PW::PlayerBody{}, other, PW::HitLog{}, PW::HeldReload{}, 80,
                                                           static_cast<std::uint64_t>(kStep), PW::HeldChange{}, PW::HoldingOf(2U));
    CHECK_MESSAGE(input.shotClip == PW::ShotClipOf(PW::Owner{11}, other), "[pvp-shot-clip-input]");
    // Over sixty-four shots one user plays both clips; at the same shots two users do not always play the same.
    std::set<std::uint32_t> seen;
    std::uint32_t differ = 0;
    for (std::uint32_t shots = 0; shots < 64; ++shots) {
        seen.insert(clip(11, shots));
        differ += clip(11, shots) != clip(12, shots) ? 1U : 0U;
    }
    CHECK_MESSAGE(seen.size() == 2U, "[pvp-shot-clip-both] both clips in time");
    CHECK_MESSAGE(differ > 0U, "[pvp-shot-clip-user] the user is in the hash");
}

TEST_CASE("world: the shot's clip picks an animation only: two punches of the two clips hurt, reach and cool down the same") {
    // Two users whose first punch plays the two clips.
    std::uint64_t first = 0;
    std::uint64_t second = 0;
    for (std::uint64_t user = 1; second == 0; ++user) {
        PW::PlayerCombat combat;
        combat.shots = 1;
        const std::uint32_t picked = PW::ShotClipOf(PW::Owner{user}, combat) % 2U;
        if (first == 0 && picked == 0U) first = user;
        if (first != 0 && picked == 1U) second = user;
    }
    struct Punch {
        PW::ShotRecord shot;
        PW::WeaponTiming timing;
        std::uint32_t hp = 0;
        std::uint32_t clip = 0;
    };
    const auto punch = [](const std::uint64_t user, const float distance) {
        InventoryMatch match;
        const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, {});
        match.World().Insert(a, PW::Owner{user});
        const K::EntityId b = match.AddPlayer({5, 0, 3 + distance}, std::numbers::pi_v<float>);
        match.Steer(a, Pressing(PW::kPressFire, 0.0F, ChestPitch(distance)));
        match.Run(1);
        REQUIRE(match.Combat(a).shots == 1U);
        return Punch{match.Shot(a), match.Timing(a), match.Combat(b).hp,
                     PW::ShotClipOf(*match.World().Get<PW::Owner>(a), match.Combat(a)) % 2U};
    };
    for (const float distance : {1.0F, 2.5F}) {
        CAPTURE(distance);
        const Punch jab = punch(first, distance);
        const Punch cross = punch(second, distance);
        REQUIRE_MESSAGE(jab.clip != cross.clip, "[pvp-shot-clip-only] the two clips");
        CHECK_MESSAGE(jab.shot == cross.shot, "[pvp-shot-clip-only] the same ShotRecord");
        CHECK_MESSAGE(jab.timing == cross.timing, "[pvp-shot-clip-only] the same next punch");
        CHECK_MESSAGE(jab.hp == cross.hp, "[pvp-shot-clip-only] the same harm");
        if (distance < 1.5F) {
            CHECK_MESSAGE(jab.shot.kind == sim::ShotHitKind::Body, "[pvp-punch-reach] within the fists' reach");
            CHECK_MESSAGE(jab.shot.damage == 15'000U, "[pvp-punch-damage] the fists' damage on the body");
        } else {
            CHECK_MESSAGE(jab.shot.kind != sim::ShotHitKind::Body, "[pvp-punch-reach] past the fists' reach");
        }
    }
}

TEST_CASE("world: a punch on the head deals the struck player's head share of the fists, at most their maximum; a punch on the last HP kills") {
    // A at (5, 0, 3) punches B a metre ahead, from its eye (1.6) at B's head (1.68) or chest (1.3: lower, the hands on
    // its weapon are before it).
    const auto punch = [](const std::shared_ptr<const PW::GameContent>& content, const float height, const std::optional<std::uint32_t> hp) {
        InventoryMatch match(content);
        const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, {});
        const K::EntityId b = match.AddPlayer({5, 0, 4}, std::numbers::pi_v<float>);
        if (hp) match.World().GetMut<PW::PlayerCombat>(b)->hp = *hp;
        match.Run(2);
        match.Steer(a, Pressing(PW::kPressFire, 0.0F, -std::atan2(height - 1.6F, 1.0F)));
        match.Run(1);
        REQUIRE(match.Combat(a).shots == 1U);
        const PW::GameRules& rules = *match.World().Resource<PW::GameRules>();
        struct Struck {
            PW::ShotRecord shot;
            PW::PlayerCombat target;
            sim::WeaponRules fists;
            sim::BodyPart part;
        };
        const sim::BodyPart* part = rules.characters.Player().parts.Find(match.Shot(a).part);
        return Struck{match.Shot(a), match.Combat(b), rules.weapons.at(rules.defaultWeapon).rules, part != nullptr ? *part : sim::BodyPart{}};
    };
    const std::uint32_t whole = ShippedContent()->characters.Player().stats.maximumHp;
    {
        const auto head = punch(ShippedContent(), 1.68F, std::nullopt);
        REQUIRE(head.shot.kind == sim::ShotHitKind::Body);
        CHECK_MESSAGE(head.shot.part == PartNamed("head"), "[pvp-punch-head]");
        CHECK_MESSAGE(head.shot.damage == std::min(whole, sim::ShotDamage(head.fists, head.part)), "[pvp-punch-head] the struck player's head share");
        CHECK_MESSAGE(head.shot.damage > head.fists.shotDamage, "[pvp-punch-head] more than a body punch");
        CHECK_MESSAGE(head.shot.damage <= head.fists.maximumShotDamage, "[pvp-punch-cap]");
    }
    {
        // Fists of 20 points: the head's share is past their maximum (30): it deals the maximum; the chest its 20.
        ContentFolder folder;
        std::string fists = ContentFolder::ReadText(folder.root / "weapons" / "fists" / "weapon.json");
        fists.replace(fists.find(R"("shot_damage": 15)"), std::string(R"("shot_damage": 15)").size(), R"("shot_damage": 20)");
        folder.Write("weapons/fists/weapon.json", fists);
        std::string error;
        const auto content = PW::LoadGameContent(folder.root.string(), error);
        REQUIRE_MESSAGE(content.has_value(), error);
        const auto shared = std::make_shared<const PW::GameContent>(*content);
        const auto head = punch(shared, 1.68F, std::nullopt);
        REQUIRE(head.shot.part == PartNamed("head"));
        CHECK_MESSAGE(head.fists.shotDamage == 20'000U, "[pvp-punch-cap] the fists' file is read");
        CHECK_MESSAGE(head.shot.damage == head.fists.maximumShotDamage, "[pvp-punch-cap] the head's share capped at the fists' maximum");
        const auto chest = punch(shared, 1.3F, std::nullopt);
        REQUIRE(chest.shot.part == PartNamed("body"));
        CHECK_MESSAGE(chest.shot.damage == 20'000U, "[pvp-punch-cap] the body under the cap");
    }
    {
        // B has less than a punch left: the punch takes it and B dies.
        const auto last = punch(ShippedContent(), 1.3F, 10'000U);
        REQUIRE(last.shot.kind == sim::ShotHitKind::Body);
        CHECK_MESSAGE(last.shot.damage == 10'000U, "[pvp-punch-kill] at most what is left");
        CHECK_MESSAGE(last.target.hp == 0U, "[pvp-punch-kill]");
        CHECK_MESSAGE(last.target.life != sim::LifeState::Alive, "[pvp-punch-kill] the punch kills");
    }
}

TEST_CASE("world: a seated player enters with its list: the Nailer in slot 1, four stacks in slots 3 to 6, items after the player") {
    Session session(2, 4);
    session.Frames(90);
    K::World& match = session.Match();
    const PW::GameRules& rules = *match.Resource<PW::GameRules>();
    for (const std::uint64_t user : {1, 2}) {
        CAPTURE(user);
        const K::EntityId player = PlayerOf(match, user);
        REQUIRE(player != 0);
        CHECK_MESSAGE(match.Get<PW::ActiveItem>(player)->slot == 1U, "[pvp-seat-active]");
        const K::EntityId nailer = PW::ItemInSlot(match, player, 1);
        REQUIRE_MESSAGE(nailer != 0, "[pvp-seat-items] a Nailer in slot 1");
        CHECK(match.Get<PW::Item>(nailer)->definition == ItemIndex(rules.items, "nailer_v2"));
        CHECK_MESSAGE(match.Get<PW::Magazine>(nailer)->rounds == 12U, "[pvp-seat-items]");
        CHECK(match.Get<PW::WeaponTiming>(nailer) != nullptr);
        CHECK(match.Get<PW::Stack>(nailer) == nullptr);
        CHECK(PW::HeldWeapon(match, player) == nailer);
        CHECK_MESSAGE(PW::ItemInSlot(match, player, 2) == 0, "[pvp-seat-items] nothing in the secondary slot");
        for (std::uint32_t slot = 3; slot <= 6; ++slot) {
            CAPTURE(slot);
            const K::EntityId stack = PW::ItemInSlot(match, player, slot);
            REQUIRE_MESSAGE(stack != 0, "[pvp-seat-items] a stack in each pocket");
            CHECK(match.Get<PW::Item>(stack)->definition == ItemIndex(rules.items, "nail_ammo"));
            CHECK_MESSAGE(match.Get<PW::Stack>(stack)->count == 60U, "[pvp-seat-items]");
            CHECK(match.Get<PW::Magazine>(stack) == nullptr);
            CHECK(match.Get<PW::WeaponTiming>(stack) == nullptr);
        }
        const std::set<K::EntityId> held = HeldSet(match, player);
        CHECK(held.size() == 5);
        for (const K::EntityId item : held) {
            CHECK_MESSAGE(item > player, "[pvp-seat-items-after-player]");
            CHECK(match.Get<PW::ItemIn>(item)->holder == player);
        }
    }
    CHECK(match.Resource<PW::CarriedAtEntry>()->refused.empty());
}

TEST_CASE("world: a seated player's bad entries are told in CarriedAtEntry and the rest is made; a user without a list enters empty-handed") {
    std::map<std::uint64_t, std::vector<PW::CarriedItem>> carried;
    carried[1] = PlayerLoadout();
    carried[1].push_back({"nailer_v2", "backpack", 12, 0});
    carried[1].push_back({"ghost", "secondary", 0, 0});
    Session session(2, 4, 0, ShippedContent(), {}, 60, std::nullopt, nullptr, 0, {}, carried);
    session.Frames(90);
    K::World& match = session.Match();
    const PW::CarriedAtEntry& entry = *match.Resource<PW::CarriedAtEntry>();
    REQUIRE_MESSAGE(entry.refused.size() == 2, "[pvp-seat-refused]");
    CHECK_MESSAGE(entry.refused[0] == (PW::CarriedRefusal{1, "nailer_v2", "backpack", "the item does not go in a slot of kind 'backpack'", 5}),
                  "[pvp-seat-refused] " << entry.refused[0].reason);
    CHECK_MESSAGE(entry.refused[1] == (PW::CarriedRefusal{1, "ghost", "secondary", "no item has this id", 6}), "[pvp-seat-refused] " << entry.refused[1].reason);
    const K::EntityId one = PlayerOf(match, 1);
    REQUIRE(one != 0);
    CHECK_MESSAGE(HeldSet(match, one).size() == 5, "[pvp-seat-others-made]");
    CHECK(PW::ItemInSlot(match, one, 2) == 0);
    CHECK(match.Get<PW::ActiveItem>(one)->slot == 1U);
    const K::EntityId two = PlayerOf(match, 2);
    REQUIRE(two != 0);
    CHECK_MESSAGE(match.Get<PW::ActiveItem>(two)->slot == 0U, "[pvp-seat-empty-handed]");
    CHECK_MESSAGE(HeldSet(match, two).empty(), "[pvp-seat-empty-handed]");
}

// ---- A weapon's own table

TEST_CASE("world: a second weapon fires, reloads, reaches and hurts by its own table") {
    auto content = WithAmmo(WithWeapon(Shipped(), "riveter", Riveter()), "rivet_ammo", "rivet", 30);
    InventoryMatch match(content);
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, {{"riveter", "primary", 3, 0}, {"rivet_ammo", "pocket_1", 0, 30}, {"nail_ammo", "pocket_2", 0, 60}});
    const K::EntityId b = match.AddPlayer({5, 0, 8}, std::numbers::pi_v<float>);
    const std::uint32_t maximumHp = match.World().Resource<PW::GameRules>()->characters.Player().stats.maximumHp;
    // Five ahead (in its range of 6): its damage, its magazine.
    match.Steer(a, Pressing(PW::kPressFire, 0.0F, ChestPitch(5.0F)));
    match.Run(1);
    const std::uint64_t first = TickOf(match.World());
    CHECK_MESSAGE(match.Rounds(a) == 2U, "[pvp-weapon-table-magazine]");
    CHECK(match.Shot(a).kind == sim::ShotHitKind::Body);
    CHECK_MESSAGE(match.Shot(a).damage == 40'000U, "[pvp-weapon-table-damage]");
    CHECK(match.Combat(b).hp == maximumHp - 40'000);
    // Its cooldown: held, the next shot comes Ticks(0.5) steps after.
    REQUIRE(Ticks(0.5) == 32);
    match.Run(static_cast<int>(Ticks(0.5)) - 1);
    CHECK_MESSAGE(match.Combat(a).shots == 1U, "[pvp-weapon-table-cooldown] held through the cooldown");
    match.Run(1);
    CHECK_MESSAGE(match.Combat(a).shots == 2U, "[pvp-weapon-table-cooldown] the cooldown's step");
    CHECK(match.Combat(a).lastShotTick == first + Ticks(0.5));
    CHECK(match.Rounds(a) == 1U);
    match.Steer(a, Input(0.0F));
    match.Run(1);
    // Seven ahead: past its range, a miss.
    match.World().GetMut<PW::PlayerBody>(b)->feet.z = 10.0F;
    const std::uint32_t hpBefore = match.Combat(b).hp;
    match.Run(40);
    match.Steer(a, Pressing(PW::kPressFire, 0.0F, ChestPitch(7.0F)));
    match.Run(1);
    CHECK(match.Combat(a).shots == 3U);
    CHECK_MESSAGE(match.Shot(a).kind == sim::ShotHitKind::Miss, "[pvp-weapon-table-range] past its range");
    CHECK(match.Combat(b).hp == hpBefore);
    CHECK(match.Rounds(a) == 0U);
    // Its reload: its time, its rivets (not the nails).
    match.Steer(a, Pressing(PW::kPressReload, 0.0F));
    match.Run(1);
    const std::uint64_t started = TickOf(match.World());
    CHECK_MESSAGE(match.Timing(a).reloadEndTick == started + Ticks(0.5), "[pvp-weapon-table-reload-time]");
    match.Steer(a, Input(0.0F));
    match.RunTo(started + Ticks(0.5));
    CHECK_MESSAGE(match.Rounds(a) == 3U, "[pvp-weapon-table-reload] filled to its capacity");
    CHECK_MESSAGE(match.StackIn(a, 3) == std::optional<std::uint32_t>{27}, "[pvp-weapon-table-caliber] rivets taken");
    CHECK_MESSAGE(match.StackIn(a, 4) == std::optional<std::uint32_t>{60}, "[pvp-weapon-table-caliber] nails untouched");
}

TEST_CASE("world: a weapon without a magazine fires on its cooldown alone, has no Magazine, and does not reload") {
    auto content = WithWeapon(Shipped(), "knife", Knife());
    InventoryMatch match(content);
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, {{"knife", "primary", 0, 0}, {"nail_ammo", "pocket_1", 0, 60}});
    const K::EntityId knife = PW::HeldWeapon(match.World(), a);
    REQUIRE(knife != 0);
    CHECK_MESSAGE(match.World().Get<PW::Magazine>(knife) == nullptr, "[pvp-no-magazine-component]");
    CHECK(match.World().Get<PW::WeaponTiming>(knife) != nullptr);
    // Held for fourteen cooldowns and a step: fifteen shots, more than the Nailer's magazine.
    const auto cooldown = static_cast<int>(Ticks(0.25));
    match.Steer(a, Pressing(PW::kPressFire, 0.0F));
    match.Run(1 + cooldown * 14);
    CHECK_MESSAGE(match.Combat(a).shots == 15U, "[pvp-no-magazine-fires] " << match.Combat(a).shots);
    CHECK_MESSAGE(match.Timing(a).nextShotTick == match.Combat(a).lastShotTick + Ticks(0.25), "[pvp-no-magazine-cooldown]");
    match.Run(cooldown - 1);
    CHECK_MESSAGE(match.Combat(a).shots == 15U, "[pvp-no-magazine-cooldown] none inside the cooldown");
    // R starts no reload; the stack is untouched.
    match.Steer(a, Pressing(PW::kPressReload, 0.0F));
    match.Run(4);
    CHECK_MESSAGE(match.Timing(a).reloadEndTick == 0U, "[pvp-no-magazine-no-reload]");
    match.Steer(a, Input(0.0F));
    match.Run(static_cast<int>(Ticks(1.5)) + 4);
    CHECK(match.StackIn(a, 3) == std::optional<std::uint32_t>{60});
    CHECK(match.World().Get<PW::Magazine>(knife) == nullptr);
    // The entry refuses rounds for it.
    const PW::CarriedPlan plan = PW::PlanCarried(MatchRules(*content), 1, List{{"knife", "primary", 1, 0}});
    CHECK(plan.items.empty());
    REQUIRE_MESSAGE(plan.refused.size() == 1, "[pvp-no-magazine-rounds-refused]");
    CHECK_MESSAGE(plan.refused.front().reason == "rounds for an item without a magazine", "[pvp-no-magazine-rounds-refused]");
    const PW::CarriedPlan bare = PW::PlanCarried(MatchRules(*content), 1, List{{"knife", "primary", 0, 0}});
    REQUIRE(bare.items.size() == 1);
    CHECK(bare.items.front().weapon);
    CHECK_MESSAGE(!bare.items.front().magazine.has_value(), "[pvp-no-magazine-component]");
}

// ---- The reload takes rounds from the stacks

TEST_CASE("world: a reload does not start without a stack of the weapon's caliber") {
    auto content = WithAmmo(Shipped(), "rivet_ammo", "rivet", 30);
    InventoryMatch match(content);
    const K::EntityId bare = match.AddPlayer({5, 0, 3}, 0.0F, {{"nailer_v2", "primary", 0, 0}});
    const K::EntityId rivets = match.AddPlayer({7, 0, 3}, 0.0F, {{"nailer_v2", "primary", 0, 0}, {"rivet_ammo", "pocket_1", 0, 30}});
    const K::EntityId nails = match.AddPlayer({3, 0, 3}, 0.0F, {{"nailer_v2", "primary", 0, 0}, {"nail_ammo", "pocket_1", 0, 30}});
    for (const K::EntityId id : {bare, rivets, nails}) match.Steer(id, Pressing(PW::kPressReload, 0.0F));
    match.Run(1);
    const std::uint64_t pressed = TickOf(match.World());
    CHECK_MESSAGE(match.Timing(bare).reloadEndTick == 0U, "[pvp-reload-needs-rounds] no stack");
    CHECK_MESSAGE(match.Timing(rivets).reloadEndTick == 0U, "[pvp-reload-caliber] only another caliber");
    CHECK_MESSAGE(match.Timing(nails).reloadEndTick == pressed + Ticks(1.5), "[pvp-reload-needs-rounds] a stack of nails starts it");
    for (const K::EntityId id : {bare, rivets, nails}) match.Steer(id, Input(0.0F));
    match.Run(static_cast<int>(Ticks(1.5)) + 2);
    CHECK(match.Rounds(bare) == 0U);
    CHECK(match.Rounds(rivets) == 0U);
    CHECK_MESSAGE(match.StackIn(rivets, 3) == std::optional<std::uint32_t>{30}, "[pvp-reload-caliber] the rivets untouched");
    CHECK(match.Rounds(nails) == 12U);
    CHECK(match.StackIn(nails, 3) == std::optional<std::uint32_t>{18});
}

TEST_CASE("world: a reload short of rounds loads what there is; the emptied stack is gone in the same step") {
    InventoryMatch match;
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, {{"nailer_v2", "primary", 0, 0}, {"nail_ammo", "pocket_1", 0, 5}});
    const K::EntityId stack = PW::ItemInSlot(match.World(), a, 3);
    REQUIRE(stack != 0);
    match.Steer(a, Pressing(PW::kPressReload, 0.0F));
    match.Run(1);
    const std::uint64_t end = match.Timing(a).reloadEndTick;
    REQUIRE(end == TickOf(match.World()) + Ticks(1.5));
    match.Steer(a, Input(0.0F));
    match.RunTo(end - 1);
    CHECK(match.Rounds(a) == 0U);
    REQUIRE(match.World().Alive(stack));
    CHECK(match.World().Get<PW::Stack>(stack)->count == 5U);
    match.Run(1);
    REQUIRE(TickOf(match.World()) == end);
    CHECK_MESSAGE(match.Rounds(a) == 5U, "[pvp-reload-short] as many as there are");
    CHECK(match.Timing(a).reloadEndTick == 0U);
    CHECK_MESSAGE(!match.World().Alive(stack), "[pvp-stack-removed] the emptied stack is gone in the reload's step");
    CHECK(PW::ItemInSlot(match.World(), a, 3) == 0);
    CHECK_MESSAGE(HeldSet(match.World(), a).size() == 1, "[pvp-stack-removed] the holder holds the weapon only");
    // Nothing left: the next reload does not start.
    match.Steer(a, Pressing(PW::kPressReload, 0.0F));
    match.Run(1);
    CHECK(match.Timing(a).reloadEndTick == 0U);
}

TEST_CASE("world: the weapon a player uses is the one in its ActiveItem's slot, whatever the order its items were put in") {
    InventoryMatch match;
    // A stack listed (and put in) before the weapon: the kernel's list has the stack first.
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, {{"nail_ammo", "pocket_1", 0, 10}, {"nailer_v2", "primary", 12, 0}});
    REQUIRE(match.World().Get<PW::ActiveItem>(a)->slot == 1);
    const PW::HeldItems* held = match.World().Get<PW::HeldItems>(a);
    REQUIRE(held != nullptr);
    REQUIRE_MESSAGE(*held->begin() == PW::ItemInSlot(match.World(), a, 3), "the stack is held first");
    const std::uint32_t shots = match.World().Get<PW::PlayerCombat>(a)->shots;
    match.Steer(a, Pressing(PW::kPressFire, std::numbers::pi_v<float> / 2));
    match.Run(1);
    CHECK_MESSAGE(match.World().Get<PW::PlayerCombat>(a)->shots == shots + 1, "[pvp-held-by-slot] the weapon in slot 1 fired");
    CHECK_MESSAGE(match.Rounds(a) == 11U, "[pvp-held-by-slot] its magazine");
}

TEST_CASE("world: a reload takes from the lower slot's stack first, whatever the order the stacks were put in; the rounds add up") {
    InventoryMatch match;
    // Pocket 2 listed (and put in) before pocket 1.
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, {{"nailer_v2", "primary", 4, 0}, {"nail_ammo", "pocket_2", 0, 10}, {"nail_ammo", "pocket_1", 0, 10}});
    const K::EntityId first = PW::ItemInSlot(match.World(), a, 3);
    const K::EntityId second = PW::ItemInSlot(match.World(), a, 4);
    REQUIRE(first != 0);
    REQUIRE(second != 0);
    // The kernel's list has them in the order they were put in: pocket 2's first.
    const PW::HeldItems* held = match.World().Get<PW::HeldItems>(a);
    REQUIRE(held != nullptr);
    const std::vector<K::EntityId> order(held->begin(), held->end());
    const auto at = [&](const K::EntityId id) { return std::find(order.begin(), order.end(), id) - order.begin(); };
    REQUIRE_MESSAGE(at(second) < at(first), "the stacks are held in the reverse of their slots' order");
    match.Steer(a, Pressing(PW::kPressReload, 0.0F));
    match.Run(1);
    const std::uint64_t end = match.Timing(a).reloadEndTick;
    REQUIRE(end != 0);
    match.Steer(a, Input(0.0F));
    match.RunTo(end);
    CHECK(match.Rounds(a) == 12U);
    CHECK_MESSAGE(match.StackIn(a, 3) == std::optional<std::uint32_t>{2}, "[pvp-reload-slot-order] pocket 1 first");
    CHECK_MESSAGE(match.StackIn(a, 4) == std::optional<std::uint32_t>{10}, "[pvp-reload-slot-order] pocket 2 untouched");
    // Conservation: the magazine gained what the stacks lost.
    CHECK_MESSAGE(match.Rounds(a) - 4U == 20U - (*match.StackIn(a, 3) + *match.StackIn(a, 4)), "[pvp-reload-conservation]");
    // Fire four, reload again: pocket 1's two, then two from pocket 2 (pocket 1 emptied and removed).
    for (int shot = 0; shot < 4; ++shot) {
        match.Steer(a, Pressing(PW::kPressFire, std::numbers::pi_v<float> / 2));
        match.Run(1);
        match.Steer(a, Input(std::numbers::pi_v<float> / 2));
        match.Run(12);
    }
    REQUIRE(match.Rounds(a) == 8U);
    match.Steer(a, Pressing(PW::kPressReload, 0.0F));
    match.Run(1);
    match.Steer(a, Input(0.0F));
    match.RunTo(match.Timing(a).reloadEndTick);
    CHECK(match.Rounds(a) == 12U);
    CHECK_MESSAGE(!match.World().Alive(first), "[pvp-stack-removed]");
    CHECK_MESSAGE(match.StackIn(a, 4) == std::optional<std::uint32_t>{8}, "[pvp-reload-conservation] two from pocket 2");
}

// The user's Q1 B (inventory-i4-move declaration 4.8): the character's slots first, then the worn containers'.
TEST_CASE("world: a reload takes from the stacks on the body first, then from those in the worn pack") {
    InventoryMatch match;
    // The pack's stack listed (and put in) before the pocket's.
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F,
                                          {Entry("nailer_v2", "primary", 0, 0), Entry("pack_basic", "backpack", 0, 0, {Entry("nail_ammo", "pack_1", 0, 10)}),
                                           Entry("nail_ammo", "pocket_2", 0, 5)});
    const K::EntityId pocket = PW::ItemInSlot(match.World(), a, 4);
    const K::EntityId pack = PW::ItemInSlot(match.World(), a, 7);
    REQUIRE((pocket != 0 && pack != 0));
    const K::EntityId inPack = PW::ItemInSlot(match.World(), pack, 1);
    REQUIRE(inPack != 0);
    match.Steer(a, Pressing(PW::kPressReload, 0.0F));
    match.Run(1);
    const std::uint64_t end = match.Timing(a).reloadEndTick;
    REQUIRE(end != 0);
    match.Steer(a, Input(0.0F));
    match.RunTo(end);
    CHECK(match.Rounds(a) == 12U);
    CHECK_MESSAGE(!match.World().Alive(pocket), "[pvp-i4m-reload-body-first] the pocket's five first, emptied");
    REQUIRE(match.World().Alive(inPack));
    CHECK_MESSAGE(match.World().Get<PW::Stack>(inPack)->count == 3U, "[pvp-i4m-reload-body-first] then seven from the pack");
}

// The user's 2026-12-23: a pack not worn is shut; a reload and a pickup do not use it (pvp-pack-window declaration 1.1).
TEST_CASE("world: a reload does not take from a pack that is not worn") {
    InventoryMatch match;
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F,
                                          {Entry("nailer_v2", "primary", 0, 0), Entry("pack_basic", "pocket_1", 0, 0, {Entry("nail_ammo", "pack_1", 0, 10)}),
                                           Entry("nail_ammo", "pocket_2", 0, 5)});
    const K::EntityId inPack = PW::ItemInSlot(match.World(), PW::ItemInSlot(match.World(), a, 3), 1);
    REQUIRE(inPack != 0);
    match.Steer(a, Pressing(PW::kPressReload, 0.0F));
    match.Run(1);
    const std::uint64_t end = match.Timing(a).reloadEndTick;
    REQUIRE(end != 0);
    match.Steer(a, Input(0.0F));
    match.RunTo(end);
    CHECK_MESSAGE(match.Rounds(a) == 5U, "[pvp-pack-closed-reload] the pocket's five alone");
    REQUIRE(match.World().Alive(inPack));
    CHECK_MESSAGE(match.World().Get<PW::Stack>(inPack)->count == 10U, "[pvp-pack-closed-reload] the pack's stay");
}

TEST_CASE("world: a respawn fills every magazine and takes nothing from the stacks; ActiveItem goes back to the first weapon slot") {
    InventoryMatch match;
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, {{"nailer_v2", "primary", 3, 0}, {"nail_ammo", "pocket_1", 0, 40}});
    const K::EntityId nailer = PW::HeldWeapon(match.World(), a);
    REQUIRE(nailer != 0);
    match.World().GetMut<PW::WeaponTiming>(nailer)->nextShotTick = 1'000'000;
    match.World().GetMut<PW::WeaponTiming>(a)->nextShotTick = 1'000'000;  // its default weapon's
    *match.World().GetMut<PW::ActiveItem>(a) = PW::ActiveItem::Holding(0);
    {
        PW::PlayerCombat& combat = *match.World().GetMut<PW::PlayerCombat>(a);
        combat.hp = 0;
        combat.life = sim::LifeState::Dead;
        combat.respawnTick = TickOf(match.World()) + 4;
    }
    match.Run(8);
    REQUIRE(match.Combat(a).life == sim::LifeState::Alive);
    CHECK_MESSAGE(match.World().Get<PW::ActiveItem>(a)->slot == 1U, "[pvp-respawn-active]");
    CHECK_MESSAGE(match.World().Get<PW::Magazine>(nailer)->rounds == 12U, "[pvp-respawn-refill]");
    CHECK_MESSAGE(*match.World().Get<PW::WeaponTiming>(nailer) == PW::WeaponTiming{}, "[pvp-respawn-timing]");
    CHECK_MESSAGE(*match.World().Get<PW::WeaponTiming>(a) == PW::WeaponTiming{}, "[pvp-respawn-timing] the default weapon's too");
    CHECK_MESSAGE(match.StackIn(a, 3) == std::optional<std::uint32_t>{40}, "[pvp-respawn-no-take] the stacks untouched");
}

// By the death rules alone, whatever the stage does with the carried items (pvp-stage-item-rules declaration 8.3, J22).
TEST_CASE("world: a respawn fills the magazines only where the death rules say so") {
    for (const bool refills : {true, false}) {
        CAPTURE(refills);
        auto content = std::make_shared<PW::GameContent>(*ShippedContent());
        content->rules.stages[Field()].layer.tables.death.refillMagazines = refills;
        InventoryMatch match(content, Field());
        const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F, {{"nailer_v2", "primary", 9, 0}});
        PW::PlayerCombat& combat = *match.World().GetMut<PW::PlayerCombat>(a);
        combat.hp = 0;
        combat.life = sim::LifeState::Dead;
        combat.respawnTick = TickOf(match.World()) + 4;
        match.Run(8);
        REQUIRE(match.Combat(a).life == sim::LifeState::Alive);
        CHECK_MESSAGE(match.Rounds(a) == (refills ? 12U : 9U), "[pvp-res-refill] " << match.Rounds(a));
    }
}

// ---- The final values

TEST_CASE("world: a shot deals the target's share of its character's health; the respawn gives the character's HP after the rules' death time") {
    auto content = Shipped();
    auto& kind = PlayerKindOf(*content);
    PartOf(kind, "body").permille = 500;
    kind.stats.maximumHp = 80'000;
    // The death rules are each stage's (safehouse phase 1 declaration, T).
    for (PW::StageContent& stage : content->rules.stages) stage.layer.tables.death.afterSeconds = 2.0;
    InventoryMatch match(content);
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F);
    const K::EntityId b = match.AddPlayer({5, 0, 8}, std::numbers::pi_v<float>);
    REQUIRE(match.Combat(b).hp == 80'000U);
    match.Steer(a, Pressing(PW::kPressFire, 0.0F, ChestPitch(5.0F)));
    match.Run(1);
    match.Steer(a, Input(0.0F, ChestPitch(5.0F)));
    REQUIRE(match.Shot(a).kind == sim::ShotHitKind::Body);
    REQUIRE(match.Shot(a).part == PartNamed("body"));
    CHECK_MESSAGE(match.Shot(a).damage == 12'500U, "[pvp-final-target-permille] half of 25 points on the body");
    CHECK(match.Combat(b).hp == 80'000U - 12'500U);
    // The last of its HP: dead; it respawns after the rules' 2 s with the character's HP.
    match.World().GetMut<PW::PlayerCombat>(b)->hp = 1'000;
    match.Run(20);
    match.Steer(a, Pressing(PW::kPressFire, 0.0F, ChestPitch(5.0F)));
    match.Run(1);
    match.Steer(a, Input(0.0F, ChestPitch(5.0F)));
    REQUIRE(match.Combat(b).life == sim::LifeState::Dead);
    REQUIRE(match.World().Get<PW::HitLog>(b)->Last() != nullptr);
    const std::uint64_t died = match.World().Get<PW::HitLog>(b)->Last()->tick;
    CHECK_MESSAGE(match.Combat(b).respawnTick == died + Ticks(2.0), "[pvp-final-death-seconds] " << match.Combat(b).respawnTick - died);
    match.RunTo(match.Combat(b).respawnTick);
    REQUIRE(match.Combat(b).life == sim::LifeState::Alive);
    CHECK_MESSAGE(match.Combat(b).hp == 80'000U, "[pvp-final-maximum-hp]");
}

TEST_CASE("world: a player who dies mid-reload loses the reload") {
    // On the field, where a dead player keeps its items (the training ground leaves them on a corpse: CorpseTests).
    InventoryMatch match(ShippedContent(), Field());
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F);
    const K::EntityId b = match.AddPlayer({5, 0, 8}, std::numbers::pi_v<float>,
                                          {{"nailer_v2", "primary", 5, 0}, {"nail_ammo", "pocket_1", 0, 60}});
    match.Steer(b, Pressing(PW::kPressReload, std::numbers::pi_v<float>));
    match.Run(1);
    match.Steer(b, Input(std::numbers::pi_v<float>));
    REQUIRE(match.Timing(b).reloadEndTick != 0U);
    match.World().GetMut<PW::PlayerCombat>(b)->hp = 1'000;
    match.Steer(a, Pressing(PW::kPressFire, 0.0F, ChestPitch(5.0F)));
    match.Run(1);
    match.Steer(a, Input(0.0F, ChestPitch(5.0F)));
    REQUIRE(match.Combat(b).life == sim::LifeState::Dead);
    CHECK_MESSAGE(match.Timing(b).reloadEndTick == 0U, "[pvp-death-drops-reload]");
    CHECK_MESSAGE(match.Rounds(b) == 5U, "[pvp-death-drops-reload] nothing loaded");
    CHECK(match.StackIn(b, 3) == std::optional<std::uint32_t>{60});
}

// ---- What each Client is sent

TEST_CASE("world: each Client sees the other player's items, ItemIn and ActiveItem, and their WeaponTiming, but not their Magazine or Stack") {
    Session session(2, 4);
    session.Frames(90);
    K::World& match = session.Match();
    const K::EntityId players[2] = {PlayerOf(match, 1), PlayerOf(match, 2)};
    REQUIRE(players[0] != 0);
    REQUIRE(players[1] != 0);
    for (std::size_t i = 0; i < 2; ++i) {
        CAPTURE(i);
        K::World& client = session.Client(i);
        const K::EntityId own = players[i];
        const K::EntityId other = players[1 - i];
        REQUIRE(client.Get<PW::ActiveItem>(other) != nullptr);
        CHECK_MESSAGE(client.Get<PW::ActiveItem>(other)->slot == 1U, "[pvp-item-active-public]");
        for (const K::EntityId item : HeldSet(match, other)) {
            CAPTURE(item);
            REQUIRE_MESSAGE(client.Get<PW::Item>(item) != nullptr, "[pvp-item-public]");
            CHECK(*client.Get<PW::Item>(item) == *match.Get<PW::Item>(item));
            REQUIRE_MESSAGE(client.Get<PW::ItemIn>(item) != nullptr, "[pvp-item-in-public]");
            CHECK_MESSAGE(client.Get<PW::ItemIn>(item)->holder == other, "[pvp-item-in-public]");
            CHECK(*client.Get<PW::ItemIn>(item) == *match.Get<PW::ItemIn>(item));
            CHECK_MESSAGE(client.Get<PW::Magazine>(item) == nullptr, "[pvp-item-private] another's Magazine");
            CHECK_MESSAGE(client.Get<PW::Stack>(item) == nullptr, "[pvp-item-private] another's Stack");
            if (match.Get<PW::WeaponTiming>(item) != nullptr) {
                CHECK_MESSAGE(client.Get<PW::WeaponTiming>(item) != nullptr, "[pvp-item-timing-public] another's weapon's WeaponTiming");
            }
        }
        for (const K::EntityId item : HeldSet(match, own)) {
            CAPTURE(item);
            REQUIRE(client.Get<PW::Item>(item) != nullptr);
            if (match.Get<PW::Magazine>(item) != nullptr) {
                CHECK_MESSAGE(client.Get<PW::Magazine>(item) != nullptr, "[pvp-item-private-own] its own Magazine");
            }
            if (match.Get<PW::Stack>(item) != nullptr) {
                REQUIRE_MESSAGE(client.Get<PW::Stack>(item) != nullptr, "[pvp-item-private-own] its own Stack");
                CHECK(client.Get<PW::Stack>(item)->count == match.Get<PW::Stack>(item)->count);
            }
        }
        // Each player's held items are the Match's (as sets: the two ends' lists need not share an order).
        for (const K::EntityId player : players) {
            CAPTURE(player);
            CHECK_MESSAGE(HeldSet(client, player) == HeldSet(match, player), "[pvp-held-items-same]");
        }
        CHECK(HeldMagazine(client, own).rounds == 12U);
    }
    // The other's weapon's timing has the Match's value.
    const K::EntityId weapon = PW::HeldWeapon(match, players[1]);
    REQUIRE(weapon != 0);
    REQUIRE(session.Client(0).Get<PW::WeaponTiming>(weapon) != nullptr);
    CHECK_MESSAGE(*session.Client(0).Get<PW::WeaponTiming>(weapon) == *match.Get<PW::WeaponTiming>(weapon), "[pvp-item-timing-public]");
}

TEST_CASE("world: before the start a Client has its own items but not the other player or its items; at the start both arrive in one frame") {
    Session session(2, 4, 0, ShippedContent(), {1, 2});
    bool seen = false;
    for (int i = 0; i < 90; ++i) {
        session.Frame();
        const K::EntityId two = PlayerOf(session.Match(), 2);
        seen = seen || PlayerOf(session.Client(0), 2) != 0 || (two != 0 && ItemsHeldBy(session.Client(0), two) != 0);
    }
    CHECK_MESSAGE(!seen, "[pvp-item-follow-hidden] neither the other player nor its items before the start");
    const K::EntityId one = PlayerOf(session.Match(), 1);
    const K::EntityId two = PlayerOf(session.Match(), 2);
    REQUIRE(one != 0);
    REQUIRE(two != 0);
    REQUIRE(session.Match().Resource<PW::MatchInfo>()->phase == PW::MatchPhase::Waiting);
    // Its own items are sent before the start, with their private data.
    CHECK_MESSAGE(ItemsHeldBy(session.Client(0), one) == 5, "[pvp-item-own-before-start]");
    CHECK(HeldMagazine(session.Client(0), one).rounds == 12U);
    // Both ready: the other player and its items arrive together.
    const std::size_t held = HeldSet(session.Match(), two).size();
    REQUIRE(held == 5);
    bool apart = false;
    bool arrived = false;
    for (int i = 0; i < 60; ++i) {
        session.Frame({Ready(Input(0.0F)), Ready(Input(0.0F))});
        const bool player = PlayerOf(session.Client(0), 2) != 0;
        const std::size_t items = ItemsHeldBy(session.Client(0), two);
        if (player ? items != held : items != 0) apart = true;
        arrived = arrived || player;
    }
    REQUIRE(session.Match().Resource<PW::MatchInfo>()->phase == PW::MatchPhase::Playing);
    CHECK_MESSAGE(arrived, "[pvp-item-follow-shown] the other player arrives after the start");
    CHECK_MESSAGE(!apart, "[pvp-item-follow-together] the other player and its items arrive in the same frame");
    CHECK(HeldSet(session.Client(0), two) == HeldSet(session.Match(), two));
}

TEST_CASE("world: after a reload a Client's own stacks and magazine settle at the Match's values") {
    Session session(2, 4);
    session.Frames(90);
    K::World& match = session.Match();
    const K::EntityId one = PlayerOf(match, 1);
    REQUIRE(one != 0);
    const float yaw = match.Get<PW::PlayerBody>(one)->yaw;
    for (int shot = 0; shot < 3; ++shot) {
        session.Frame({Pressing(PW::kPressFire, yaw, -0.3F)});
        session.Frames(15, {Input(yaw, -0.3F)});
    }
    REQUIRE(HeldMagazine(match, one).rounds == 9U);
    session.Frame({Pressing(PW::kPressReload, yaw)});
    session.Frames(140, {Input(yaw)});
    CHECK(HeldMagazine(match, one).rounds == 12U);
    const K::EntityId pocket = PW::ItemInSlot(match, one, 3);
    REQUIRE(pocket != 0);
    CHECK_MESSAGE(match.Get<PW::Stack>(pocket)->count == 57U, "[pvp-reload-takes-stack] three rounds from pocket 1");
    K::World& client = session.Client(0);
    CHECK_MESSAGE(HeldMagazine(client, one).rounds == 12U, "[pvp-client-magazine-settles]");
    for (const K::EntityId item : HeldSet(match, one)) {
        CAPTURE(item);
        if (match.Get<PW::Stack>(item) == nullptr) continue;
        REQUIRE(client.Get<PW::Stack>(item) != nullptr);
        CHECK_MESSAGE(client.Get<PW::Stack>(item)->count == match.Get<PW::Stack>(item)->count, "[pvp-client-stack-settles]");
        CHECK_MESSAGE(session.Client(1).Get<PW::Stack>(item) == nullptr, "[pvp-item-private] the other Client");
    }
}

// #397 (unarmed-punch declaration 9.7, replication and rollback): the empty hand's punch is predicted and corrected as a
// shot is; its clip (ShotClipOf) is the same at every end.
TEST_CASE("world: a Client predicts its own punch; every end plays the Match's punch with one clip; a punch the Match refuses is undone, the timing at the Match's") {
    // User 1 enters empty-handed (its fists), user 2 with the Nailer.
    std::map<std::uint64_t, std::vector<PW::CarriedItem>> carried{{1, {}}, {2, PlayerLoadout()}};
    Session session(2, 4, 0, ShippedContent(), {}, 60, std::nullopt, nullptr, 0, {}, carried);
    session.Frames(90);
    K::World& match = session.Match();
    const K::EntityId one = PlayerOf(match, 1);
    REQUIRE(one != 0);
    REQUIRE(PlayerOf(session.Client(0), 1) == one);
    REQUIRE(PlayerOf(session.Client(1), 1) == one);
    const std::optional<PW::Wielded> fists = PW::WieldedOf(match, one);
    REQUIRE(fists.has_value());
    REQUIRE(fists->item == 0U);
    const float yaw = match.Get<PW::PlayerBody>(one)->yaw;
    const auto shots = [&](K::World& world) { return world.Get<PW::PlayerCombat>(one)->shots; };
    const auto clipAt = [&](K::World& world) { return PW::ShotClipOf(*world.Get<PW::Owner>(one), *world.Get<PW::PlayerCombat>(one)); };
    // A punch the Match takes: the Client counts it first, then every end has the Match's, with the same clip.
    bool predicted = false;
    std::optional<std::uint32_t> predictedClip;
    for (int frame = 0; frame < 40; ++frame) {
        session.Frame({frame == 0 ? Pressing(PW::kPressFire, yaw) : Input(yaw)});
        if (shots(session.Client(0)) == 1U && shots(match) == 0U) predicted = true;
        if (shots(session.Client(0)) == 1U && !predictedClip) predictedClip = clipAt(session.Client(0));
    }
    CHECK_MESSAGE(predicted, "[pvp-punch-predicted] the Client counts its punch before the Match's arrives");
    REQUIRE(shots(match) == 1U);
    for (std::size_t i = 0; i < 2; ++i) {
        CAPTURE(i);
        CHECK_MESSAGE(shots(session.Client(i)) == 1U, "[pvp-punch-replicated]");
        CHECK_MESSAGE(clipAt(session.Client(i)) == clipAt(match), "[pvp-punch-clip-every-end] the Match's clip");
    }
    REQUIRE(predictedClip.has_value());
    CHECK_MESSAGE(*predictedClip == clipAt(match), "[pvp-punch-clip-replayed] the clip the Client predicted is the one its replays keep");
    CHECK_MESSAGE(*session.Client(0).Get<PW::WeaponTiming>(one) == *match.Get<PW::WeaponTiming>(one), "[pvp-punch-timing-settles]");
    // A punch the Match refuses (its fists' cooldown pushed far on, which the Client does not know yet): the Client's
    // predicted punch is undone and its timing becomes the Match's.
    match.GetMut<PW::WeaponTiming>(one)->nextShotTick = TickOf(match) + 10'000;
    bool predictedAgain = false;
    for (int frame = 0; frame < 40; ++frame) {
        session.Frame({frame == 0 ? Pressing(PW::kPressFire, yaw) : Input(yaw)});
        predictedAgain = predictedAgain || shots(session.Client(0)) == 2U;
    }
    CHECK_MESSAGE(shots(match) == 1U, "[pvp-punch-refused] the Match takes no punch in its cooldown");
    CHECK_MESSAGE(predictedAgain, "[pvp-punch-refused] the Client predicted it");
    CHECK_MESSAGE(shots(session.Client(0)) == 1U, "[pvp-punch-refused-undone] the Client's count is the Match's");
    CHECK_MESSAGE(*session.Client(0).Get<PW::WeaponTiming>(one) == *match.Get<PW::WeaponTiming>(one),
                  "[pvp-punch-timing-corrected] the Client's timing is the Match's");
}

namespace {

// The items of a World (entities with an Item).
std::size_t ItemCount(K::World& world) { return world.Keys<PW::Item>().size(); }

} // namespace

// Found by the I2 and save batch cards (2026-12-01): the entry's list is used once: once a user's player is made from
// it, it is gone, so nothing makes that user's items a second time.
TEST_CASE("world: the entry's list is used once: once a player is made from it, it is gone and its items are made once") {
    // On an arena whose scene places no pickup point, every item at the Match is one an entry's list made.
    Session session(2, 2, BareArena());
    session.Frames(90);
    REQUIRE(PlayerOf(session.Match(), 1) != 0);
    REQUIRE(PlayerOf(session.Match(), 2) != 0);
    const PW::CarriedAtEntry& carried = *session.Match().Resource<PW::CarriedAtEntry>();
    CHECK_MESSAGE(carried.byUser.count(1) == 0, "[pvp-entry-list-used] user 1's list is still there");
    CHECK_MESSAGE(carried.byUser.count(2) == 0, "[pvp-entry-list-used] user 2's list is still there");
    session.Frames(60);
    CHECK_MESSAGE(ItemCount(session.Match()) == 2 * PlayerLoadout().size(),
                  "[pvp-entry-list-used] items at the Match: " << ItemCount(session.Match()));
    // The plan itself: a second take finds no list.
    PW::CarriedAtEntry lists{{{7, PlayerLoadout()}}, {}};
    const PW::GameRules& rules = *session.Match().Resource<PW::GameRules>();
    CHECK(PW::TakeCarried(rules, lists, 7).has_value());
    CHECK_MESSAGE(!PW::TakeCarried(rules, lists, 7).has_value(), "[pvp-entry-list-used] a list taken twice");
}

// The game's own rule (v8-arch-gyo2-i1-client-test-gaps, item 3): a stack a reload emptied is removed by the authority
// alone; a Client's prediction keeps it at 0 until the Match's removal reaches it.
TEST_CASE("world: a Client keeps the stack its predicted reload emptied, at 0, until the Match's removal reaches it") {
    // User 1: an empty magazine and one stack of 5 nails.
    std::map<std::uint64_t, std::vector<PW::CarriedItem>> carried{{1, {{"nailer_v2", "primary", 0, 0}, {"nail_ammo", "pocket_1", 0, 5}}}};
    Session session(1, 4, 0, ShippedContent(), {}, 60, std::nullopt, nullptr, 0, {}, carried);
    session.Frames(90);
    const K::EntityId player = PlayerOf(session.Client(0), 1);
    REQUIRE(player != 0);
    const K::EntityId stack = PW::ItemInSlot(session.Client(0), player, 3);
    REQUIRE(stack != 0);
    REQUIRE(session.Client(0).Get<PW::Stack>(stack) != nullptr);
    PW::PlayerInput reload;
    reload.present = 1;
    reload.Hold(PW::kHoldReady, true);
    reload.Press(PW::kPressReload, true);
    PW::PlayerInput still;
    still.present = 1;
    still.Hold(PW::kHoldReady, true);
    session.Frame({reload});
    bool emptyKept = false;
    bool gone = false;
    for (int frame = 0; frame < 64 * 4 && !gone; ++frame) {
        session.Frame({still});
        const PW::Stack* predicted = session.Client(0).Get<PW::Stack>(stack);
        if (predicted != nullptr && predicted->count == 0) emptyKept = true;
        gone = !session.Client(0).Alive(stack);
    }
    CHECK_MESSAGE(emptyKept, "[pvp-client-keeps-empty-stack] the Client never held the emptied stack at 0");
    CHECK_MESSAGE(gone, "[pvp-client-keeps-empty-stack] the Match's removal never reached the Client");
    CHECK_MESSAGE(!session.Match().Alive(stack), "[pvp-client-keeps-empty-stack] the Match kept the emptied stack");
    CHECK_MESSAGE(HeldMagazine(session.Client(0), player).rounds == 5U, "[pvp-client-keeps-empty-stack] the magazine took the five");
}

// ---- What a player carries is a tree (inventory-i4-data declaration 4.4-4.7)

namespace {

// The shipped content with a pouch: an item that goes in a backpack's slot and holds one slot of its own kind, where
// the nails go too (a container inside a container: three levels).
std::shared_ptr<PW::GameContent> WithPouch() {
    std::shared_ptr<PW::GameContent> content = Shipped();
    sim::ItemDefinition pouch;
    pouch.id = "pouch";
    pouch.slots = {"pack"};
    pouch.container = {{"pouch_1", "pouch"}};
    pouch.ground.size = {0.2F, 0.1F, 0.1F};
    content->items.push_back(pouch);
    content->items[ItemIndex(content->items, "nail_ammo")].slots.push_back("pouch");
    return content;
}

using object_fps_pvp::test::Entry;

} // namespace

TEST_CASE("world: the entry's plan walks the tree in pre-order: each item's holder before it, its slot in its holder's list") {
    const PW::GameRules rules = MatchRules(*WithPouch());
    // Listed: the backpack first (the character's slot 7), with nails, the AK and a pouch of nails inside; the Nailer in
    // the primary slot after it.
    const List list = {Entry("pack_basic", "backpack", 0, 0,
                             {Entry("nail_ammo", "pack_2", 0, 30), Entry("patchwood_ak", "pack_1", 0, 0), Entry("pouch", "pack_3", 0, 0, {Entry("nail_ammo", "pouch_1", 0, 5)})}),
                       Entry("nailer_v2", "primary", 12, 0)};
    const PW::CarriedPlan plan = PW::PlanCarried(rules, 1, list);
    CHECK_MESSAGE(plan.refused.empty(), "[pvp-i4d-plan-tree] " << (plan.refused.empty() ? std::string() : plan.refused.front().reason));
    REQUIRE(plan.items.size() == 6);
    const auto expect = [&](const std::size_t at, const std::string& id, const std::optional<std::uint32_t> parent, const std::uint32_t slot) {
        CAPTURE(at);
        CHECK_MESSAGE(plan.items[at].item.definition == ItemIndex(rules.items, id), "[pvp-i4d-plan-tree] " << id);
        CHECK_MESSAGE(plan.items[at].parent == parent, "[pvp-i4d-plan-tree] the holder");
        CHECK_MESSAGE(plan.items[at].slot == slot, "[pvp-i4d-plan-tree] the slot in the holder's list");
    };
    expect(0, "pack_basic", std::nullopt, 7);
    expect(1, "nail_ammo", 0U, 2);
    expect(2, "patchwood_ak", 0U, 1);
    expect(3, "pouch", 0U, 3);
    expect(4, "nail_ammo", 3U, 1);
    expect(5, "nailer_v2", std::nullopt, 1);
    CHECK(plan.items[1].stack == std::optional<PW::Stack>{PW::Stack{30}});
    CHECK_MESSAGE(plan.items[2].weapon, "[pvp-i4d-plan-tree] the AK inside is a weapon all the same");
    CHECK(plan.items[4].stack == std::optional<PW::Stack>{PW::Stack{5}});
    CHECK_MESSAGE(plan.active.slot == 1U, "[pvp-i4d-plan-active-nested] the Nailer's slot");
    // A weapon only inside a container is not in hand: empty-handed (inventory-i4-data declaration 4.5).
    const PW::CarriedPlan packed = PW::PlanCarried(rules, 1, List{Entry("pack_basic", "backpack", 0, 0, {Entry("nailer_v2", "pack_1", 12, 0)})});
    CHECK(packed.refused.empty());
    REQUIRE(packed.items.size() == 2);
    CHECK_MESSAGE(packed.active.slot == 0U, "[pvp-i4d-plan-active-nested] a weapon inside the backpack is not the active one");
    // Slot 1 of the character and slot 1 of the backpack are two places: neither took the other's.
    const PW::CarriedPlan apart =
        PW::PlanCarried(rules, 1, List{Entry("nailer_v2", "primary", 12, 0), Entry("pack_basic", "backpack", 0, 0, {Entry("nail_ammo", "pack_1", 0, 60)})});
    CHECK_MESSAGE(apart.refused.empty(), "[pvp-i4d-plan-slot-per-holder]");
    CHECK(apart.items.size() == 3);
}

TEST_CASE("world: the entry's plan refuses inside a container as at the top, numbering in pre-order; a refused container goes with what it holds") {
    const PW::GameRules rules = MatchRules(*WithPouch());
    const PW::CarriedItem good = Entry("nail_ammo", "pack_1", 0, 60);
    const std::vector<std::pair<PW::CarriedItem, std::string>> bad = {
        {Entry("ghost", "pack_2", 0, 0), "no item has this id"},
        {Entry("nail_ammo", "pocket_1", 0, 10), "the container has no slot of this name"},
        {Entry("pack_basic", "pack_2", 0, 0), "the item does not go in a slot of kind 'pack'"},
        {Entry("nail_ammo", "pack_1", 0, 10), "an earlier entry took the slot"},
        {Entry("nail_ammo", "pack_2", 0, 61), "count is not from 1 to the item's stack"},
        {Entry("nailer_v2", "pack_2", 13, 0), "more rounds than the magazine holds"},
        {Entry("nail_ammo", "pack_2", 0, 10, {Entry("nail_ammo", "pack_1", 0, 1)}), "contents for an item that is not a container"},
    };
    for (const auto& pair : bad) {
        const PW::CarriedItem& entry = pair.first;
        const std::string& reason = pair.second;
        CAPTURE(entry.item);
        CAPTURE(entry.slot);
        CAPTURE(reason);
        // The Nailer (0), the backpack (1) with the good stack (2) and the bad entry (3, what it holds after it), an
        // unknown item after the backpack (numbered past all the backpack holds), a stack in a pocket last.
        const List list = {Entry("nailer_v2", "primary", 12, 0), Entry("pack_basic", "backpack", 0, 0, {good, entry}), Entry("ghost", "pocket_2", 0, 0),
                           Entry("nail_ammo", "pocket_1", 0, 60)};
        const PW::CarriedPlan plan = PW::PlanCarried(rules, 7, list);
        REQUIRE_MESSAGE(plan.refused.size() == 2, "[pvp-i4d-plan-refused] the bad entry and the ghost refused");
        CHECK_MESSAGE(plan.refused.front() == (PW::CarriedRefusal{7, entry.item, entry.slot, reason, 3}), "[pvp-i4d-plan-refused] " << plan.refused.front().reason);
        CHECK_MESSAGE(plan.refused.back().index == 4U + PW::CarriedCount(entry.contents), "[pvp-i4d-refused-index] the ghost after the backpack");
        CHECK_MESSAGE(plan.items.size() == 4U, "[pvp-i4d-plan-refused] the others are made");
        CHECK(plan.items.back().parent == std::nullopt);
        CHECK(plan.items.back().slot == 3U);
    }
    // The contents' own check: a "contents" on the stack is refused even with a good item inside; on a container they
    // are made.
    CHECK(PW::PlanCarried(rules, 7, List{Entry("pack_basic", "backpack", 0, 0, {Entry("pouch", "pack_1", 0, 0, {Entry("nail_ammo", "pouch_1", 0, 1)})})})
              .refused.empty());
    // A refused container: one refusal, nothing inside it made; the numbering goes on after all it held.
    const List refusedPack = {Entry("pack_basic", "secondary", 0, 0, {Entry("nail_ammo", "pack_1", 0, 60), Entry("pouch", "pack_2", 0, 0, {Entry("nail_ammo", "pouch_1", 0, 5)})}),
                              Entry("nail_ammo", "pocket_2", 0, 61), Entry("nailer_v2", "primary", 12, 0)};
    const PW::CarriedPlan plan = PW::PlanCarried(rules, 7, refusedPack);
    REQUIRE_MESSAGE(plan.refused.size() == 2, "[pvp-i4d-plan-keep-children] the container alone is refused, not what it holds");
    CHECK_MESSAGE(plan.refused[0] == (PW::CarriedRefusal{7, "pack_basic", "secondary", "the item does not go in a slot of kind 'weapon'", 0}),
                  "[pvp-i4d-plan-keep-children] " << plan.refused[0].reason);
    CHECK_MESSAGE(plan.refused[1].index == 4U, "[pvp-i4d-refused-index] the next item's number counts the three the refused container held");
    REQUIRE_MESSAGE(plan.items.size() == 1U, "[pvp-i4d-plan-keep-children] nothing inside the refused container is made");
    CHECK(plan.items.front().item.definition == ItemIndex(rules.items, "nailer_v2"));
    CHECK(plan.active.slot == 1U);
    // A flat list numbers as before (save-loadout's lists keep their meaning).
    const PW::CarriedPlan flat = PW::PlanCarried(rules, 7, List{{"nail_ammo", "pocket_1", 0, 60}, {"ghost", "pocket_2", 0, 0}, {"nail_ammo", "pocket_9", 0, 1}});
    REQUIRE(flat.refused.size() == 2);
    CHECK(flat.refused[0].index == 1U);
    CHECK(flat.refused[1].index == 2U);
    // Not worn, with items in it: carried as the one worn is (the user's 2026-12-24).
    const PW::CarriedPlan two = PW::PlanCarried(rules, 7, List{Entry("pack_basic", "backpack", 0, 0, {Entry("nail_ammo", "pack_1", 0, 60)}),
                                                              Entry("pack_basic", "pocket_1", 0, 0, {Entry("nail_ammo", "pack_3", 0, 7)})});
    CHECK_MESSAGE((two.refused.empty() && two.items.size() == 4U && two.items.back().parent == 2U && two.items.back().slot == 3U), "[pvp-pack-full-carried] entered with");
}

TEST_CASE("world: a tree's items are made with their holders, each container first; CarriedOf gives the tree back in each holder's slots' order") {
    InventoryMatch match(WithPouch());
    K::World& world = match.World();
    const List list = {Entry("pack_basic", "backpack", 0, 0,
                             {Entry("pouch", "pack_4", 0, 0, {Entry("nail_ammo", "pouch_1", 0, 5)}), Entry("nail_ammo", "pack_2", 0, 30), Entry("patchwood_ak", "pack_1", 7, 0)}),
                       Entry("nailer_v2", "primary", 12, 0), Entry("nail_ammo", "pocket_1", 0, 60)};
    const K::EntityId player = match.AddPlayer({5, 0, 3}, 0.0F, list);
    const K::EntityId pack = PW::ItemInSlot(world, player, 7);
    REQUIRE_MESSAGE(pack != 0, "[pvp-i4d-make-holder] the backpack in the character's slot 7");
    CHECK(world.Get<PW::Item>(pack)->definition == ItemIndex(world.Resource<PW::GameRules>()->items, "pack_basic"));
    const K::EntityId ak = PW::ItemInSlot(world, pack, 1);
    const K::EntityId nails = PW::ItemInSlot(world, pack, 2);
    const K::EntityId pouch = PW::ItemInSlot(world, pack, 4);
    REQUIRE_MESSAGE((ak != 0 && nails != 0 && pouch != 0), "[pvp-i4d-make-holder] the backpack holds its three");
    CHECK_MESSAGE(world.Get<PW::Magazine>(ak)->rounds == 7U, "[pvp-i4d-make-holder] the AK with its rounds");
    CHECK(world.Get<PW::WeaponTiming>(ak) != nullptr);
    CHECK(world.Get<PW::Stack>(nails)->count == 30U);
    const K::EntityId inner = PW::ItemInSlot(world, pouch, 1);
    REQUIRE_MESSAGE(inner != 0, "[pvp-i4d-make-holder] three levels: the pouch holds the nails");
    CHECK(world.Get<PW::Stack>(inner)->count == 5U);
    CHECK_MESSAGE((pack < ak && pack < nails && pack < pouch && pouch < inner), "[pvp-i4d-make-order] a container is made before what it holds");
    CHECK_MESSAGE(HeldSet(world, player).size() == 3, "[pvp-i4d-make-holder] the player holds its own three only");
    CHECK_MESSAGE(PW::HeldWeapon(world, player) == PW::ItemInSlot(world, player, 1), "the Nailer in hand, not the AK inside");
    // Back as a tree, each level in its holder's slots' order (not the list's, not HeldItems').
    const List expected = {Entry("nailer_v2", "primary", 12, 0), Entry("nail_ammo", "pocket_1", 0, 60),
                           Entry("pack_basic", "backpack", 0, 0,
                                 {Entry("patchwood_ak", "pack_1", 7, 0), Entry("nail_ammo", "pack_2", 0, 30), Entry("pouch", "pack_4", 0, 0, {Entry("nail_ammo", "pouch_1", 0, 5)})})};
    CHECK_MESSAGE(PW::CarriedOf(world, player) == expected, "[pvp-i4d-carriedof-tree]");
    // Of a container: what it holds, named by its own slots.
    const PW::GameRules& rules = *world.Resource<PW::GameRules>();
    CHECK_MESSAGE(PW::CarriedOf(rules, world, world, world, pack) == expected[2].contents, "[pvp-i4d-carriedof-tree] a container's own");
    // The entry and CarriedOf are one tree: what goes in comes back (in the slots' order).
    CHECK_MESSAGE(PW::PlanCarried(rules, 1, PW::CarriedOf(world, player)).refused.empty(), "[pvp-i4d-carriedof-tree] it plans again");
}

// ---- The animation profile's fades at the Match

TEST_CASE("world: the Match keeps each player's fades from step to step: a crouch fades the stand out over its time (pvp-profile)") {
    // The shipped character with every layer and rule fading over 0.15 s (more than a step).
    auto content = Shipped();
    auto& rig = OwnRigOf(*content);
    for (GYO::Engine::Animation::CompiledLayer& layer : rig.profile.layers) layer.fadeSeconds = 0.15F;
    for (GYO::Engine::Animation::CompiledRule& rule : rig.profile.rules) rule.fadeSeconds = 0.15F;
    InventoryMatch match(content);
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F);
    match.Steer(a, Input(0.0F));
    match.Run(2);
    const auto fades = [&]() -> const GYO::Engine::Animation::LayerFades& { return match.World().Get<PW::PlayerMotion>(a)->fades; };
    REQUIRE_MESSAGE(fades().started, "[pvp-profile-match-fades] AnimatePlayers resolves each player");
    const std::uint32_t standing = fades().layers.front().current;
    CHECK(fades().layers.front().count == 0U);
    PW::PlayerInput crouch = Input(0.0F);
    crouch.Hold(PW::kHoldCrouch, true);
    match.Steer(a, crouch);
    for (int i = 0; i < 10 && match.World().Get<PW::PlayerBody>(a)->crouched == 0; ++i) match.Run(1);
    REQUIRE(match.World().Get<PW::PlayerBody>(a)->crouched != 0);
    // The base layer: the crouch now, the stand fading out from the step the crouch began, kept the next step.
    const GYO::Engine::Animation::LayerFade& base = fades().layers.front();
    CHECK(base.current != standing);
    REQUIRE_MESSAGE(base.count == 1U, "[pvp-profile-match-fades] the stand fades out");
    CHECK(base.Fading().front().rule == standing);
    const double since = base.Fading().front().since;
    match.Run(1);
    REQUIRE_MESSAGE(fades().layers.front().count == 1U, "[pvp-profile-match-fades] the fade is kept from step to step");
    CHECK_MESSAGE(fades().layers.front().Fading().front().since == since, "[pvp-profile-match-fades] the fade is kept from step to step");
}
