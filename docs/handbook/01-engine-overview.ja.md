# 01 Engine の全体像

この章は、GYO2 の Engine がどの部品でできていて、作者のコードがどこに入るかを説明する。
約束（Design Invariants）は各文書が正本である。この章は地図として読む。

## 1. 層

`engine/` は層ごとに分かれ、依存は下向きだけである（正本：`docs/architecture/README.md` の〈Layers and dependencies〉）。

```text
games/ tools/ examples/        製品（作者のコード）
        │
plugins/                       Plugin：第三者のもの（SDL、Dear ImGui など）をつなぐ
        │
engine/modules/                Module：我々が保守し、Interface も我々のもの
        │
engine/orchestration/          編排層：Product と World を組み立てて回す
        │
engine/ecs/                    Kernel（ECS）と entity の保存
        │
engine/core/                   base、math、os、io、time、threads（ECS を知らない）
```

| 層 | 何がある | 作者が直接使う場面 |
|---|---|---|
| `engine/core/` | `Result`／`Error`、`Log`、`GYO_ASSERT`、数学型（`Vec3`、`Quaternion`、`Matrix4`）、ファイル、ソケット、スレッド | どこでも |
| `engine/ecs/` | `World`、`Registrar`、System の引数（`Query`、`Res`、`Commands` など） | System を書くとき |
| `engine/orchestration/` | `Product`、`ProductDescription`、`WorldDescription`、`Module`／`Plugin` の基底 | `main` と World の組み立て |
| `engine/modules/` | 時間、入力、窓、資産、描画、UI、音、ネットワーク…（[03](03-modules.ja.md)） | 必要な機能を選んで使う |
| `plugins/` | SDL の窓・音・GPU、Dear ImGui | 窓や描画を実際に出すとき |

include は層に関係なく `engine/<unit>/<header>` の形で書く（例：`#include "engine/kernel/Kernel.hpp"`）。

## 2. Kernel：Engine の中心は ECS

Kernel の責務は ECS である。ゲームの状態はすべて World の中に置き、System が読み書きする。

| 概念 | 何か | 登録 | System での受け取り |
|---|---|---|---|
| Entity | 番号（`EntityId`）。それ自体はデータを持たない | — | `Query::Entities()` で得る |
| Component | Entity に付けるデータ（位置、体力など） | `r.Component<T>({.name = "T"})` | `Query<Read<T>>`、`Query<Write<T>>` |
| Resource | World に一つだけのデータ（時間、入力の状態など） | `r.Resource<T>({.name = "T"})` | `Res<T>`（読む）、`ResMut<T>`（書く） |
| Message | System から System へ流す記録（キーが押された、など） | `r.Message<M>(...)` | `MessageReader<M>`、`MessageWriter<M>` |
| Event／Observer | 起きたことに反応する関数 | `r.Event<E>(...)`、`r.Observer(...)` | `Commands::Trigger` |
| System | World を読み書きする関数 | `r.AddSystem<&Fn>(options)` | — |
| Schedule と stage | System を並べる順番の枠 | `r.Schedule(...)` | — |

登録は `Registrar`（`engine/ecs/kernel/include/engine/kernel/Registry.hpp:231` 以降）、
System の引数は `engine/ecs/kernel/include/engine/kernel/Params.hpp` にある。

### 2.1 System は普通の関数

System は引数で「何を読み、何を書くか」を宣言する関数である。戻り値は `SystemResult`
（`Result<void, KernelError>`、`SystemTraits.hpp:26`）。

```cpp
// examples/sdl_window/main.cpp:37
K::SystemResult Play(K::Res<I::ButtonInput<I::KeyCode>> keys, K::Res<I::CursorPosition> cursor,
                     K::ResMut<W::WindowRequest> window, K::ResMut<FramesLeft> left) {
    if (keys->JustPressed(I::KeyCode::Escape)) window->close = true;
    ...
    return {};
}
```

Kernel は引数の型から読み書きを知り、System 同士の衝突と順序を決める。
引数に書いていないものには触れない。

主な引数（`Params.hpp`）：

| 引数 | 意味 |
|---|---|
| `Query<Read<A>, Write<B>, With<C>, Without<D>, Changed<E>, Added<F>>` | 条件に合う Entity を `EntityId` の昇順で回す。`ForEach`、`Get`、`GetMut` |
| `Res<T>`／`ResMut<T>` | Resource を読む／書く。`ResMut` は値を取った時点で変更として記録する |
| `MessageReader<M>`／`MessageWriter<M>` | 前回読んだ位置より後の記録を読む／記録を書く |
| `Commands` | 後で適用する変更（Component の追加・削除、Resource の設定、Event の発火） |
| `Spawn<Bundle<A, B>>`／`Despawn` | Entity を作る／消す（後で適用される） |
| `Local<T>` | その System だけが持つ状態 |

### 2.2 変更はすぐには見えない

`Commands`、`Spawn`、`Despawn` の変更は記録され、Schedule の同期点（sync point）でまとめて適用される。
同じ System の中で、作った Entity をすぐ読むことはできない。
適用の順番は決まっている（記録の順と Entity の番号）。そのため、同じ入力からは同じ結果になる。

## 3. 編排層：Product と World

編排層（`engine/orchestration/`）は、Module と作者の登録を集めて World を作り、回す。
正本：[`target/v2/orchestration.zh-Hant.md`](../architecture/target/v2/orchestration.zh-Hant.md)。

```text
ProductDescription                 一つのプログラム（ゲーム、サーバー、ツール）
├── options                         Module に渡す設定（窓の大きさなど）
├── configure                       作者の Product 単位の設定
└── worlds[]                        World の記述（最初の World でゲームの初期化が走る）
    └── WorldDescription
        ├── name                    Product の中で一意
        ├── skeleton                既定の Schedule の骨組み（Default／Off）
        ├── build                   作者の登録（Component、System…）
        ├── frame                   毎フレーム回す Schedule の名前
        ├── prepare                 World を作った直後の初期値の設定
        └── extractFrom             描画用 World が抜き出す元の World
```

`Product::Build` が全ユニットの登録を集めて検査し、失敗すれば `ProductStartupReport` を返す。
成功すれば `Product::Run` が runner を一度呼ぶ（`Product.hpp:143`、`:150`）。
runner は、窓の Plugin を使う場合はその Plugin のもの、使わない場合は既定のもの（1 フレーム）である。

### 3.1 既定の Schedule の骨組み

`skeleton = ScheduleSkeleton::Default`（既定）では、各 World に次の Schedule が宣言される
（`engine/orchestration/include/engine/orchestration/ScheduleSkeleton.hpp:29`、Bevy の `Main` と `FixedMain` に倣う）。

```text
Main（毎フレーム）
  First → PreUpdate → FixedMainLoop → Update → PostUpdate → Last
                           │
                           └─ FixedUpdate（固定ステップ、world_time が回す）
```

作者の System は普通 `Main` の `Update` に置く。固定ステップで動かすもの（物理、ネットワークの tick）は `FixedUpdate` に置く。
名前は `O::DefaultSchedules::frame`、`O::DefaultSchedules::update` などの定数で書く。

### 3.2 World は一つとは限らない

一つの Product が複数の World を持てる。代表的な形：

- ゲームの World と描画の World：描画の World は `extractFrom` でゲームの World から描くものを抜き出す（`render_world`）。
- サーバーとクライアントの World：テストやローカル対戦で、同じプロセスに両方を置く。

World の置き換え（`Product::ReplaceWorld`）で、セーブの読み込みや場面の切り替えをする。

## 4. Module と Plugin

| | Module | Plugin |
|---|---|---|
| 何か | 我々が保守する部品。Interface も我々が決める | 第三者のもの（SDL、Dear ImGui）をつなぐ部品 |
| 置き場所 | `engine/modules/<name>/` | `plugins/<name>/` |
| 登録表 | `config/modules.csv` | `config/plugins.csv` |
| 依存 | Plugin に依存しない | Module に依存してよい |
| 既定で入るか | `default=yes` の行は入る。`follow` は依存が揃えば入る | 製品が選んだときだけ |

登録表の列（`build/cmake/GyoUnitRegistry.cmake` 冒頭のコメント）：

- `library_only=yes`：ライブラリだけ。World には入らない（例：`json`、`asset`、`text`）。
- `library_only=no`：登録ユニット（`Module` または `Plugin` の派生クラス）を持ち、World に入る（例：`world_time`、`input`）。
- `default`：`yes`／`follow`／`no`。

製品は CMake で使う Module と Plugin を宣言する。

```cmake
# games/object_connect/CMakeLists.txt の最後
gyo_product_units(${object_connect_main} MODULES render_world PLUGINS sdl_window sdl_audio sdl_gpu)
```

これで `MakeRegisteredUnits()` が生成され、`main` は `O::Product::Build(description, O::MakeRegisteredUnits())` と呼ぶ。

### 4.1 登録ユニットの一生

登録ユニット（`engine/orchestration/include/engine/orchestration/detail/RegistrationUnit.hpp:30`）は、編排層が次の順で呼ぶ。

```text
Configure(ProductSetup&)        Product に一度：runner の設置、ゲームの初期化への追加
  └ World ごとに
     Build(WorldSetup&)         登録、設定の読み取り、frame への追加、prepare の追加
     （Kernel の BuildPlans）
     Finish(FrozenRegistry, WorldFinish&)   登録の結果を読む。もう登録はできない
     Check(FrozenRegistry, WorldCheck&)     全ユニットの Finish の後：戦略の検査
```

作者の `WorldDescription::build` は、全ユニットの `Build` の後に呼ばれる。
そのため作者は、Module が登録した Component や Resource をそのまま使える。

## 5. 外部ライブラリは adapter の中だけ

第三者のライブラリの型と呼び出しは、その adapter（`src/adapters/<lib>/`）の中にだけ現れる。
例：`image` の stb_image、`model` の ufbx、`text` の FreeType／HarfBuzz。
作者のゲームが外部ライブラリを使うときも同じ形にする（例：`games/object_connect/src/adapters/fast_float/`）。

## 次に読むもの

- ゲームを作る：[02-author-guide.ja.md](02-author-guide.ja.md)
- 使える Module を探す：[03-modules.ja.md](03-modules.ja.md)
