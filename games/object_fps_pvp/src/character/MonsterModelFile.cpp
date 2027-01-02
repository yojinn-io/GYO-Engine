#include "object_fps_pvp/character/MonsterModelFile.hpp"

#include "character/Records.hpp"
#include "data/FieldTable.hpp"
#include "data/JsonFields.hpp"
#include "object_fps_pvp/sim/Arena.hpp"

namespace object_fps_pvp::character {

namespace {

using File = MonsterModelFile;
template <typename Fields>
using Table = data::FieldTable<Fields, data::NoTables>;

const data::TextSpec kName{.notEmpty = true};

// A clip's two names, for each struct that has them.
template <typename Fields>
Table<Fields>& ClipFields(Table<Fields>& table) {
    return table.Text("model", &Fields::model, {"アニメーションのファイル", "Animation file"}, kName)
        .Help({"この動きが入っているアニメーションのファイル", "The animation file this move is in"})
        .Text("clip", &Fields::clip, {"クリップ", "Clip"}, kName)
        .Help({"ファイルの中にある、この動きの名前", "The name of this move in its file"});
}

const Table<File>& FileFields() {
    static const Table<File> table = [] {
        Table<sim::ClipRef> clip;
        ClipFields(clip);
        Table<File::Attack> attack;
        ClipFields(attack.Text("attack", &File::Attack::attack, {"攻撃", "Attack"}, kName)
                       .Help({"この動きを使う攻撃。モンスターの「攻撃」にある名前です", "The attack this is the move of, by its name among the monster's attacks"}));
        return Table<File>()
            .Version(1)
            .Id("id", &File::id, {"ID", "Id"}, sim::kMaxContentIdBytes)
            .Text("model", &File::model, {"モデル", "Model"}, kName)
            .Help({"モンスターの体として表示するモデル", "The model shown as the monster's body"})
            .Text("events", &File::events, {"アニメーションの印", "Animation marks"}, kName)
            .Help({"「hit」の印が、攻撃の当たる瞬間になります", "The mark \"hit\" is when an attack strikes"})
            .Boolean("private", &File::isPrivate, {"非公開のアニメーション", "Private animations"}, false)
            .Help({"非公開のアニメーションがないビルドでは、モンスターは箱で表示されます", "A build without the private animations shows the monsters as blocks"})
            .List("feet", &File::feet, {"足のボーン", "Foot bones"}, data::TextElement<data::NoTables>({"ボーン", "Bone"}, kName),
                  {.min = 2, .max = 2, .refusal = "is not two bones"})
            .Help({"歩く動きを、進んだ距離に合わせます。足がなければ未入力", "The walk goes with the ground covered. Empty for one without feet"})
            .Number("fade_seconds", &File::fadeSeconds, {"動きの切り替え時間", "Blend time"}, {.range = {.above = 0.0}, .initial = 0.15, .unit = "s"})
            .Help({"前の動きから次の動きに移り終わるまで", "How long one move takes to give way to the next"})
            .Group("stand", &File::stand, {"立つ", "Stand"}, clip)
            .Help({"ほかの動きがない間の動き", "What it does while it does nothing else"})
            .Group("walk", &File::walk, {"歩く", "Walk"}, clip)
            .Help({"未入力なら、立ったまま進みます", "If empty, it slides as it stands"})
            .Group("run", &File::run, {"走る", "Run"}, clip)
            .Help({"速く進むほど「歩く」から移ります。足のボーンが必要です。未入力なら、速くても歩きます",
                   "The faster it goes, the more it runs. Needs the foot bones. If empty, it walks however fast it goes"})
            .Group("hurt", &File::hurt, {"撃たれる", "Hurt"}, clip)
            .Help({"撃たれた瞬間の動き。未入力なら、体の色だけが変わります", "What it does as it is shot. If empty, only its colour changes"})
            .Group("fall", &File::fall, {"倒れる", "Fall"}, clip)
            .Help({"倒れるときの動き。未入力なら、死体の残るモンスターは立った姿勢のまま後ろに倒れます", "What it does as it dies. If empty, one that leaves a corpse goes over backward as it stands"})
            .List("attacks", &File::attacks, {"攻撃の動き", "Attacks"}, data::GroupElement({"攻撃", "Attack"}, attack), {.unique = "attack"})
            .Help({"動きのない攻撃は、立ったまま当たります", "An attack without a clip strikes as it stands"});
    }();
    return table;
}

} // namespace

data::ContentList MonsterModelList() {
    return {"monster_models", {"モンスターの見た目", "Monster looks"}, data::ListedFiles{"monster_models/monster_models.json", "monster_models"}};
}

data::RecordNote MonsterModelRecord() {
    return {.files = MonsterModelList(),
            .added = data::RecordNote::New{.file = "monster_models/{id}.json", .type = "text", .id = "object_fps_pvp.monster_model.{id}"},
            .id = "id",
            .fields = FileFields().Notes()};
}

std::optional<MonsterModelFile> ParseMonsterModel(const std::string_view text, data::Refusal& refusal) {
    return data::ReadOrRefuse(refusal, [&] {
        const auto document = data::ParseDocument(text);
        return FileFields().Read(data::AsObject(document.Root(), "the monster model"), {}, "the monster model");
    });
}

} // namespace object_fps_pvp::character
