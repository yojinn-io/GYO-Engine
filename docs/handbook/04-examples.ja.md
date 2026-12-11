# 04 example とゲームの読み方

`examples/` は、製品が Engine をどう使うかを示すプログラムである。Engine の一部でも Test でもない。
それぞれが独立した実行ファイルで、製品と同じ形で Engine を Link する（`examples/README.md`）。
`-DGYO_BUILD_EXAMPLES=ON` でビルドされる（`BUILD_TESTING` が ON なら既定で ON。CI で常にコンパイルされる）。

## 1. どれから読むか

```text
ecs_basics               Kernel の基本：Component、Query、Spawn、Commands、Message。窓なし
   │
product_main（99 行）     main の形とエラーの扱い。Module なし
   │
sdl_window（107 行）      既定の Module＋窓の Plugin。System 一つで入力を読み、窓に要求を書く
   │
window_mode（252 行）     描画の World を足す：2D pass、letterbox、VSync
   │
imgui_text_input（234 行）ツールの形：文書の World と描画の World の二つ
   │
games/object_connect      完成した 2D ゲーム：資産、生成中の待ち、メニュー、音、描画
games/object_fps_pvp      ネットワーク対戦：client と match の二つの実行ファイル
```

## 2. 各 example

### 2.0 `examples/ecs_basics/main.cpp`

- **示すもの**：Kernel の基本を一つの World で。窓も描画もない。
  フレーム 0 は World の生成中なのでゲームの System は待つ（`AfterGenerating()`）。その後三フレームにわたって玉を一つずつ作り、
  玉は動き、疲れると一フレーム止まり、寿命が尽きると消える。毎フレーム一行を出力する。
- **読むところ**：
  - 型の登録：Component 4 つ（`Tired` はデータのない tag）、Resource `Stats`、Message `Expired`。それぞれの隣に `HashValue`。
  - `GameAt`：ゲームの System の Mount に `O::AfterGenerating()` を付ける（[02 §3.1](02-author-guide.ja.md#31-生成中とゲーム中を分ける)）。
  - `SpawnBall`：`Spawn<Bundle<...>>`。いつ作るかは World の中の Resource `Stats` で決める。
    `Local` は World の外にあり、hash も回滾もされないので、シミュレーションの状態には使わない。
  - `MoveBalls`：`Query<Write<Position>, Read<Velocity>, Without<Tired>>`。`ForEach` には `Mut<Position>` と `const Velocity&` が渡る。
  - `AgeBalls`：`Commands::Insert` で `Tired` を付け、`MessageWriter<Expired>` で寿命の終わりを知らせる。
  - `RemoveExpired`：`after = {AgeBallsSystem{}, SpawnBallSystem{}}` で順序を明示し、同じフレームで Message を読んで `Despawn`。
    同じ Resource を書く System の順序を書かないと、登録順で決まる（Kernel は登録順によらない結果を約束しない）。
  - `Report`：`Local<int>`（その Mount だけの状態）。診断の計数には使ってよい。
  - `main`：`Product::Run` の代わりに、保持者が `RunFrame` を 8 回呼ぶ。最後に World の Resource を読んで確かめる。
- **出力で確かめること**：
  - Update で作った玉は、stage の終わりの同期点の後に現れる。同じフレームの `Report`（Last）には見えるが、`MoveBalls` が動かすのは次のフレームから。
  - `Tired` の追加も同期点で適用され、その後 `Without<Tired>` によって動かなくなる（同じ位置で二回 `(tired)` と出る）。
- **Test**：`ecs_basics.example`（label `cpu`）。3 個作って 3 個消えたことを確かめる。

### 2.1 `examples/orchestration/product_main.cpp`

- **示すもの**：製品の `main`。Product を作り、既定の runner で回し、終わり方（ログを一度書き、終了コードを選ぶ）を決める。
- **読むところ**：
  - `Describe`（`:53`）：`ScheduleSkeleton::Off` で自分の Schedule を宣言する最小の World。
  - `main`（`:78`）：`Product::Build` の失敗と `RunnerExit` の扱い。
- **試す**：`gyo_example_product_main bad` で System が `Err` を返したときの終わり方を見る。

### 2.2 `examples/sdl_window/main.cpp`

- **示すもの**：既定の Module（`input`、`window` など）と `sdl_window` Plugin。
  ゲームは `input` の状態を読み、`window` の要求を書く。OS の event を汲むのは Plugin の runner である。
- **読むところ**：
  - `Play`（`:37`）：`Res` と `ResMut` の使い分け。`ResMut` を変えないときは `Read()` で読む（`:44`）。
  - `Describe`（`:49`）：System を `Main/Update` に置く、`Prepare` で初期値、`options.Set` で窓の設定。
- **CMake**：`gyo_product_units(gyo_example_sdl_window PLUGINS sdl_window)`。
- **Test**：`sdl_window.example`（SDL の dummy driver、label `cpu`）。

### 2.3 `examples/window_mode/main.cpp`

- **示すもの**：設定画面の三つの切り替え（全画面／窓、四つの大きさ、VSync）を、1280x720 の絵を letterbox した窓で。
  一つの World に既定の Module、`render_world`、`sdl_window`、`sdl_gpu`。
- **読むところ**：`window` の `SetWindowMode`／`ResizeWindow`、`render` の `Presentation`、`camera` の `Letterbox`。
- **Test**：`window_mode.example`（label `gpu`。L1 では Linux の Lavapipe で走る）。

### 2.4 `examples/imgui_text_input/main.cpp`

- **示すもの**：ツールの Product の形。文書の World（`world_imgui`、`sdl_window`）と、
  それを `extractFrom` する描画の World（`imgui_render`、`sdl_gpu`）。入力法（IME）の確認にも使う。
- **読むところ**：二つの `WorldDescription` と `extractFrom`。`input` の `TextInputRequest`。
- **Test**：`imgui_text_input.example`（label `gpu`）。

### 2.5 `games/object_connect`

完成した 2D パズル。層の分け方が作者の参考になる（`games/object_connect/CMakeLists.txt` 冒頭）。

| ライブラリ | 何を持つか | Engine への依存 |
|---|---|---|
| `logic` | ゲームの規則とシミュレーション | なし（Engine の部品を Link しない） |
| `world` | ゲームを World に登録：Resource、Message、1 フレームの System | `Kernel`、`Orchestration`、`StateMachine`、`WorldTime` |
| `runtime` | 窓付きのゲーム：資産、入力、メニュー、音、描画 | `Asset`、`Audio`、`Render`、`Text`、`Window` など |
| `main` | プログラム | Plugin の `sdl_window`、`sdl_audio`、`sdl_gpu` |

- **読むところ**：
  - `include/object_connect/world/ObjectConnectWorld.hpp` 冒頭：System の並びと、`ActiveTime` の読み方。
  - `include/object_connect/runtime/RuntimeWorld.hpp` 冒頭：生成中に資産を待つ `LoadGameData`（`Hold`）と、`Main/Update`・`Main/Last` の役割。
  - `src/main.cpp:132`：`Describe`。`AfterGenerating`、`configure`、`WindowSettings`、`SDLWindowOptions`、`AssetOptions`。
- **規則を Engine から離す**：`logic` は Engine を知らないので、World なしで Test できる（`tests/object_connect/`）。

### 2.6 `games/object_fps_pvp`

ネットワーク対戦。client（`main`）と server（`match`）が別の実行ファイルで、
`match` は窓を持たず `MODULES physics_3d` だけを足す（`games/object_fps_pvp/CMakeLists.txt:144`、`:152`）。
`net`、`authority`、`rollback` の使い方はここを読む。

## 3. まだ無い example（作る順）

Engine の機能のうち、example で示されていないもの。上から順に `examples/` に足していく。

| # | example | 示すもの | 主な Module | 状態 |
|---|---|---|---|---|
| 1 | `ecs_basics` | Component、Query、Commands、Spawn／Despawn、Message、Local。窓なし | Kernel、編排層 | 済（§2.0） |
| 2 | `fixed_step` | `FixedUpdate` と `ActiveTime`、`Tick`、一時停止と速度 | `world_time` | 未 |
| 3 | `game_states` | メニュー → プレイ → 結果の状態遷移、enter／exit の Schedule | `state_machine` | 未 |
| 4 | `sprite_2d` | source World と描画の World、sprite と 2D 図形、カメラ | `world_render`、`sprite_render`、`render_world` | 未 |
| 5 | `asset_loading` | catalog、`AssetRequests`、生成中の待ち（`Hold`） | `asset`、`world_asset` | 未 |
| 6 | `ui_basics` | `gyo.ui` の文書、`UiBindings`、`UiAction` | `ui`、`world_ui`、`ui_render` | 未 |
| 7 | `audio_play` | clip を読んで鳴らす | `audio`、`sdl_audio` | 未 |
| 8 | `mesh_3d` | 3D の mesh、光、透視カメラ、visibility | `mesh_render`、`visibility` | 未 |
| 9 | `my_module` | 自分の Module（登録ユニット）を書いて製品に入れる | 編排層 | 未（要確認：登録ユニットは登録表の行と組になるため、example だけの Module を置けるかを先に調べる） |
| 10 | `net_loopback` | メモリ内の Link で server と client の World を一つのプロセスに | `net`、`authority`、`rollback` | 未 |

各 example は、作ったときにこの表の「状態」を更新し、§2 に読み方を足す。
