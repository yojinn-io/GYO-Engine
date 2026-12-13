# 02 作者の手引き：ゲームを作る

この章は、`games/` に新しいゲームを置き、World を組み立て、System を書くまでを順に説明する。
全体像は [01](01-engine-overview.ja.md) を先に読む。

## 1. ゲームの置き場所と登録

ゲームはリポジトリの中のソースプロジェクトである。外部の SDK は要らない。

```text
config/games.csv                 ゲームの登録（1 行）
games/my_game/
  CMakeLists.txt                 Target と Link だけ
  project.json                   表示名など
  src/ include/                  ゲームのコード
assets/my_game/                  実行時の Content（ある場合）
  content.json
  asset_catalog.json
```

名前は `[a-z][a-z0-9_]*`。ディレクトリは名前から決まり、`games.csv` の行がないゲームはビルドされない。

```csv
name,description,version,enabled,windows,linux,macos
my_game,My game,0.1.0,1,1,1,1
```

```json
{
  "version": 1,
  "display_name": "My Game",
  "components": []
}
```

`CMakeLists.txt` の実例（`games/object_connect/CMakeLists.txt`）：

```cmake
gyo_game_project()

gyo_game_add_library(world OUT_TARGET object_connect_world
    PUBLIC_LIBRARIES ${object_connect_logic} GYO::Kernel GYO::Orchestration GYO::StateMachine GYO::WorldTime
    SOURCES src/world/ObjectConnectWorld.cpp)

gyo_game_add_executable(main MAIN OUT_TARGET object_connect_main
    LIBRARIES ${object_connect_runtime} GYO::OS GYO::Threads
    SOURCES src/main.cpp)

# この製品が持つ Module（default=no のもの）と Plugin
gyo_product_units(${object_connect_main} MODULES render_world PLUGINS sdl_window sdl_audio sdl_gpu)
```

- Link する名前は `config/modules.csv` の `target` 列（`GYO::Kernel`、`GYO::WorldTime` など）。
- `gyo_product_units` は、その実行ファイルが World に入れるユニットの表 `MakeRegisteredUnits()` を生成する。
  `default=yes` の Module（`world_time`、`input`、`window`、`transform`、`camera` など）は書かなくても入る。
- 生成されるヘッダの定数：`GYO_GAME_ID`、`GYO_GAME_DISPLAY_NAME`、`GYO_GAME_ASSETS`（`build/cmake/GyoGameProject.cmake:35`）。

ビルド：

```bash
cmake --preset dev -DGYO_GAMES=my_game -DGYO_TOOLS=
```

```bash
cmake --build --preset dev --target gyo_my_game
```

> 注：`docs/creating_games.md` には master 時代の記述（`GYO::Engine`、`SDL_RENDERER` の components）が残っている。
> gyo2 では上の形（個別の `GYO::*` と `gyo_product_units`）が正しい。

## 2. `main` の形

Engine は `main` を持たない。製品の `main` が Product を作り、走らせ、終わり方を決める。
最小の形は [`examples/orchestration/product_main.cpp`](../../examples/orchestration/product_main.cpp)（99 行）。

```cpp
// examples/orchestration/product_main.cpp:81
auto built = O::Product::Build(Describe(breakFrame), O::RegisteredUnits{});
if (!built) {
    const O::ProductStartupReport& report = built.error();
    LogError("the Product did not start: " + report.message + ...);
    return 1;
}
O::RunnerExit exit;
{
    // Destroy the Product and its Worlds before main returns.
    std::unique_ptr<O::Product> product = std::move(built).value();
    exit = product->Run();
}
if (exit.code == O::RunnerExitCode::Failure) {
    LogError(exit.reason);
    return 1;
}
return 0;
```

- Module を使う製品は `O::RegisteredUnits{}` の代わりに `O::MakeRegisteredUnits()` を渡す。
- 起動の失敗は `report.unitErrors` に各ユニットのエラーが入る（`games/object_connect/src/main.cpp:229`）。
- Product は `main` が戻る前に破棄する（スコープで囲む）。

## 3. World を組み立てる

`WorldDescription::build` が作者の登録である。全 Module の登録の後に呼ばれる。

```cpp
// examples/sdl_window/main.cpp:49（要約）
O::WorldDescription world;
world.name = "Main";
world.build = [frames](O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Resource<FramesLeft>({.name = "FramesLeft"});        // 1. 型を登録する

    K::SystemOptions play;                                  // 2. System を Schedule に置く
    play.name = "Play";
    K::Mount mount;
    mount.schedule = std::string(O::DefaultSchedules::frame);   // "Main"
    mount.stage = std::string(O::DefaultSchedules::update);     // "Update"
    play.mounts.push_back(std::move(mount));
    r.AddSystem<&Play>(std::move(play));

    setup.Prepare([frames](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        w.SetResource(FramesLeft{frames});                  // 3. 初期値を入れる
        return {};
    });
};
```

| 手順 | API | 注意 |
|---|---|---|
| 型の登録 | `r.Component<T>`、`r.Resource<T>`、`r.Message<M>` | 名前は World の中で一意 |
| System の配置 | `K::SystemOptions` と `K::Mount`（Schedule、stage、条件） | 一つの System を複数の場所に置ける（`mounts`） |
| 初期値 | `setup.Prepare(fn)` | World ができた直後、Module の prepare の後に走る |
| Module の設定 | `description.options.Set(settings)` | 例：`W::WindowSettings`、`WA::AssetOptions` |
| Product 単位の設定 | `description.configure` | loader の追加など（`games/object_connect/src/main.cpp:173`） |

### 3.1 生成中とゲーム中を分ける

World は作られた瞬間から「生成中」（generating）である。資産の読み込みや起動 Logo の間はこの状態が続く。
ゲームのロジックは条件 `O::AfterGenerating()` を付けて置く（`engine/orchestration/include/engine/orchestration/WorldGeneration.hpp`）。

```cpp
// games/object_connect/src/main.cpp:141
mount.conditions = {O::AfterGenerating()};
```

生成の System は `O::WhileGenerating()` を付け、まだ終わらないときは `Hold()` を呼ぶ。誰も Hold しない最初のフレームで生成が終わる。

## 4. System を書く

```cpp
namespace WT = GYO::Engine::WorldTime;

// Velocity の分だけ Position を進める。ActiveTime は「いま System が読む時間」：
// フレームの中では仮想時間、固定ステップの中ではステップの長さ（TimeTypes.hpp:92）。
K::SystemResult Move(K::Query<K::Write<Position>, K::Read<Velocity>> q, K::Res<WT::ActiveTime> time) {
    const double seconds = static_cast<double>(time->delta) / 1e9;   // Nanoseconds（int64）
    q.ForEach([&](K::EntityId, K::Mut<Position> p, const Velocity& v) {
        p->x += static_cast<float>(v.x * seconds);
    });
    return {};
}
```

時間の Resource（`RealTime`、`VirtualTime`、`ActiveTime`、`Tick` など）の意味と約束は
[world-time.zh-Hant.md](../architecture/target/v2/world-time.zh-Hant.md) を見る。

決まりごと：

- 引数に書いたものだけに触れる。読むだけなら `Read`／`Res`、書くなら `Write`／`ResMut`。
  書く必要のない引数を `Write` にすると、他の System との衝突が増える。
- Entity の作成・削除と Component の追加・削除は `Commands`／`Spawn`／`Despawn` で記録する。
  適用は同期点（[01 §2.2](01-engine-overview.ja.md#22-変更はすぐには見えない)）。
- `ResMut` は値を取った時点で「変更された」と記録される。変える必要がないときは `Read()` で読む
  （`examples/sdl_window/main.cpp:44` の `window.Read().title != title` の形）。
- System の中で時計（`std::chrono::steady_clock` など）や乱数を直接読まない。時間は `world_time` の Resource から読む。
- `Local<T>` は World の外の状態で、hash も回滾もされない。診断の計数には使えるが、シミュレーションの状態は Resource に置く
  （`examples/ecs_basics/main.cpp` の `SpawnBall` と `Report`）。
- 同じものを書く二つの System には、`Mount::before`／`after` で順序を書く。書かないと登録順で決まる。

### 4.1 World の状態と hash

World の状態は `World::Summary` で hash できる（回滾、権威、テストの比較で使う）。
作者の型は、型の隣に `HashValue` を書く（`engine/ecs/kernel/include/engine/kernel/Hash.hpp` 冒頭）。

```cpp
struct Health { std::int32_t current; std::int32_t max; };
void HashValue(GYO::Kernel::Hasher& h, const Health& v) { HashValue(h, v.current); HashValue(h, v.max); }
```

シミュレーションの状態でない型（handle、cache、example の補助）は、型に `kInSummary = false` を書く。

```cpp
// examples/sdl_window/main.cpp:32
struct FramesLeft {
    static constexpr bool kInSummary = false;
    std::int64_t value = -1;
};
```

## 5. エラーとログ

| 種類 | 何か | 書き方 |
|---|---|---|
| Runtime Error | 外のデータが悪い、環境が失敗した | `Base::Result<T, E>` を返す。`E` は module の enum の code を持つ（`engine/core/base/include/engine/base/Error.hpp`） |
| Programmer Error | 前提が破れた、API の誤用 | `GYO_ASSERT(cond)`。すべてのビルド構成で評価され、失敗すると止まる |
| 診断 | 人が読む情報 | `Base::Log(level, category, text)`。制御の流れを変えない |

正本：`docs/architecture/error-handling.md`。

System が `Err` を返すと、その World は壊れたものとして扱われ、Product が終わる。
`Product::Run` は `RunnerExitCode::Failure` と理由を返す。どう終わるか（ログを書いて終了する、メニューに戻る）は `main` が決める。
Engine はエラーの扱いを決めない。何が起きたかを上へ返すだけである。

## 6. 次に

- 窓、入力、描画、音を使う：[03-modules.ja.md](03-modules.ja.md)
- 実際に動く形を読む：[04-examples.ja.md](04-examples.ja.md)
- 自分で Module を書く：[01 §4.1](01-engine-overview.ja.md#41-登録ユニットの一生) の一生と、
  [`target/v2/orchestration.zh-Hant.md`](../architecture/target/v2/orchestration.zh-Hant.md) の O-1〜O-11。
