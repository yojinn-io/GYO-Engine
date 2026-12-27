# 03 Module と Plugin の目録

使いたい機能から、どの Module を Link し、どれを製品に入れればよいかを引くための目録。
登録表の正本は `config/modules.csv` と `config/plugins.csv` である。この表と食い違うときは登録表が正しい。

列の読み方：

- **World**：○ は登録ユニットを持ち World に入る。— はライブラリだけ（Link して関数・型を使う）。
- **既定**：yes は製品が何も書かなくても入る。follow は依存するユニットが揃えば入る。no は `gyo_product_units` に書いたときだけ入る。
- **契約**：Design Invariants と Data Contract の正本（`docs/architecture/target/v2/`）。

## 1. 基礎：データ、ログ、計測

| Module | World | 既定 | 用途 | 契約 |
|---|---|---|---|---|
| `json` | — | no | JSON の読み書き（Engine 自身の Interface の裏に第三者ライブラリ） | [json](../architecture/target/v2/json.zh-Hant.md) |
| `logging` | — | no | ログの記録、Logger、sink、JSON lines 形式、致命的な経路の最後の書き込み | [logging](../architecture/target/v2/logging.zh-Hant.md) |
| `world_logging` | — | no | World 側のログ：`Forward` と、runner が受け取る Kernel の診断 | [logging](../architecture/target/v2/logging.zh-Hant.md) |
| `trace` | — | no | span：スレッドごとの段の積み重ね、親子、計時。ログとして書き出す | [trace](../architecture/target/v2/trace.zh-Hant.md) |
| `world_inspection` | — | no | 保守の窓口：World の登録と件数を、Kernel の公開読み取り面から読んでログに書く | [world-inspection](../architecture/target/v2/world-inspection.zh-Hant.md) |
| `save_version` | — | no | セーブの Version：現在の Version と、読み込みが受け付ける最古の Version | [save-version](../architecture/target/v2/save-version.zh-Hant.md) |
| `http` | — | no | 小さな HTTP/1.1 クライアント | [http](../architecture/target/v2/http.zh-Hant.md) |

## 2. World の土台：時間、Entity、状態

| Module | World | 既定 | 用途 | 契約 |
|---|---|---|---|---|
| `entity_ids` | ○ | yes | 既定の Entity 番号の配り手（`RangeAllotter`） | [entity-ids](../architecture/target/v2/entity-ids.zh-Hant.md) |
| `world_time` | ○ | yes | ゲーム時間の Resource（`RealTime`、`VirtualTime`、`ActiveTime`、`Tick`）、固定ステップ | [world-time](../architecture/target/v2/world-time.zh-Hant.md) |
| `state_machine` | — | no | World の大域状態：現在値、要求、enter／exit の Schedule、子状態、実行条件 | [state-machine](../architecture/target/v2/state-machine.zh-Hant.md) |
| `transform` | ○ | yes | Entity の姿勢：`Transform`、導出される `GlobalTransform`、親子への伝播 | [transform](../architecture/target/v2/transform.zh-Hant.md) |
| `camera` | ○ | yes | カメラの設定、目標、透視／正射影、2D／3D の印、座標の換算 | [camera](../architecture/target/v2/camera.zh-Hant.md) |
| `portal` | ○ | no | つながった二つの開口：片方に入った点・向き・回転がもう片方のどこに出るか、移動や ray が通り抜けたか | [portal](../architecture/target/v2/portal.zh-Hant.md) |
| `physics_3d` | ○ | no | 剛体のない 3D 物理：形、姿勢、ray・接触・shape cast の問い合わせ、静的な箱 | [physics-3d](../architecture/target/v2/physics-3d.zh-Hant.md) |

## 3. 入力と窓

| Module | World | 既定 | 用途 | 契約 |
|---|---|---|---|---|
| `input` | ○ | yes | キーボード、マウス、文字入力。backend が書く Message と、そこから保つ状態（`ButtonInput<KeyCode>`、`CursorPosition`） | [input](../architecture/target/v2/input.zh-Hant.md) |
| `window` | ○ | yes | 窓をデータとして：設定（`WindowSettings`）、backend が書く Message、状態、要求（`WindowRequest`） | [window](../architecture/target/v2/window.zh-Hant.md) |
| `window_camera` | ○ | yes | 窓の大きさを主カメラの目標の大きさに書く | [camera](../architecture/target/v2/camera.zh-Hant.md) |

窓を実際に出すのは Plugin の `sdl_window`（§9）。`input` と `window` はデータだけで、OS を知らない。

## 4. 資産

| Module | World | 既定 | 用途 | 契約 |
|---|---|---|---|---|
| `asset` | — | no | 資産の id、catalog の Data Contract、loader の Interface、ファイル全体の読み込み | [asset](../architecture/target/v2/asset.zh-Hant.md) |
| `world_asset` | ○ | yes | World 側：Product の `AssetStore`、各 World の `AssetRequests` と `AssetView` | [asset](../architecture/target/v2/asset.zh-Hant.md) |
| `image` | — | no | 画像（RGBA8、最上段が先）と png の loader | [image](../architecture/target/v2/image.zh-Hant.md) |
| `model` | — | no | モデルの CPU データ（節点、材質、skin mesh、clip）、姿勢の sample・blend・retarget、fbx の loader | [model](../architecture/target/v2/model.zh-Hant.md) |
| `voxel_map` | — | no | ツールが焼いた分割 voxel 地図の読み込み、検証、展開 | [voxel-map](../architecture/target/v2/voxel-map.zh-Hant.md) |
| `navigation` | — | no | ツールが焼いた歩ける面の読み込みと検証、最も近い歩ける点、経路の探索 | [navigation](../architecture/target/v2/navigation.zh-Hant.md) |

`world_asset` を使う製品は、`WA::AssetOptions`（`contentRoot` と `executor`）を `description.options` に入れる
（`games/object_connect/src/main.cpp:192`）。

## 5. 描画

描画は二つの World に分かれる。ゲームの World（source）が描くものを持ち、描画の World が毎フレームそれを抜き出して描く。

```text
ゲームの World（source）                 描画の World（extractFrom = source）
  world_render：Sprite、Shape2d、Mesh3d     render_world：抜き出しの Schedule、render のデータ
  visibility：カメラごとの可視判定    ──→   camera_render、sprite_render、mesh_render、effect_render、ui_render
                                              └ sdl_gpu（Plugin）が RenderCommands を GPU で描く
```

| Module | World | 既定 | 用途 | 契約 |
|---|---|---|---|---|
| `render` | — | no | 描く内容をデータとして：`RenderCommands`（2D／3D の pass）、`RenderMeshes`、`RenderTextures` | [render](../architecture/target/v2/render.zh-Hant.md) |
| `render_world` | ○ | no | 描画の World の中心：抜き出しの Schedule、render のデータ | [render](../architecture/target/v2/render.zh-Hant.md) |
| `world_render` | ○ | no | source World 側：描けるもの（`Sprite`、`Shape2d`、`Mesh3d`、`SkinPose`、`RenderLayers`）の登録 | [render](../architecture/target/v2/render.zh-Hant.md) |
| `visibility` | ○ | no | 3D カメラごとの `VisibleEntities`（AABB による culling） | [render](../architecture/target/v2/render.zh-Hant.md) |
| `portal_view` | ○ | no | `portal` の開口の向こうの絵：見るカメラと開口ごとに、向こう側のカメラ、絵、開口に貼る面。見えない間は描かない | [portal-view](../architecture/target/v2/portal-view.zh-Hant.md) |
| `camera_render` | ○ | no | source のカメラを描画の World へ毎フレーム抜き出す | [render](../architecture/target/v2/render.zh-Hant.md) |
| `sprite_render` | ○ | no | sprite と 2D 図形を抜き出し、一つの 2D pass にする | [render](../architecture/target/v2/render.zh-Hant.md) |
| `mesh_render` | ○ | no | `Mesh3d` と光を抜き出し、mesh を保持し、CPU で skin する | [render](../architecture/target/v2/render.zh-Hant.md) |
| `effect_render` | ○ | no | 粒子と軌跡を描画の World で動かす（source へは書き戻さない） | [render](../architecture/target/v2/render.zh-Hant.md) |
| `boot_logo` | ○ | follow | 起動 Logo：Engine の絵か作者の絵、最短時間、作者の `Hold`、fade | [boot-logo](../architecture/target/v2/boot-logo.zh-Hant.md) |

## 6. UI と文字

| Module | World | 既定 | 用途 | 契約 |
|---|---|---|---|---|
| `text` | — | no | 字体、shaping、改行、配置、glyph の atlas への rasterize | [text](../architecture/target/v2/text.zh-Hant.md) |
| `ui` | — | no | `gyo.ui` Data Contract、配置、実行時の木 | [ui](../architecture/target/v2/ui.zh-Hant.md) |
| `world_ui` | ○ | no | World 側：`UiRoot`、`UiBindings`、`UiAction` Message、UI の入力 | [ui](../architecture/target/v2/ui.zh-Hant.md) |
| `ui_render` | ○ | no | UI の描画リストと glyph atlas の変化を描画の World へ抜き出す | [ui](../architecture/target/v2/ui.zh-Hant.md) |
| `default_fonts` | — | no | Engine の字体（BIZ UDPGothic、Noto Sans CJK TC）をプログラムの中にバイト列として持つ | [default-fonts](../architecture/target/v2/default-fonts.zh-Hant.md) |
| `world_default_fonts` | ○ | follow | World を作るとき、Engine の字体を `UiText` の fallback に足す | [default-fonts](../architecture/target/v2/default-fonts.zh-Hant.md) |
| `performance_overlay` | — | no | 性能表示のデータ（直近 120 フレームの間隔） | [performance-overlay](../architecture/target/v2/performance-overlay.zh-Hant.md) |
| `world_performance_overlay` | ○ | no | UI のある World でフレーム間隔を測る | [performance-overlay](../architecture/target/v2/performance-overlay.zh-Hant.md) |
| `performance_overlay_render` | ○ | no | フレーム間隔のグラフを描画の World で描く | [performance-overlay](../architecture/target/v2/performance-overlay.zh-Hant.md) |

## 7. 音、動画、時間軸

| Module | World | 既定 | 用途 | 契約 |
|---|---|---|---|---|
| `audio` | — | no | mixer、共有される不変の clip、音の loader | [audio](../architecture/target/v2/audio.zh-Hant.md) |
| `animation` | — | no | 動画 Profile の選択（`gyo.animation_profile`、`gyo.animation_rules`）：`Compile`、`Resolve` | [animation](../architecture/target/v2/animation.zh-Hant.md) |
| `animation_model` | — | no | 骨格の上の Profile：`gyo.bone_masks`、`Bind` | [animation](../architecture/target/v2/animation.zh-Hant.md) |
| `timeline` | — | no | 時間軸をデータとして：曲線軌・区間軌・標記、`Validate`、sample、再生位置 | [timeline](../architecture/target/v2/timeline.zh-Hant.md) |
| `world_timeline` | ○ | no | World 側：`TimelinePlayer`、`TimelineBindings`、標記・終了の Message | [timeline](../architecture/target/v2/timeline.zh-Hant.md) |
| `timeline_model` | ○ | no | `model.node` 区間軌がモデルの節点の姿勢を書く | [timeline](../architecture/target/v2/timeline.zh-Hant.md) |

音を実際に出すのは Plugin の `sdl_audio`（§9）。

## 8. ネットワーク、権威、回滾

| Module | World | 既定 | 用途 | 契約 |
|---|---|---|---|---|
| `rollback` | ○ | yes | World を前のステップへ戻して再実行する：公開の登録と戦略の Interface | [rollback](../architecture/target/v2/rollback.zh-Hant.md) |
| `authority` | ○ | yes | 誰がゲームの状態を決めるか（World ごとの戦略）、判断データの登録、一致の指紋 | [authority](../architecture/target/v2/authority.zh-Hant.md) |
| `net` | ○ | yes | Link（UDP とメモリ内）、transport（ack、二つの channel、分割、破棄の計数）、handshake | [net](../architecture/target/v2/net.zh-Hant.md) |

既定で入るが、使わない製品では何もしない。一人用のゲームが複雑さを払わないことは GYO2 の目標の一つである。

## 9. Plugin（`plugins/`）

| Plugin | World | 用途 | 契約 |
|---|---|---|---|
| `sdl` | — | SDL3 本体（GYO の patch 付き）。`sdl*` Plugin を選んだときだけビルドされる | [sdl](../architecture/target/v2/sdl.zh-Hant.md) |
| `sdl_window` | ○ | 窓、OS の event を `input` と `window` の Message に、要求の適用、窓の runner | [sdl](../architecture/target/v2/sdl.zh-Hant.md) |
| `sdl_audio` | ○ | 音の出力：mixer を作る、音の loader を登録、既定の再生装置を開く | [sdl](../architecture/target/v2/sdl.zh-Hant.md) |
| `sdl_gpu` | ○ | `RenderCommands` を SDL_GPU で窓に描く（device、swapchain、texture、shader） | [sdl](../architecture/target/v2/sdl.zh-Hant.md) |
| `cvtt` | ○ | 圧縮 texture と mip：ビルド時に png を ktx2（BC7／BC5）にする、ktx2 の loader | [cvtt](../architecture/target/v2/cvtt.zh-Hant.md) |
| `recast` | — | 体が歩ける面を箱から作る（Recast）。`voxel_map_editor` だけが link する | [navigation](../architecture/target/v2/navigation.zh-Hant.md) |
| `ink` | — | ink の物語（inkcpp）：台詞、選択肢、命令、外からの seed、セーブ | [ink](../architecture/target/v2/ink.zh-Hant.md) |
| `imgui` | — | ツール用の Dear ImGui（CJK 字体入り） | — |
| `world_imgui` | ○ | source World の Dear ImGui：context、入力と窓の供給、描画データの写し | — |
| `imgui_render` | ○ | Dear ImGui の描画データを描画の World の一つの 2D pass で描く | — |

## 10. よく使う組み合わせ

| 作るもの | `gyo_product_units` に書くもの | Link するもの（例） | 参考 |
|---|---|---|---|
| 窓を出すだけ | `PLUGINS sdl_window` | `GYO::Input` `GYO::Window` | [`examples/sdl_window`](../../examples/sdl_window/main.cpp) |
| 2D ゲーム | `MODULES render_world PLUGINS sdl_window sdl_audio sdl_gpu` | `GYO::Render` `GYO::RenderWorld` `GYO::Asset` `GYO::WorldAsset` `GYO::Audio` `GYO::Text` | `games/object_connect` |
| 窓の設定画面 | `MODULES render_world PLUGINS sdl_window sdl_gpu` | `GYO::Render` | [`examples/window_mode`](../../examples/window_mode/main.cpp) |
| ツールの UI（Dear ImGui） | `MODULES render_world world_render camera_render PLUGINS sdl_window sdl_gpu world_imgui imgui_render` | `GYO::WorldImgui` `GYO::Imgui` `GYO::Input` `GYO::Window` `GYO::Camera` `GYO::Transform` | [`examples/imgui_text_input`](../../examples/imgui_text_input/) |
| 窓のないサーバー | `MODULES physics_3d`（既定の Module に加えて必要なものだけ） | `GYO::Net` など | `games/object_fps_pvp` の `match`（`CMakeLists.txt:152`） |

組み合わせの正確な行は各例の `CMakeLists.txt` を見る（[04](04-examples.ja.md)）。
