#include "object_fps_pvp/sim/ItemDefinition.hpp"

#include "object_fps_pvp/sim/EffectDefinition.hpp"
#include "object_fps_pvp/sim/WeaponRules.hpp"

#include "data/FieldTable.hpp"
#include "data/JsonFields.hpp"
#include "sim/GivesField.hpp"
#include "sim/Records.hpp"

#include <algorithm>
#include <map>
#include <stdexcept>

namespace object_fps_pvp::sim {

namespace {

template <typename Fields>
using Table = data::FieldTable<Fields, data::NoTables>;

// An item file as it is written.
struct AmmoFields final {
    std::string caliber;
};
struct LookFields final {
    std::optional<GYO::Engine::Math::Vec3> color;
    std::optional<std::string> icon;
};
struct TakeFields final {
    double seconds = 0.0;
    std::uint32_t walk = 0;
    std::optional<std::uint32_t> hp;
    GivesList gives;
    std::optional<std::vector<std::string>> cures;
};
// The ways of using an item: one so far.
struct UseFields final {
    TakeFields take;
};
struct ItemFields final {
    std::string id;
    ItemLine name;
    ItemLine counter;
    std::optional<ItemLine> description;
    std::optional<std::uint32_t> value;
    std::vector<std::string> slots;
    std::optional<std::string> weapon;
    std::optional<std::uint32_t> stack;
    std::optional<AmmoFields> ammo;
    std::optional<std::vector<EquipmentSlot>> container;
    std::optional<UseFields> use;
    GroundShape ground;
    std::optional<LookFields> look;
};

Table<UseFields> UseTable() {
    // That the effect is there is said where the tables are read (world::LoadGameContent).
    const auto anId = [](const std::string& id, const std::string&, const data::NoTables&) { return id; };
    auto take =
        Table<TakeFields>()
            .Number("seconds", &TakeFields::seconds, {"使う時間", "Takes"}, {.range = EffectSeconds(), .initial = 3.0, .unit = "s", .refusal = kNotEffectSeconds})
            .Help({"使い始めてから効くまで", "From when its use begins until it works"})
            .Integer("walk", &TakeFields::walk, {"使う間の歩く速さ（千分率）", "Walking speed meanwhile (thousandths)"}, 500,
                     {.min = 0.0, .max = static_cast<double>(kWholeWalk)})
            .Help({"使っている間に歩ける速さ。1000 でふだんどおり、500 で半分、0 で動けません", "How fast one walks while using it: 1000 as usual, 500 half as fast, 0 not at all"})
            .Integer("hp", &TakeFields::hp, {"戻る体力", "HP back"}, 20, {.min = 1.0, .max = static_cast<double>(kMostEffectPoints)})
            .Help({"使い終わったときに回復する体力。いちばん多くても、最大体力まで", "The HP that is back once it is used, up to the most there can be"});
    AddGives(take, &TakeFields::gives);
    take.List("cures", &TakeFields::cures, {"治す効果", "Cures"}, data::ReferenceElement<data::NoTables>({"効果", "Effect"}, EffectFiles(), anId), {.min = 1})
        .Help({"使い終わったときに消える効果", "The effects that are gone once it is used"})
        .Rule("hp", {"「戻る体力」「与える効果」「治す効果」のどれかが必要です", "It does nothing: no HP, no effect given, none cured"},
              [](const TakeFields& read, const data::NoTables&) {
                  return !read.hp && !read.gives && !read.cures ? std::optional<std::string>("none of hp, gives and cures: it does nothing") : std::nullopt;
              });
    return Table<UseFields>().Group("take", &UseFields::take, {"飲む・巻く", "Take"}, take)
        .Help({"使うのに時間がかかり、使い終わると 1 個減ります", "Its use takes a while, and one of them is gone after it"});
}

ItemTake TakeOf(TakeFields read) {
    ItemTake take{.seconds = read.seconds, .walk = read.walk, .hp = read.hp, .gives = GivenOf(std::move(read.gives)), .cures = {}};
    if (read.cures) {
        for (std::string& id : *read.cures) take.cures.push_back({.id = std::move(id), .effect = std::nullopt});
    }
    return take;
}

const Table<ItemFields>& ItemTable() {
    static const Table<ItemFields> table = [] {
        // A kind of slot; a new one's is the author's to change.
        const auto kindFrom = [](std::string initial) {
            return data::TextSpec{.notEmpty = true, .maxBytes = kMaxSlotBytes, .initial = std::move(initial)};
        };
        // A character's slots alone are in hand or worn (sim::ReadEquipmentSlots); one inside an item may say that it is
        // neither, as those do.
        const auto neither = [](const std::string_view name, const GYO::Engine::Json::Value& value) {
            const auto is = value.AsBool();
            return (name == "wield" || name == "wear") && is && !is.value();
        };
        const auto slot = Table<EquipmentSlot>()
                              .Id("name", &EquipmentSlot::name, {"名前", "Name"}, kMaxSlotBytes, "slot_1")
                              .Help({"この中で重ならない名前。使えるのは a～z、0～9、_ だけです", "A name no other slot in here has: only a to z, 0 to 9 and _"})
                              .Text("kind", &EquipmentSlot::kind, {"種類", "Kind"}, kindFrom("pack"))
                              .Help({"入れられる物の種類。「入る場所」に同じ文字があるアイテムが入ります。バッグの中なら pack", "What goes in: the items whose slots have the same letters. Inside a bag it is pack"})
                              .Others(neither);
        // Version 4: focus-card declaration 3.1 (name came in it, and the colour went from ground to look). 5: use and the
        // look's icon. 6: counter. 7: value.
        return Table<ItemFields>()
            .Version(7)
            .Id("id", &ItemFields::id, {"ID", "Id"}, kMaxItemIdBytes)
            .Line("name", &ItemFields::name, {"名前", "Name"}, {.line = "item.{id}.name", .maxBytes = kMaxItemNameBytes, .lineMaxBytes = kMaxLineBytes})
            .Help({"画面に出る名前", "The name players see"})
            .Line("counter", &ItemFields::counter, {"数え方", "Counted in"},
                  {.line = "item.{id}.counter", .maxBytes = kMaxItemCounterBytes, .lineMaxBytes = kMaxLineBytes})
            .Help({"いくつあるかを画面で言うときに、数の後ろに付く言葉。例：冊、本、発", "The word after the number when the game says how many there are. For example 冊, 本, 発"})
            .Line("description", &ItemFields::description, {"説明", "Description"},
                  {.line = "item.{id}.description", .maxBytes = kMaxItemDescriptionBytes, .lineMaxBytes = kMaxLineBytes})
            .Help({"持ち物の画面で、名前の下に出る文", "The words under its name on the inventory page"})
            .Integer("value", &ItemFields::value, {"価値", "Value"}, 1, {.min = 1.0, .max = static_cast<double>(kMostItemValue)})
            .Help({"空なら売れません", "Empty: cannot be sold"})
            .List("slots", &ItemFields::slots, {"入る場所", "Slots it goes in"}, data::TextElement<data::NoTables>({"場所の種類", "Kind of slot"}, kindFrom("pocket")),
                  {.min = 1, .refusal = "names no kind"})
            .Help({"入れられる場所の種類。例：weapon＝武器の枠、pocket＝ポケット、backpack＝背中、pack＝バッグの中", "The kinds of slot it goes in. For example weapon (a weapon's), pocket, backpack (on the back), pack (inside a bag)"})
            .FileReference("weapon", &ItemFields::weapon, {"武器", "Weapon"}, WeaponFiles())
            .Help({"これを手に持つと、この武器になります。武器でないなら空のままにします", "The weapon it is when held. Leave it empty if it is not a weapon"})
            .Integer("stack", &ItemFields::stack, {"重ねられる数", "Stack"}, 1, {.min = 1.0, .max = data::kMostUnsigned32})
            .Help({"1 つの枠に入る数。未入力なら重ねられません。弾薬と「使う」アイテムには必要です", "How many go in one slot. If empty, only one. Ammunition and what is used need it"})
            .Group("ammo", &ItemFields::ammo, {"弾薬", "Ammunition"},
                   Table<AmmoFields>().Text("caliber", &AmmoFields::caliber, {"口径", "Caliber"},
                                            {.notEmpty = true, .maxBytes = kMaxCaliberBytes, .initial = "nail"})
                       .Help({"弾の種類。武器の「弾倉」の「口径」と同じ文字にすると、その武器のリロードで使われます。例：nail、rifle",
                              "Which rounds these are: a weapon whose magazine has the same caliber reloads with them. For example nail, rifle"})
                       .Others(&data::AnyOther))
            .Help({"リロードで使う弾にします", "Makes it what a reload uses"})
            .When("stack", [](const ItemFields& read, const data::NoTables&) { return read.stack.has_value(); }, "ammo without stack")
            .List("container", &ItemFields::container, {"中の枠", "Slots inside"}, data::GroupElement({"枠", "Slot"}, slot),
                  {.min = 1, .refusal = "names no slot", .unique = "name"})
            .Help({"この中に物を入れられる枠。バッグなど", "The slots inside it, as a bag has"})
            .Group("use", &ItemFields::use, {"使う", "Use"}, UseTable())
            .Help({"使えるアイテムにします。薬や包帯など", "Makes it something to use, as medicine or a bandage"})
            .When("stack", [](const ItemFields& read, const data::NoTables&) { return read.stack.has_value(); }, "use without stack")
            .Group("ground", &ItemFields::ground, {"地面での形", "On the ground"},
                   Table<GroundShape>().Size("size", &GroundShape::size, {"大きさ", "Size"}, {0.2, 0.12, 0.15})
                       .Help({"箱の幅、高さ、奥行き。拾うときは、この箱を狙います", "How wide, high and deep the box is, which is what one aims at to pick it up"}))
            .Help({"地面に落ちているときの箱の大きさ", "The box it is as it lies on the ground"})
            .Group("look", &ItemFields::look, {"見た目", "Look"},
                   Table<LookFields>()
                       .Color("color", &LookFields::color, {"色", "Color"}, {0.5, 0.5, 0.5})
                       .Help({"地面に落ちているときの色。未入力なら灰色です", "Its color as it lies on the ground. If empty, gray"})
                       .Text("icon", &LookFields::icon, {"アイコン", "Icon"}, {.notEmpty = true})
                       .Help({"アイコンにする画像の素材 ID。画像がなければ、空のままにします", "The asset id of the picture that is its icon. Leave it empty if there is none"}))
            .Help({"色と、アイコン", "Its color and its icon"})
            .Rule("use", {"弾薬は使えません", "Ammunition is not used"},
                  [](const ItemFields& read, const data::NoTables&) {
                      return read.ammo && read.use ? std::optional<std::string>("use with ammo: a reload uses it") : std::nullopt;
                  })
            .Rule("stack", {"武器は重ねられません", "A weapon does not stack"},
                  [](const ItemFields& read, const data::NoTables&) {
                      return read.weapon && read.stack ? std::optional<std::string>("weapon with stack: a weapon does not stack") : std::nullopt;
                  })
            .Rule("stack", {"中に枠があるアイテムは重ねられません", "An item with slots inside does not stack"},
                  [](const ItemFields& read, const data::NoTables&) {
                      return read.container && read.stack ? std::optional<std::string>("container with stack: a stack holds nothing") : std::nullopt;
                  });
    }();
    return table;
}

// The whole file, whichever part of it is wanted: neither reader takes a file the other does not.
ItemFields ReadItemFile(const std::string_view text) {
    const auto document = data::ParseDocument(text);
    return ItemTable().Read(data::AsObject(document.Root(), "the item"), {}, "the item");
}

} // namespace

data::ContentList ItemFiles() { return {"items", {"アイテム", "Items"}, data::ListedFiles{"items/items.json", "items"}}; }

data::RecordNote ItemRecord() {
    return {.files = ItemFiles(),
            .added = data::RecordNote::New{.file = "items/{id}/item.json", .type = "text", .id = "object_fps_pvp.item.{id}"},
            .id = "id",
            .title = "name",
            .fields = ItemTable().Notes()};
}

std::optional<std::vector<std::string>> ParseItemList(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the item table");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        const auto items = data::Member(json, "items").AsArray();
        if (!items) throw std::runtime_error("items is not an array");
        std::vector<std::string> paths;
        for (const auto item : items.value()) {
            std::string path = data::ContentPath(item, "an item file");
            if (std::find(paths.begin(), paths.end(), path) != paths.end()) throw std::runtime_error("the table names '" + path + "' twice");
            paths.push_back(std::move(path));
        }
        if (paths.empty()) throw std::runtime_error("the table names no item");
        return paths;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<ItemDefinition> ParseItem(const std::string_view text, data::Refusal& refusal) {
    return data::ReadOrRefuse(refusal, [&] {
        ItemFields read = ReadItemFile(text);
        ItemDefinition item;
        item.id = std::move(read.id);
        item.name = std::move(read.name);
        item.counter = std::move(read.counter);
        item.description = std::move(read.description);
        item.slots = std::move(read.slots);
        item.weaponPath = std::move(read.weapon);
        item.stack = read.stack;
        item.value = read.value;
        if (read.ammo) item.ammoCaliber = std::move(read.ammo->caliber);
        if (read.container) item.container = std::move(*read.container);
        if (read.use) item.take = TakeOf(std::move(read.use->take));
        item.ground = read.ground;
        return item;
    });
}

std::optional<ItemDefinition> ParseItem(const std::string_view text, std::string& error) {
    data::Refusal refusal;
    auto item = ParseItem(text, refusal);
    error = std::move(refusal.detail);
    return item;
}

std::optional<ItemLook> ParseItemLook(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const ItemFields read = ReadItemFile(text);
        ItemLook look;
        look.id = read.id;
        if (read.look && read.look->color) look.color = *read.look->color;
        if (read.look && read.look->icon) look.icon = *read.look->icon;
        return look;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<data::Refusal> LineTexts::Add(const std::string& line, const std::string& text, const std::string& member) {
    const auto [found, fresh] = texts_.try_emplace(line, text);
    if (fresh || found->second == text) return std::nullopt;
    return data::Refusal{.member = member + ".line",
                         .message = data::Words{"同じ台詞IDの別の文があります", "Another text has this line id"},
                         .detail = "the line '" + line + "' has another text in another place"};
}

std::optional<data::Refusal> LineTexts::Add(const ItemDefinition& item) {
    auto wrong = Add(item.name.line, item.name.text, "name");
    if (!wrong) wrong = Add(item.counter.line, item.counter.text, "counter");
    if (!wrong && item.description) wrong = Add(item.description->line, item.description->text, "description");
    return wrong;
}

} // namespace object_fps_pvp::sim
