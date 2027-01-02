# PvP 素材標準（object_fps_pvp）

更新：2027-01-02（第 3.2 節：玩家也能寫 `step_height`，出貨值 0.26：`v8-product-pvp-player-step-quarter`）；2027-01-01（`character.json` version 21、`hitbox.json` version 4，第 2、3 節加 `monster_models/`，加第 3.12 節有模型的怪物：`v8-product-pvp-monster-model-data`）；2027-01-01（`character.json` version 19，第 3.6 節加丟出去的招式 `bolt`：`v8-product-pvp-monster-bolt`）；2027-01-01（第 3.10 節加 `turned_away_seconds`：認出你之後，轉開身體也還看得到你幾秒：`v8-product-pvp-monster-keeps-noticed`）；2027-01-01（第 3.9 節：浮靈沒有腳步聲；第 3.11 節加浮靈跟丟以後怎麼走：`v8-product-pvp-monster-melee-brains`）；2027-01-01（第 3.6 節加 `facing_degrees`，加兩個大腦 `leaper`、`crusher`：`v8-product-pvp-monster-melee-brains`）；2027-01-01（大腦 version 5，第 3.11 節加「在附近挑地方」`places`、`next` 與條件 `target_beyond`：`v8-product-pvp-monster-melee-brains`）；2027-01-01（第 2、3 節加環境音 `ambience`：`v8-product-pvp-bgm`）；2026-12-31（第 2 節的規則樹 `rules/player_actions_none.json` 換成 `player_actions_safehouse.json`：`v8-product-pvp-save-safehouse-taken`）；2026-12-31（第 2 節加 `maps-src/` 與 `_editor/`：`v8-arch-gyo2-tools-handoff`）；2026-12-31（`character.json` version 18 不再有 `animation_binding`、`hitbox.json` version 3 骨頭上的位置是公尺：`v8-arch-gyo2-asset-real-size`）；2026-12-31（大腦 version 4，加第 3.11 節怪物巡邏與可以關掉的行為：`v8-product-pvp-monster-patrol`）；2026-12-31（大腦 version 3，加第 3.10 節怪物怎麼察覺：`v8-product-pvp-monster-notice`）；2026-12-31（`character.json` version 17、大腦 version 2，加第 3.9 節怪物的樣子 `moods` 與牠的聲音：`v8-product-pvp-monster-voice`）；2026-12-30（`character.json` version 16、`ui/block_bodies.json` version 2，加 `inn_keeper` 與第 3.8 節：`v8-product-pvp-boss-inn`）；2026-12-30（`character.json` version 15，第 3.6 節加招式給的效果 `gives`：`v8-product-pvp-effects-monster`）；2026-12-30（`character.json` version 14，第 3.7 節加屍體的名字 `corpse_name`：`v8-product-pvp-monster-loot`）；2026-12-30（`character.json` version 13；第 3.6 節加有落點的招式、會動的部位、露出的部位：`v8-product-pvp-boss-attacks`）；2026-12-29（第 2 節的規則樹加 `rules/lag_compensation_rules.json`：`v8-product-pvp-lag-compensation`）；2026-12-29（第 2、3 節的生成表 version 3、`character.json` version 12，加第 3.7 節的掉落：`v8-product-pvp-monster-loot`）；2026-12-29（第 2 節的 `character.json` version 11、`hooded_spirit`、`spawns/`；加第 3.6 節的招式：`v8-product-pvp-monster-brain`）；2026-12-29（第 2 節的規則樹加 `rules/death_safehouse.json`、`rules/record_none.json`：`v8-product-pvp-stage-result-rules`）；2026-12-28（第 2、3 節加效果表 `effects/`：`v8-product-pvp-effects`）；2026-12-28（第 2、3 節加 `brains/`，`weapon.json` version 3、生成表 version 2：`v8-product-pvp-monster-brain`）；2026-12-28（第 2 節的規則樹加 `rules/player_actions_none.json`：`v8-product-pvp-stage-item-rules`）；2026-12-22（第 2 節的規則樹加 `rules/death_raid.json`、`rules/time_limit_raid.json`：`v8-product-pvp-extraction-loop`）；2026-12-10（第 2 節的規則樹加 `rules/death_training.json`：`v8-arch-gyo2-inventory-i4-death`）；2026-12-03（第 2 節的規則三層 `rules/`、`plays/`、`team_rules/`，第 3 節的「模式」改掉：`v8-arch-gyo2-map-is-map`）；2026-11-30（第 2、3 節加武器規則表、物品定義表與 `rules/death_rules.json`：`v8-arch-gyo2-inventory-i1`）；2026-11-30（第 3 節加遊戲的 shader 一列：`v8-arch-gyo2-asset-processing`）；2026-11-28（第 2、3 節與第 3.1 節：`v8-arch-gyo2-weapon-model-apply`）。Owner：`object_fps_pvp`。決定與批次見 [asset-layout 計畫](plans/v8/asset-layout.md)。

本文件規定 `assets/object_fps_pvp/` 底下的檔案放哪裡、怎麼命名、怎麼記錄來源。檢查寫在 `tests/object_fps_pvp/test_asset_catalog.py`（CTest `object_fps_pvp.asset_catalog`）。

## 1. 範圍

- 只適用 `assets/object_fps_pvp/`。舊的 `object_fps`、`object_fps_v2` 已移除（2026-11-12，`v8-arch-remove-object-fps`）。
- 標準只寫在本文件與 PvP 自己的測試裡。Engine、共通層、工具不知道這些路徑（AGENTS §1-6、§1-8），刪 PvP 時一起刪。
- 素材根的位置（`assets/<id>`）、`content.json`、打包契約是 Engine 的契約，不在本文件的範圍，見 [creating_games.md](../creating_games.md)。
- pack 清單與授權記錄見[附錄 A](#附錄-a素材包清單與授權記錄)。原本記在描述 `object_fps`（v1）的 `docs/architecture/3d-assets.md`，該產品已移除（2026-11-12，`v8-arch-remove-object-fps`），授權段移入本文件、原文件刪除。

## 2. 結構

原則：

- **第一層依對象分資料夾**：一個角色、一個配件、一個武器視角各一個資料夾。定義、animset、anim_events 放在對象資料夾的最上層。
- **對象資料夾裡依種類分**：`models/`、`animations/`、`textures/`（有才建）。
- **依種類分的第一層資料夾只有這幾個**：好幾個對象共用的動畫庫、字型、UI、音效、規則資料，以及兩個以上對象共用時才建的貼圖。
- **原始檔不進 repo**（第 8 節）。例外是地形的，在 `maps-src/`：編輯器要從它更新地圖。

```text
assets/object_fps_pvp/
├── content.json, asset_catalog.json        Engine 契約（2 個 manifest）
├── characters/
│   ├── player/                             character.json（version 21：身體、移動能力、預設武器 default_weapon、裝備欄、health；3.2、3.3 節）、
│   │                                       presentation.json（version 3：步態的兩支片段等）、hitbox.json（version 4）、
│   │                                       animation_profile.json、bone_masks.json（第三人稱的動畫，3.5 節）
│   │   ├── models/                         Player_V20.fbx
│   │   ├── animations/                     只有這個角色用的片段：boxing_guard.fbx（空手的拳擊架式，衍生自 UAL1）
│   │   ├── textures/
│   │   └── arms/                           第一人稱的手臂
│   │       ├── models/                     完整骨架＋手臂網格，無片段
│   │       ├── animations/                 空手的片段（有才建，第 3.1 節第 5 條）
│   │       └── textures/
│   ├── hooded_spirit/                      沒有模型的角色（方塊）：character.json（顏色 blocks、死後留多久 remains_seconds、走路 movement、招式 attacks〔3.6 節〕、樣子 moods 與聲音 sounds〔3.8、3.9 節〕，不寫模型與動畫）、hitbox.json（只有盒子）
│   ├── inn_keeper/                         同上，不會走：有落點的招式、會動與會露出的部位（3.6 節）、擋路的部位與畫面上方的血條（3.8 節）
│   └── hairstyles/<name>/                  配件
├── weapons/
│   └── weapons.json                        武器規則表：列出每把的 weapon.json（路徑相對 weapons/，依路徑載入）
├── weapons/<weapon>/                       現有 nailer_v2、patchwood_ak、fists（預設武器：空手時用，不是物品）
│   ├── weapon.json                         version 3：這把的規則（rules，含收槍、拔槍秒數、automatic 與槍聲傳多遠 noise_metres；有彈匣的另有
│   │                                       rules.magazine）；選填的 third_person：持握 hold（角色 animation_profile 的
│   │                                       equipment 值）、可省的 rules（這把自己的 gyo.animation_rules 的 catalog id）、
│   │                                       開槍的跨度 shot_seconds；與兩個視角的定義檔路徑
│   ├── viewmodel/                          <weapon>_viewmodel.json、viewmodel.animset.json（version 2：事件 → 片段的表，3.4 節）／
│   │                                       anim_events／event_sounds（換彈聲、開槍聲；沒有就不播，fists 沒有）
│   │   ├── models/                         完整骨架＋槍的網格；剛體的槍沒有骨架與 skin，零件掛在節點上（patchwood_ak）
│   │   ├── animations/                     完整骨架＋這把槍的片段（含拔槍、收槍），無網格；一個片段一個檔
│   │   └── textures/
│   └── world/                              character.json（version 2：model_asset_id；選填的微調 grip：在手的座標裡平移、旋轉）
│       ├── models/, textures/
│       └── animations/                     這把槍專屬的第三人稱持槍片段（有才建）
├── animations/<library>/                   好幾個對象共用的片段（clip 來源模型）
├── fonts/
├── ui/                                     gyo.ui 文件、HUD 參數
│   └── textures/                           ［v8］UI 圖片
├── audio/[<group>/]<name>.wav, audio/sfx.json
├── controls/controls.json                  Client 的操作設定（version 2：長按 F 收槍的秒數；長按 E 撿起地上背包的秒數、過多久才畫圈、等 Match 回覆多久、結果顯示多久）
├── items/
│   ├── items.json                          物品定義表：列出每件的 item.json（路徑相對 items/，依路徑載入）
│   └── <item>/item.json                    一件物品的定義：id、能放的格、武器、堆疊、彈種
├── loot/                                   戰利品表：loot.json 依序列出每張表的檔（表只能引用列在它前面的表）；
│                                           training_supply.json〔訓練圖的補給〕、crate_common.json〔普通箱〕、crate_weapon.json〔武器箱〕、monster_small.json〔小怪物〕、
│                                           它們引用的 nailer_kit.json、rifle_kit.json、gun_kit.json〔一把槍和它的子彈〕
├── brains/                                 怪物的大腦：brains.json 列出每一個的檔（檔名，和它同一個資料夾）；<name>.json（version 5：id、多久想一次、
│                                           看多遠多寬、聽力、可以關掉的行為、隨意走的範圍與在附近挑的地方〔3.11 節〕、狀態 states〔每個狀態可以寫 mood，3.9 節〕）。內容不進任何雜湊：只有 Match 用它
├── monster_models/                         怪物的模型與動作：monster_models.json 列出每一套的檔（檔名，和它同一個資料夾；可以是空的）；
│                                           <id>.json（version 1，第 3.12 節）
├── effects/
│   ├── effects.json                        效果表：依序列出每一個身上的效果的檔（檔名，和它同一個資料夾；可以是空的）
│   └── <id>.json                           version 1：一個效果（id、名稱、好壞；多久加減多少體力 every、改變的數值 changes，至少一項）
├── spawns/
│   ├── spawns.json                         生成表：列出每一筆的檔（檔名，和它同一個資料夾）
│   └── <name>.json                         version 3：一筆（id、生出哪一種角色 character、可省的大腦 brain〔不寫就站著不動〕、可省的掉落 loot〔3.7 節〕）；scene 的 monsters 用 id 指它
├── rules/                                  共通規則：rules.json（種類→檔案）與各種類的表 <topic>.json（movement_rules.json：世界的重力與 hold_jump、
│                                           damage_rules.json、death_rules.json、death_training.json〔訓練圖的死亡規則〕、
│                                           death_raid.json〔出擊的死亡規則：結束這一局〕、death_safehouse.json〔安全屋的死亡規則：重生不補子彈〕、
│                                           time_limit_raid.json〔出擊的期限〕、record_none.json〔這個場地不計入戰績；不寫時，帶東西進去的就計〕、
│                                           player_actions_safehouse.json〔安全屋裡玩家能做什麼：可以丟、撿、翻找，不能開槍，不能使用物品；場地不寫就都可以〕、interaction_rules.json、ground_item_rules.json、
│                                           lag_compensation_rules.json〔多人場：開槍最多照多久以前看到的位置判；沒有這張表就照現在的位置〕）
├── plays/                                  端的規則：solo.json、multi.json（種類→檔案；端不是選的，World 的端決定）
├── team_rules/                             隊伍規則：team_rules.json 列出每個的檔（survival.json：id、name、solo、rules）；
│                                           房間選的就是它；一個規則種類只在一層（共通、端、隊伍規則）
├── maps/                                   地圖一組平放：arenas.json、pvp_<name>.json，以及 arena 以相鄰檔名
│                                           引用的烘焙地圖 pvp_<name>.voxel_mesh.json（gyo.voxel_mesh）
├── maps-src/                               地形的原始檔（<地圖>.voxel_grid.json）、走路面的設定（<地圖>.nav.json，由遊戲產生）與身體表（nav_bodies.json）；
│                                           只有工具讀，不登記，所以不進遊戲
├── _editor/                                編輯器的草稿 drafts/ 與沒選的那一份 set_aside/；git 不追蹤，不進遊戲
└── textures/<group>/                       兩個以上對象共用時才建（目前沒有）
```

## 3. 各種檔案放哪裡

| 種類 | 位置 | 命名 |
|---|---|---|
| Manifest | 根目錄，固定 | `content.json`、`asset_catalog.json` |
| 定義（character、presentation、viewmodel、hitbox） | 對象資料夾 | 檔名就是 schema 名：`character.json`、`presentation.json`、`viewmodel.json`、`hitbox.json` |
| 武器規則、物品定義 | `weapons/<weapon>/weapon.json`、`items/<item>/item.json`；兩張表 `weapons/weapons.json`、`items/items.json` 列出它們（遊戲內容，所有規則共用，規則檔不列） | 檔名就是 schema 名：`weapon.json`、`item.json` |
| 戰利品表 | `loot/<table>.json`；`loot/loot.json` 依序列出它們，一張表只能引用排在它前面的表 | 檔名和表的 `id` 相同，小寫 snake_case |
| 怪物的大腦 | `brains/brains.json` 與 `brains/<name>.json`；格式與每個欄位的意思在 [怪物大腦的宣告](../architecture/target/v2/pvp-monster-brain-declaration.zh-Hant.md)第 4.1 節；`sight` 與它帶來的寫法在第 3.10 節，巡邏、可以關掉的行為與在附近挑地方在第 3.11 節 | `<name>` 和裡面的 `id` 相同，小寫 snake_case |
| 怪物的模型與動作 | `monster_models/<id>.json`；`monster_models/monster_models.json` 列出它們。格式在第 3.12 節 | 檔名和裡面的 `id` 相同，只收 `a`–`z`、`0`–`9`、`_` |
| 身上的效果 | `effects/<id>.json`；`effects/effects.json` 依序列出它們 | 檔名和效果的 `id` 相同，小寫 snake_case |
| 任務 | `quests/<id>/quest.json`；`quests/quests.json` 依序列出它們，順序就是遊戲裡的順序 | 資料夾名和任務的 `id` 相同，小寫 snake_case |
| 怪物的生成表 | `spawns/spawns.json` 與 `spawns/<name>.json`；掉落見第 3.7 節。編輯器的「データ」→「モンスター」可以新增、改、刪 | `<name>` 和裡面的 `id` 相同，只收 `a`–`z`、`0`–`9`、`_` |
| animset、anim_events、event_sounds | 被它驅動的對象資料夾 | `<set>.animset.json`、`<set>.anim_events.json`（怪物的是 `anim_events.json`）、`<set>.event_sounds.json`（v8-product-event-sounds-migrate） |
| 3D 模型 | `<對象>/models/`（骨架＋網格，匯出時關「Baked Animation」） | 交付檔名，大小寫不改 |
| 片段（一個對象用） | `<對象>/animations/`（骨架＋片段、無網格） | 交付檔名；第一人稱是 `<Weapon>_FPS_<Role>.fbx`，`Role` 和 animset 的鍵一致 |
| 片段（好幾個對象共用） | `animations/<library>/` | 交付檔名；只有這裡的模型可以被別的資料夾引用 |
| 擺設（木箱、桌子） | `props/models/<name>.fbx` 與 `props/textures/`；id 是 `object_fps_pvp.model.prop.<name>`。不分資料夾，一個模型一個檔。原點在底面正中央；擋人的形狀由遊戲從模型算，不另外做 | 小寫 snake_case |
| 專屬貼圖 | `<對象>/textures/` | 交付檔名；轉換過的用轉換後的檔名 |
| 共用貼圖 | `textures/<group>/` | 第二個對象要用時才建 |
| UI 文件、HUD 參數 | `ui/` | 小寫 snake_case |
| UI 圖片 | `ui/textures/` | 交付檔名 |
| 字型 | `fonts/` | 交付檔名 |
| 音效 | `audio/[<group>/]<name>.wav`（48 kHz PCM16，Engine 的音效契約） | 小寫 snake_case |
| 環境音（一個地方從頭到尾循環的那一段） | 同上，也在 `audio/`；分得出來靠 catalog 的代號 `object_fps_pvp.ambience.<name>`（一次性的音效是 `object_fps_pvp.audio.<name>`，配樂是 `object_fps_pvp.bgm.<name>`）。頭尾要接得起來，遊戲整段重複播。哪裡播哪一段：地圖寫在 `maps/<name>.json` 的 `ambience`（`clip`、`volume`），主選單到出發前的畫面寫在 `audio/sfx.json` 的 `ambience.menu`；不寫就安靜。讀不到那一段時照樣進得了遊戲，紀錄一行 | 小寫 snake_case |
| 遊戲的 shader（HLSL） | `shaders/`（放在 `assets/object_fps_pvp/` 底下，不放 `games/` 的程式碼旁；Engine 的基礎 shader 在 Engine 與 Plugin）。catalog 照一般 asset 一個一個登記，建置時由處理器轉成各平台的檔（[asset 頁](../architecture/target/v2/asset.zh-Hant.md)第 10 節） | 小寫 snake_case |
| 音效設定 | `audio/sfx.json`（version 7：開槍的 cue 只有音量與距離，聲音是武器的；怪物的聲音在牠的 `character.json`，第 3.8 節；`ambience` 是環境音全體的音量、換地方時淡入淡出的秒數與主選單的那一段）。編輯器的「データ」→「効果音と環境音」可以改、可以試聽 | |
| 操作設定 | `controls/controls.json`。編輯器的「データ」→「操作」可以改 | |
| Match 規則資料 | `rules/<topic>.json`，列進同一份 catalog | 主題名，小寫 snake_case |
| 地圖 | `maps/`，arena 和它引用的烘焙地圖放在一起 | `pvp_<name>.json`、`pvp_<name>.voxel_mesh.json` |
| 怪物走的面 | `maps/<地圖>/nav/<身體>/`：`nav.json` 與 `tiles/`，由 `voxel_map_editor bake-nav` 烘出，不手改。輸入在 `maps-src/`：遊戲從場景產生的 `<地圖>.nav.json`，與作者寫的 `nav_bodies.json`（第 3.0 節） | `<身體>` 是 `nav_bodies.json` 裡的名字；id 是 `object_fps_pvp.nav.<地圖>.<身體>`；塊的 id 由 `asset_builder` 取（接 `.tiles.` 與檔名），沒有人用它指名 |
| 只有測試用的素材 | `tests/object_fps_pvp/fixtures/`，不出貨（第 7 節） | |
| 原始檔、交付包、原始錄音 | repo 外（第 8 節） | 依交付版本 |
| 生成腳本（例如程序生成的音效） | `apps/object_fps_pvp/<子目錄>/` | 腳本裡不寫 AssetId |

各第一段資料夾能放的 catalog type：

| 資料夾 | type |
|---|---|
| `characters/`、`weapons/` | model、image、text |
| `props/` | model、image |
| `items/` | text |
| `animations/` | model |
| `fonts/` | font |
| `ui/` | text；`ui/textures/` 放 image |
| `audio/` | sound、text |
| `rules/` | text |
| `maps/` | text、voxel_map、voxel_region、nav_mesh、nav_tile |
| `textures/` | image |

在 `characters/`、`weapons/`、`props/`、`ui/` 裡，貼圖一定放在名為 `textures` 的資料夾。

### 3.0 怪物走的面（v8-product-pvp-monster-path）

arena 檔用選填的 `nav` 指名自己的面：

```json
"nav": {"surfaces": ["object_fps_pvp.nav.pvp_arena.medium"], "search_polygons": 2048, "step_polygons": 1024}
```

- `surfaces` 一份給一種身體大小，至少一份、不重複。怪物用裝得下自己的裡面最窄的（一樣窄取最矮的）：半徑不小於牠、高度**大於**身高＋台階高、台階不高於牠跨得過的。沒有一份裝得下，或沒有寫 `nav`，就直線走。
- `search_polygons` 是找一次路最多看幾片，`step_polygons` 是一步看滿幾片後不再開始找新的路。都可以不寫，預設如上。隨意走的怪物找下一站（第 3.11 節）不算在內：全部怪物合起來每步最多找一次，另外最多看 256 片。
- 只有權威端（Match、單機）讀面。面不是從這張地圖烘的，或讀不到，World 就停在生成中並說原因。

移動了門、靶子、箱子等會擋人的東西，或改了地圖以後，做下面幾步。忘了哪一步，遊戲的檢查會提醒（黃字），測試也會失敗並說出要做什麼：

1. 讓遊戲產生設定，不手改：`gyo_object_fps_pvp-inspect nav-settings <內容資料夾> maps/<地圖檔>.json --write <內容資料夾>/maps-src/<地圖>.nav.json`。`<地圖>` 是地形的資料夾名。它說不用算時不寫檔，結束碼 0；做不到或內容有錯時也不寫，說出原因，結束碼不是 0。
2. 重烘：`voxel_map_editor bake-nav <地圖資料夾> <地圖>.nav.json nav_bodies.json <地圖資料夾>/nav`。改 `nav_bodies.json` 會讓所有地圖的面都過期，要一起重烘。
3. 重新登記：塊的檔名帶內容的 hash，內容變了就換名字。用 `asset_builder import` 再匯入一次索引，它會連新的塊一起登記；再把 `asset_catalog.json` 裡舊的塊那幾行刪掉。
4. `<地圖>.nav.json` 的 `bodies` 變了時（例如第一次放大型怪物，或拿掉最後一隻），地圖檔的 `nav.surfaces` 要跟著加或拿掉那一份面。不再列的，`asset_catalog.json` 裡它的索引與塊、`maps/<地圖>/nav/<身體>/` 資料夾也一起刪。沒有對上時，遊戲的檢查會繼續提醒「マップが変わりました…」。

沒有場景的地圖（`biome`、`kiriyu_town_graybox`）例外：遊戲沒有東西可以整理，`nav-settings` 會說不用算。它們的 `.nav.json` 是手寫的，遊戲沒有用它們的面。

### 3.1 放置規則（2026-11-28，武器模型研究第 14.4 節）

同一套規則往下長：第一層依對象分，對象裡依種類分。

1. **敵人放 `characters/`，不另開 `enemies/`**：怪物和玩家要的是同一組東西（模型、骨架、片段、hitbox）。「是不是敵人」由遊戲的資料（規則、地圖）決定，不是素材的屬性。資料夾名照「它是什麼」取，不照「它扮演什麼角色」取。
2. **共用的放上層，專屬的放對象裡**：片段只有一個對象用就放 `<對象>/animations/`，第二個對象也要用時才搬到 `animations/<library>/`；貼圖同一條規則（第二個對象要用時才建 `textures/<group>/`）。同一把武器的兩個視角（`viewmodel/`、`world/`）共用的貼圖，放 `weapons/<weapon>/textures/`，只放一份。
3. **敵人拿槍用武器的 `world/`**：和別人看玩家拿槍是同一份；敵人不需要 `viewmodel/`。怪物的爪子、酸液是怪物模型的一部分，不放 `weapons/`。
4. **每把槍的第三人稱持槍片段放武器的 `world/animations/`**：誰拿這把槍誰就用。片段直接取自共用動畫庫時，留在 `animations/<library>/`，不複製。
5. **武器的動作跟著武器**：第一人稱的片段（含拔槍 `Draw`、收槍 `Hide`）放 `weapons/<weapon>/viewmodel/animations/`；換槍＝舊武器的 `Hide` 接新武器的 `Draw`，不另做片段。手臂的模型檔只有骨架與網格（`characters/player/arms/models/`：`Arms.fbx` 給槍，拳頭用調過手指蒙皮的 `Punch_Arms_FPS.fbx`，兩者共用同資料夾旁的 `textures/`）；空手就是拿預設武器 `fists`，片段一樣放 `weapons/fists/viewmodel/animations/`。播放時取樣片段檔一次，照骨頭名字（`BindByName`）把姿勢複製給槍與手臂。
6. **貼圖由模型檔引用**：模型的材質以相對路徑（`../textures/X.png`）引用貼圖，Client 照這個引用畫（catalog 的模型列不關 `textures`）。所以搬貼圖時要一起重新匯出模型；不另寫材質對應表。材質有貼圖時，Client 不用 FBX 裡的底色（顏色用白色）：Blender 在貼圖接到 Base Color 時，仍把那個插槽自己的值寫進 FBX，畫的時候不用它。
7. **模型做多大，遊戲裡就是多大**（使用者 2026-12-31；宣告 `docs/architecture/target/v2/asset-real-size-declaration.zh-Hant.md`）。遊戲不縮放、不轉向，資料裡也沒有補尺寸的數字；不合就改模型。
   - **大小**：1 單位＝1 公尺，真實大小。所有物件與骨頭的縮放是 1，動畫也不縮放。不是 1 就讀檔失敗，訊息有檔名、節點名與修法。
   - **方向**：Blender 的 −Y 是正面、+Z 是上。人物的最低點在 0。
   - **從 Blender 匯出**：`Scale` 1.0、`Apply Scalings`＝`FBX All`（預設的 `All Local` 會讓每個物件帶 100 倍）、`Forward`＝`-Z Forward`、`Add Leaf Bones` 關；場景的 Unit Scale 1.0。物件自己有縮放時，先套用（Ctrl+A → Scale）。
   - **掛點用名字**，空物件，−Y 朝前：人物的 `weapon_r`（`hand_r` 下，右手掌心）；槍的 `grip`（握把中心）、`muzzle`（槍管口，還沒有人讀）。別人手上的槍＝`weapon_r` 對上 `grip`。動作可以帶自己的 `weapon_r` 軌道，槍跟著動。
   - **少了掛點**：槍沒有 `grip` 就用模型的原點；人物沒有 `weapon_r`，別人手上就不畫槍。都記一行 log，遊戲照跑。
   - **第一人稱**：檔案的原點就是眼睛。後座力繞 `grip` 轉。
   - **身高**：畫出來的大小只看模型。`character.json` 的 `body.height` 是碰撞的高度，兩者差到兩倍以上時記一行 log。
   - 動作檔的骨架和人物一樣大時，照原樣播；不一樣大時，讀檔時由兩邊的骨頭高度算出倍率。

### 3.2 角色的移動能力（`character.json` 的 `movement`）

「走多快、跳多高」這一類分兩邊（[移動屬性分兩邊宣告](../architecture/target/v2/movement-split-declaration.zh-Hant.md)）：角色能做什麼寫在角色資料，世界對所有身體的限制寫在共通規則 `rules/movement_rules.json`（version 4：`gravity`、`hold_jump`）。一局實際的值由兩邊合算。

```json
"movement": {"mode": "walk", "movement_speed": 4.5, "crouch_speed_scale": 0.42, "jump_speed": 4.64758, "sprint_speed_scale": 1, "step_height": 0.26}
```

| 值 | 意思 | 玩家出貨的值 | 範圍 | 不寫 |
|---|---|---|---|---|
| `mode` | 怎麼移動。現在只有 `walk` | `walk` | `walk` | 讀檔錯誤 |
| `movement_speed` | 走路的速度（公尺／秒） | 4.5 | 有限正數 | 讀檔錯誤 |
| `crouch_speed_scale` | 蹲下時是走速的幾倍 | 0.42 | (0, 1] | 不會蹲 |
| `jump_speed` | 起跳的向上速度（公尺／秒）：腿力。跳多高由世界的重力決定 | 4.64758 | 有限正數 | 不會跳 |
| `sprint_speed_scale` | 衝刺時是走速的幾倍。**還沒有衝刺，現在沒有作用** | 1 | (0, 3] | 1 |
| `step_height` | 不用跳就走得上去的台階最高多少（公尺）。玩家要上得了 0.25 公尺的台階，所以寫得比 0.25 大一點，留給計算與模型的誤差 | 0.26 | 有限正數 | 沒有跨台階；圓底仍會滑上比較矮的邊 |
| `turn_degrees_per_second` | 每秒最多轉幾度。玩家的檔案不能寫（玩家的方向跟著視角） | 沒有 | 有限正數 | 讀檔錯誤 |

玩家以外的角色可以整個不寫 `movement`（不會動）。寫了的話，沒寫的能力就是沒有，不會補玩家的值（`character.json` 版本 10 起）；不認得的成員是讀檔錯誤（例：舊的 `jump_height`）。

**跳多高的換算**：`跳多高 = jump_speed² ÷ (2 × 重力)`，反過來 `jump_speed = √(2 × 重力 × 跳多高)`。同一個角色到重力一半的地方，跳到兩倍高。出貨的重力 18 下：

| 想跳多高 | `jump_speed` |
|---|---|
| 0.4 m | 3.79473 |
| 0.5 m | 4.24264 |
| 0.6 m（出貨） | 4.64758 |
| 0.8 m | 5.36656 |
| 1.0 m | 6 |
| 1.2 m | 6.57267 |

JSON 不能寫註解（嚴格 RFC 8259），所以換算寫在這裡，不寫在資料檔。

### 3.3 角色的預設武器（`character.json` 的 `default_weapon`）

- 值是武器表裡一把武器的路徑（相對 `weapons/`，例：`"fists/weapon.json"`）。手上沒有武器（`ActiveItem` 槽 0）時用它：按開火就是用它開一槍，走開槍的同一條路。
- 它不是物品：沒有東西保存它的子彈，所以必須是**沒有彈匣那一層**的武器。不在武器表、有 `rules.magazine`、沒寫，都讀檔失敗。
- 它的冷卻與換彈時序（`WeaponTiming`）放在玩家身上。

### 3.4 第一人稱的事件表（`viewmodel.animset.json` version 2）

- `clips` 是「事件名 → 片段」的表：`{"<事件>": {"model_asset_id", "clip"}}`，或片段的陣列（開槍照片段序號選一段，和第三人稱同一段）。**每一列都選填。**
- 選填的 `seconds`：`{"<事件>": <秒>}`，那一列的片段播成這個長度（不寫＝原速；要大於 0）。只用在片段自己決定長度的事件：`Shoot`、新的一條命的 `Draw`、`Idle` 的一圈；換槍的 `Hide`／`Draw` 與 `Reload` 照規則的秒數拉伸，不讀它。沒有列的事件的秒數照收、不用。例：`fists` 的兩拳 0.6 s、0.8 s，`"seconds": {"Shoot": 0.5}` 讓它們播滿冷卻 0.5 s；冷卻本身在 `weapon.json`，不受影響。
- Client 送的事件：`Idle`（待機，循環）、`Shoot`、`Reload`、`Draw`（換槍拿出、新的一條命）、`Hide`（換槍收起）。之後的事件（例：刀的 `Slash`）只是多一列；Client 還不送的事件名照收、不播。
- 武器沒有某個事件的列＝**遺棄事件**：畫面不因它改變（照原本在播的，通常是 `Idle`），時序照規則（冷卻、換彈、拔槍收槍的秒數都不看片段）。每把武器、每個事件第一次遺棄時記一行 log。一列都沒有＝不取樣。
- 換彈聲：換彈片段上的 `magazine_in` 事件（anim_events）配上 event_sounds 的聲音；任一個沒有就不播。
- 開槍聲：event_sounds 選填的 `shoot`（同 `magazine_in` 的格式，`sync_seconds` 寫 0）；沒有就不播（`fists`）。多大聲、傳多遠照 `sfx.json` 的 `local_shot`／`remote_shot`（這兩個 cue 不寫 clip 與 group）。
- 定義檔的 `model_asset_id`、`arms_model_asset_id` 都選填；都沒有＝第一人稱不畫。模型的原點是眼睛；`offset_meters`、`rotation_degrees` 都選填，是整組再多移、多轉多少（在眼睛的座標裡），不寫就照模型做的位置。
- 寫了卻讀不到、綁不上的片段仍是錯誤：選填的是「有沒有這一列」，不是「這一列可以寫錯」。
- 宣告：`docs/architecture/target/v2/unarmed-punch-declaration.zh-Hant.md` 第 14 節（修訂 13，照 Bevy 的 `AnimationGraph`；`seconds` 是修訂 16）。

### 3.5 第三人稱的動畫（動畫 Profile）

- `characters/player/animation_profile.json`（`gyo.animation_profile` version 1）：角色的維度、參數、時鐘、層與規則。遊戲交出維度值（`life`、`jump`、`stance`、`hit`、`reloading`、`firing`、`equipment`、`weapon`）、參數、時鐘與變體，每層選哪條規則、播哪支片段都是這份檔的事。Match 用同一份算命中形狀。
- `characters/player/bone_masks.json`（`gyo.bone_masks` version 1）：Profile 的層與規則用的具名遮罩（例：`UpperBody`）。
- `weapons/<weapon>/weapon.json` 的 `third_person`：`hold` 是 Profile 的 `equipment` 值（`unarmed`、`pistol`、`rifle`）；選填的 `rules` 是這把自己的 `gyo.animation_rules` 片段（catalog id），只在拿著這把時生效；選填的 `shot_seconds` 是開槍動作的長度。手上沒有武器是 `equipment: none`。
- `presentation.json` 的 `locomotion.walk`、`locomotion.jog`：步態的兩支片段（`{ "clip": { "library", "clip" }, "native_speed" }`），片段長度乘原速是一個步態週期走的距離；要和 Profile 的 `gait` 規則用同一支片段。
- 片段都在角色身上 retarget 一次（同一個片段庫的同一支只一份）；片段庫要涵蓋皮膚用到的每根骨頭，以及夾在它們中間的節點；少了就讀檔失敗，訊息有檔名與骨頭名。臉、掛點這類節點可以沒有動作。
- 宣告：`docs/architecture/target/v2/animation-profile-declaration.zh-Hant.md`（第 3 節是三份 Data Contract）。

### 3.6 角色自己的招式（`character.json` 的 `attacks`）

怪物用身體打人的招式，一個一筆；大腦（`brains/<name>.json`）用 `name` 指它：`{"action": "attack", "attack": "slam"}` 是出這一招，`{"is": "attack_ready", "attack": "slam"}` 是問這一招現在能不能開始：冷卻好了，而且找得到要對準的人。不寫就沒有招式；玩家的檔案不能寫（玩家用手上的武器）。

| 值 | 意思 | `hooded_spirit` 的 `slam` |
|---|---|---|
| `damage` | 傷害，還要乘被打的人那個部位的倍率 | 25 |
| `shape` | 打哪裡：`arc`（正前方，不寫就是它）、`circle`（落點周圍的圓）、`box`（從腳下往落點的長條）、`bolt`（丟一顆球出去） | 不寫 |
| `reach_metres` | 打得到多遠：兩個身體表面之間的水平距離（`circle`、`box`、`bolt` 見下面） | 1.0 |
| `arc_degrees` | 只有 `arc`：正前方多寬（整個角度，最多 360） | 60 |
| `windup_seconds` | 開始後多久才打出去。這段時間身體變色（`ui/block_bodies.json` 的 `windup`），站著、方向不變，玩家可以躲開（`bolt` 會轉身，見下面） | 0.8 |
| `recovery_seconds` | 打完之後還要站多久 | 0.6 |
| `cooldown_seconds` | 從開始算起，多久之後才能再出這一招 | 2.0 |

`circle`、`box` 打的是**落點**：招式開始時選好、之後不變的位置，在預告時走開就不會被打到。被打到的條件是腳的中心在範圍裡、高度有重疊、中間沒有牆。

| 值 | 意思 | 不寫 |
|---|---|---|
| `radius_metres` | `circle` 的半徑 | 必填 |
| `width_metres` | `box` 的寬。長度是怪物的身體半徑＋`reach_metres` | 必填 |
| `height_metres` | 往上多高算打到：`circle` 從落點、`box` 從怪物的腳算起 | 必填 |
| `reach_metres` | 對準得到多遠：從怪物的身體表面到對方腳的中心 | 必填 |
| `facing_degrees` | 出招前要先轉到面向對方：以牠面向的方向為中心，對方要在總共這麼多度裡。大於 0、不超過 360。`arc` 不能寫，它看的是 `arc_degrees`。轉身由大腦做：招式開不了的時候，狀態裡要有 `face_target` 接著 | 哪一邊都打 |
| `aim` | 對準誰：`target`（現在的目標）、`turns`（看得到的人輪流） | `target` |
| `landings` | 最多幾個落點，1～4，一個人一個；大於 1 時 `aim` 要是 `turns`。人不夠時落點變少 | 1 |
| `moves` | 哪些部位飛到落點，一個部位一項：`part`（部位的名字）、`landing`（第幾個落點，從 1 起）、`offset`（打擊時部位的中心離落點多遠，`z` 是「從腳到落點」的方向）、`above_metres`（預告時停在多高的上方）、`drop_seconds`（預告的最後多久砸下）、`return_seconds`（收招的最後多久回原位） | 部位不動 |

`bolt` 不是用身體打，是丟一顆球：打出去的那一刻球離手，之後自己直直地飛，碰到牆、地面、傳送門或玩家就停；別的怪物擋不住它，會直接穿過去。打不傷玩家的地圖裡，球照樣停在玩家身上，只是不扣體力、不給效果。牠丟出去以後死了，球照樣飛；離手之前（或那一刻）死了，球就不會出來。

| 值 | 意思 | 不寫 |
|---|---|---|
| `reach_metres` | 多近才丟：兩個身體表面之間的水平距離。還要看得到對方；不必先面向他，也不看高度。這不是球飛多遠 | 必填 |
| `lock_seconds` | 離手前多久定下方向，之後不再改。定下之前牠跟著對方轉，定下之後面向球要去的地方，對方在這段時間改變走法就躲得掉。大於 0、比 `windup_seconds` 短 | 必填 |
| `lead` | 照對方當時的走法，往前算多少：0 是丟向他現在的位置，1 是丟向他照這樣走、球到的時候會在的地方。0～1。跳起來的上下不算 | 必填 |
| `flies` 的 `metres` | 球最多飛多遠 | 必填 |
| `flies` 的 `metres_per_second` | 球每秒飛多遠 | 必填 |
| `flies` 的 `radius_metres` | 球的半徑 | 必填 |
| `flies` 的 `from_height_metres` | 球從牠的腳往上多高的地方出去 | 必填 |

`flies` 的四個都要大於 0。例：`"shape": "bolt", "reach_metres": 7, "lock_seconds": 0.3, "lead": 1, "flies": { "metres": 12, "metres_per_second": 10, "radius_metres": 0.2, "from_height_metres": 1.15 }`。身體被矮牆擋住、只看得到頭時，球往頭丟，蹲下就躲得掉。`bolt` 不能寫 `arc_degrees`、`circle` 與 `box` 的那些欄位，也不能寫 `exposes`；別種 `shape` 不能寫 `lock_seconds`、`lead`、`flies`。球現在還看不到、也沒有聲音（下一步才做），所以出貨的角色都還沒有用它。格式的細節在[這一批的宣告](../architecture/target/v2/pvp-monster-bolt-declaration.zh-Hant.md)第 4 節。

`bolt` 以外的三種 `shape` 都能寫 `exposes`：`{"part": "core", "seconds": 0.5}`，從打擊那一刻起，這個部位打得到這麼久（不能比 `recovery_seconds` 長）。被任何一招這樣寫到的部位，其他時間都是蓋住的，子彈會打到它後面的東西。

四種 `shape` 都能寫 `gives`：打中時給的效果，和物品的 `gives` 寫法相同，例 `[{ "effect": "bleeding", "seconds": 30 }]`。`effect` 是 `effects/effects.json` 裡一種效果的 `id`；`seconds` 大於 0、最多一天，不寫就是治好才停；至少一個，同一種不能兩次。先扣體力，還活著才給；打不傷玩家的地圖不給。`damage` 是 0 的招式也給。細節在[這一批的宣告](../architecture/target/v2/pvp-effects-monster-declaration.zh-Hant.md)第 2、4 節。

出貨的例子是 `inn_keeper`；出貨的角色都還沒有用到 `gives`。範圍會畫在地上，從招式開始長到打擊的那一刻填滿（第 3.8 節）。格式的細節在 [Boss 的宣告](../architecture/target/v2/pvp-boss-declaration.zh-Hant.md)第 4 節。

`ui/block_bodies.json` 的 `windup`：`color` 是預告的顏色，`share` 是往那個顏色靠多少（0 是不變，1 是整個變成那個顏色）；整段不寫就看不到預告。它只用在沒有落點的招式（`arc`）；有落點的看地上的範圍。格式的細節在 [怪物大腦的宣告](../architecture/target/v2/pvp-monster-brain-declaration.zh-Hant.md)第 4.2 節。

### 3.7 怪物死後掉什麼（生成表的 `loot`、`character.json` 的 `corpse_slots` 與 `corpse_name`）

```json
"loot": { "table": "monster_small", "to": "corpse", "seconds": 60 }
```

| 欄位 | 意思 | 不寫 |
|---|---|---|
| `table` | `loot/` 裡哪一張戰利品表（它的 `id`） | 必填 |
| `to` | `corpse`：留一具可以翻的屍體，擲到空的也留；`ground`：掉在腳下與周圍 | `corpse` |
| `seconds` | 屍體或地上的東西留多久。有人正在翻就等他翻完；翻空的屍體，人走開就收 | 留到這一局結束。scene 裡寫了 `respawn` 的點用到這一筆時必填 |

- 不寫 `loot`：什麼都不留。
- `corpse_slots`（`character.json`，1～24）：這種角色的屍體有幾格。`to` 是 `corpse` 時必填，而且不能少於那張表最多可能給的件數。玩家的角色與寫了裝備格的角色不能寫：它們的屍體用裝備格。
- `corpse_name`（`character.json`）：這種角色的屍體叫什麼，翻找時的標題。寫法和物品的 `name` 相同：`{ "line": "character.hooded_spirit.corpse_name", "text": "モンスターの死体" }`。每種角色寫自己的，玩家也是；屍體有格子的角色（寫了 `corpse_slots` 或裝備格）必填。同一個 `line` 在整份內容裡只能有一種文字。

### 3.8 擋路的怪物與牠的畫面、名字、聲音

`character.json` 的四個值（`name` 以外，玩家的檔案不能寫）：

| 值 | 意思 | 不寫 |
|---|---|---|
| `solid_part` | 哪個部位擋路：玩家走不進去。子彈、怪物的視線與招式不受影響。角色不能有 `movement` 或模型，這個部位在 `hitbox.json` 要剛好一個盒子，而且不能寫在任何一招的 `moves` 裡 | 玩家可以穿過去 |
| `health_bar` | `overhead`：血條在頭上，打過牠才出現；`screen`：在畫面上方，同一個區域（[scene 格式](../../games/object_fps_pvp/docs/scene-format.zh-Hant.md)第 6.4 節）裡的人都看得到 | `overhead` |
| `name` | 畫面上方血條的名字。寫法和 `corpse_name` 相同。例：`{ "line": "character.inn_keeper.name", "text": "帳場の大男" }` | `health_bar` 是 `screen` 時必填；`overhead` 不顯示名字，可以不寫 |
| `sounds` | 牠的聲音：`falls` 是倒下；`attacks.<招式名>` 下的 `begins` 是招式開始、`strikes` 是打擊、`covers` 是露出的部位蓋回去。每一個都是一筆 cue，寫法和 `audio/sfx.json` 的相同（`clip`、`volume`、可省的 `maximum_distance`、`group`；音量組用那個檔的）。只有 Client 讀；牠沒有的招式、不露出部位的招式寫了 `covers`，都拒絕 | 哪一個不寫，就沒有那個聲音 |

其他在畫面資料裡。整段不寫都讀得進去，那一樣就不畫，Client 啟動時記一筆 warning：

| 檔案 | 值 | 意思 |
|---|---|---|
| `ui/block_bodies.json` | `covered.shade` | 蓋住的部位（第 3.6 節的 `exposes`）的顏色乘多少：越小越暗 |
| `ui/block_bodies.json` | `marks.whole`、`marks.filling` | 地上的範圍：整塊的顏色，和從中心（`box` 從怪物腳下）長出來的那塊。各有 `color` 與 `opacity`（0～1） |
| `ui/block_bodies.json` | `marks.lift_metres` | 範圍畫在離地多高的地方 |
| `ui/pvp_hud.json` | `monster_rows` | 畫面上方血條的位置、大小、最多幾條 |

### 3.9 怪物的樣子與牠的聲音（`character.json` 的 `moods` 與 `sounds`）

大腦的每個狀態可以寫 `"mood": "<名字>"`，說牠現在是哪一種樣子（不寫就用外層狀態的）。角色檔的 `moods` 列出這種角色有哪幾種；大腦寫了角色沒有的名字，讀生成表時就失敗。玩家的檔案不能寫。

```json
"moods": ["calm", "wary", "hunt", "search"],
"sounds": {
  "moods": {
    "hunt": {
      "enter": { "clip": "object_fps_pvp.audio.monster_scream", "volume": 2.0, "maximum_distance": 45.0, "group": "effects", "quiet_seconds": 10 },
      "again": { "clip": "object_fps_pvp.audio.monster_pant", "volume": 1.2, "maximum_distance": 22.0, "group": "effects", "seconds": 0.7, "to_seconds": 0.9 }
    }
  },
  "footsteps": { "clip": "object_fps_pvp.audio.monster_step", "volume": 1.0, "maximum_distance": 18.0, "group": "effects", "stride_metres": 1.1 }
}
```

每一個聲音都是一筆 cue（寫法同第 3.8 節的 `sounds`），另外加：

| 值 | 意思 | 不寫 |
|---|---|---|
| `moods.<名字>.enter` | 變成這種樣子時一次；剛出現時的那一種不播 | 沒有 |
| `enter` 的 `quiet_seconds` | 上次播過之後幾秒內不再播 | 每次都播 |
| `moods.<名字>.again` | 在這種樣子裡，每隔 `seconds` 到 `to_seconds` 秒一次，第一次在變成它之後過一個間隔 | 沒有；`to_seconds` 不寫就是固定隔 `seconds` 秒 |
| `footsteps` 與它的 `stride_metres` | 走路的聲音，走幾公尺一步。一次移動超過 `audio/sfx.json` 的 `footsteps.teleport_distance` 不算走路；那一段沒寫，怪物也沒有腳步聲 | 沒有。`hooded_spirit` 是飄的，所以沒寫 |

- `moods` 的名字與順序要兩端相同（Match 只送第幾個），聲音可以不同。`sounds.moods` 寫了 `moods` 沒有的名字，拒絕。
- 現在的六個 `audio/monster_*.wav` 是暫用的，由 `games/object_fps_pvp/sounds-src/placeholder_monster_sounds.py` 產生；換成正式的聲音時直接蓋掉檔案。

### 3.10 怪物怎麼察覺（`brains/<name>.json` 的 `sight`）

看到人不是立刻知道：每個玩家各有一份「察覺了多少」（0～1），看得到就增加，看不到就慢慢減，到 1 才確定是人。

```json
"sight": {
  "zones": [
    { "degrees": 120, "from_metres": 0, "to_metres": 8, "near_seconds": 0.4, "far_seconds": 2.0 },
    { "degrees": 360, "from_metres": 0, "to_metres": 1.5, "near_seconds": 0.3, "far_seconds": 0.3 }
  ],
  "crouch_scale": 3, "wary_at": 0.4, "forget_seconds": 5, "lose_seconds": 1, "turned_away_seconds": 2
}
```

| 值 | 意思 | 不寫 |
|---|---|---|
| `sight` | 眼睛 | 看不見，只用聽的 |
| `zones` 的一區 | 以牠面向的方向為中心，總共 `degrees` 度、從 `from_metres` 到 `to_metres`。在好幾區裡時，用最快的那一區 | 至少一區 |
| `near_seconds`、`far_seconds` | 在那一區的近端與遠端，要看多久才確定；中間按比例。兩個一起寫或一起不寫 | 看到就確定，看不到就不確定 |
| `crouch_scale` | 蹲著的人，秒數乘多少（1 以上） | 有一區寫了秒數時，這四個都必填；都沒寫時不能寫 |
| `wary_at` | 察覺到多少開始起疑（條件 `suspects`） | 同上 |
| `forget_seconds` | 從 1 減到 0 要幾秒；被誰打到，也記這麼久，這段時間看到他就立刻確定 | 同上 |
| `lose_seconds` | 確定之後，看不到幾秒就不再確定，回到 `wary_at` | 同上 |
| `turned_away_seconds` | 確定之後，人離開視野角度，還看得到他幾秒（大於 0）。出貨的三隻都是 2 | 一離開角度就看不到。每一區都沒寫秒數時不能寫（例如 `inn_keeper`） |

編輯器裡，`sight` 是整段一起編輯的，沒有這些欄位各自的說明。

- **認出你之後，轉開身體也不會馬上忘記你**（`turned_away_seconds`）：確定是你以後，你離開牠的視野角度，牠還看得到你這麼多秒。區域、距離、中間有沒有東西擋住，照舊每次都查。所以牠轉身繞路時（矮牆、欄杆、高低差）不會一直在原地來回轉；路太長時，中途會停下來看你，再接著走。
  - 秒數從牠最後一次在任何一區裡看得到你的時候算起，包含貼身那一區。你被擋住的時間也算在裡面：躲在牆後超過這麼多秒，或已經跟丟（`lose_seconds`），再從牠背後露出來，牠看不到你。
  - 秒數到了，你還在牠的視野角度外，就算看不到你；再過 `lose_seconds` 秒跟丟。跟丟以後要重新認。
  - 角度只用來決定會不會注意到你。還沒認出的人，在背後照舊看不到。
  - 距離照 `zones` 的各段算，等於你在牠的正前方：出貨的三隻是 8 公尺。各段的距離如果沒有接起來，中間的空隙照樣看不到。
  - 好幾個人時也一樣：這段時間裡，牠背後那個認出過的隊友仍然算看得到。牠正在追的人到了背後，這段時間裡不會換去追更近的人。
  - **結果：在空地上繞到牠背後，通常甩不掉牠**，因為牠通常在跟丟之前就轉過來了。要甩掉牠，靠遮擋，或跑出 8 公尺、而且不讓牠走回 8 公尺內。和不寫這一格相比，只有一種情形不同：牠正在出招、站定不轉身的時候，你趁機往背後繞，以前有時會跟丟，現在不會；牠沒在出招時兩者一樣（用平面模擬算的，還沒在遊戲裡量過）。

狀態裡多出來的寫法：

| 寫法 | 意思 |
|---|---|
| 條件 `suspects` | 看得到某個人，還沒確定，察覺已經到 `wary_at`；牠另外有確定的人，或剛被別人打到時，不成立 |
| 條件 `in_state` 的 `to_seconds`（可省） | 待多久在 `seconds` 到它之間，每次進入時決定 |
| 動作 `go` 的 `speed_scale`（可省，不寫是 1） | 走多快，乘角色的 `movement_speed`。乘出來低於每秒約 0.2 公尺時，正常走也會被當成卡住 |
| 動作 `glance`：`{ "action": "glance", "degrees": [-70, 70, 180], "hold_seconds": 0.6 }` | 從開始時面向的方向算，依序轉到每個角度，各停 `hold_seconds` 秒。取代 `look_around` |

- `stalker` 的 `walk_off` 最短的秒數（`seconds`）要比 `calm` 的呼吸間隔（`sounds.moods.calm.again.to_seconds`）長，躲著的人才聽得出牠走了；有測試守。

### 3.11 怪物巡邏、可以關掉的行為，與在附近挑地方（`brains/<name>.json` version 5）

```json
"behaviours": { "patrol": true, "investigate": true, "search": true },
"hearing_behaviour": "investigate",
"wander": { "radius_metres": 5, "least_metres": 2, "way_metres": 10 }
```

| 值 | 意思 | 不寫 |
|---|---|---|
| `behaviours` | 這個大腦有哪些行為可以在出現點關掉。值只能是 `true`，意思是「有」，不是「預設開」。名字、說明與預設在遊戲的行為表（`sim/Behaviours.hpp`）。列的要和 `has`、`hearing_behaviour` 用到的完全相同 | 都不能關 |
| `hearing_behaviour` | 那個行為關掉時聽不到（`hearing` 等於 0）。被打中仍然知道從哪裡 | 聽力關不掉 |
| `wander` | 出現點沒有畫路線時，在附近隨意走 | 狀態裡用到 `post`，或有不寫 `next` 的 `rest` 時必填 |
| `radius_metres` | 下一處離出現的地方最多多遠，1～20 | |
| `least_metres` | 下一處離現在站的地方最少多遠，大於 0、小於 `radius_metres` | |
| `way_metres` | 從出現的地方走過去最多多長，不小於 `radius_metres`、最多 40。繞路太長的隔壁房間不會去 | |

| 狀態裡的寫法 | 意思 |
|---|---|
| 條件 `{ "is": "has", "behaviour": "search" }` | 這個出現點開著那個行為。`to` 由上往下取第一條成立的，所以關掉以後去哪裡就是下一條 |
| 動作 `{ "action": "go", "to": "post" }` | 走向巡邏的下一處：有路線時是路線的下一點，沒有時是抽到的一處 |
| 動作 `{ "action": "rest", "degrees": [-60, 60, 0], "hold_seconds": 1, "seconds": 2, "to_seconds": 5 }` | 停下來左右看，停的秒數在兩個數之間抽（出現點的路線寫了秒數時用路線的）。走向 `post` 之後開始停的那一刻就換成下一處。`degrees` 的中心在出現的地方是出現點的 `yaw`，在別處是走到時的方向 |
| 條件 `rested` | 停夠了，而且下一處定了 |

- 讀檔時，用到的行為每一種開關組合都走一遍：全開時離得開的狀態，每一種組合裡只要走得到，也要離得開。離得開但不合理的檢查不出來，所以出貨的大腦另有測試把 8 種組合各跑一次。
- 隨意走時一步最多替一隻找一處；連續 8 次找不到，就回出現的地方，在那裡接著左右看。
- 哪些開、路線怎麼走寫在地圖的出現點：[場景格式](../../games/object_fps_pvp/docs/scene-format.zh-Hant.md)第 6.2 節。

- `stalker` 跟丟以後（行為 `search`）不走進最後看到你的地方，而是在它外面 5～9 公尺繞：先站住看（第一眼朝著那裡），走到下一處，再看，10～14 秒後離開。`search` 開著時，被看不到的人打，也直接進同一套。
  - 看不到你的時候不往前走；跟丟的那 1 秒站在原地看著那邊。
  - 看的時候或走的途中（`go_a`）被打，先轉向開槍的地方 0.6 秒；起了疑，就盯著看 1.3 秒。看到人就追，沒看到就改用 `go_b` 走完這一段。`go_a` 可以被打或起疑打斷，`go_b` 不行，所以一直開槍也不能把牠釘在原地。
  - 附近挑不到地方時，就在原地再看一次。
  - 出現點關掉 `search` 時，跟丟就直接離開；被看不到的人打，會看一下再走到子彈來的地方。
- 出貨的大腦有 `stalker`、`inn_keeper`、`leaper`（追得上走路的人、用爪子）、`crusher`（慢、不能貼近、用拳頭）。後兩個還沒有出現點用到；要用的角色得有招式 `swipe`、樣子 `sniff`（`leaper`）與招式 `punch`、樣子 `creak`（`crusher`）。這兩個已知會這樣：
  - 有人在牠走不到的地方一直開槍時，牠會留在附近找，停火以後才回家。`leaper` 找滿時間會轉身要走，下一槍又把牠叫回來。
  - 出現點關掉「見失ったら探す」（`search`）時，被看不到的人打也不搜尋，只會警戒：`crusher` 留在原地轉過去看，`leaper` 會走到子彈來的地方看一眼。
  - `leaper` 每次重新看到人，都會先停一拍才追。

**在附近挑地方**：跟丟以後「找附近幾處」或「在外圍繞」，都是在最後知道你在的地方周圍，挑一個走得到的地方去；差別只有圓環的大小。

```json
"places": [
  { "name": "nearby", "about": "last_known", "from_metres": 0, "to_metres": 6, "least_metres": 2, "way_metres": 12 } ]
```

| 值 | 意思 |
|---|---|
| `places` | 選填。每一個是一種挑法，狀態用 `name` 指它。名字不能重複，也不能叫 `last_known`、`home`、`post` |
| `about` | 圓環的中心。目前只有 `last_known`：最後知道有人在的地方 |
| `from_metres`、`to_metres` | 離中心至少、最多多遠（只算水平）；`from_metres` 可以是 0，要比 `to_metres` 小。走過去的路上也不會比 `from_metres` 更近；出發時已經在裡面，就不比出發時更近 |
| `least_metres` | 離牠現在站的地方至少多遠 |
| `way_metres` | 走過去最多多長。牠在圓環外面時，再加上牠離圓環外緣的距離 |

| 狀態裡的寫法 | 意思 |
|---|---|
| 動作 `rest` 的 `"next": "nearby"`（可省） | 停下來看的時候，挑好下一處。`degrees` 的中心是「朝圓環中心的方向」，不是走來的方向；正好站在中心時，是身體現在的方向。這種停不算巡邏：不換巡邏的下一處，也不用路線寫的秒數 |
| 動作 `{ "action": "go", "to": "nearby" }` | 走向挑好的那一處；還沒挑過就先站著挑 |
| 條件 `rested`，寫在有 `next` 的 `rest` | 停夠了，而且下一處挑好了 |
| 條件 `{ "is": "target_beyond", "metres": 7 }` | 看得到目標，而且比這個距離遠。和 `target_within` 相反，量法相同；看不到或沒有目標都不成立 |

- 挑好的地方只用一次：走到之後、下一次 `rest` 開始時、離開或重新進入上一層狀態時作廢。
- 挑地方的 `rest` 和走過去的 `go` 要放在同一個上一層狀態裡（例如同一個 `steps`）。不然一離開那一層，挑好的就作廢，到了 `go` 會再站著挑一次。
- 路上中心變了（又聽到、又被打），先走完這一段，下一次挑才用新的中心。
- 連續 8 次挑不到，下一處就是牠站的地方，等於原地再看一次。

### 3.12 有模型的怪物（`monster_models/<id>.json`，version 1）

沒有模型的怪物是方塊。要換上模型，`character.json` 加一行 `"model": "<id>"`；刪掉那一行就完整變回方塊（`blocks` 與 `hitbox.json` 的 `shapes` 照舊必寫）。設計在 [有模型的怪物的宣告](../architecture/target/v2/pvp-monster-model-declaration.zh-Hant.md)第 3 節。

```json
{
  "version": 1,
  "id": "long_armed_husk",
  "model": "object_fps_pvp.model.monster.long_armed_husk",
  "events": "object_fps_pvp.anim_events.monster.long_armed_husk",
  "private": true,
  "feet": ["mixamorig:LeftToeBase", "mixamorig:RightToeBase"],
  "fade_seconds": 0.15,
  "stand": { "model": "object_fps_pvp.clip.monster.long_armed_husk.idle", "clip": "idle" },
  "walk": { "model": "object_fps_pvp.clip.monster.long_armed_husk.running", "clip": "running" },
  "attacks": [
    { "attack": "punch", "model": "object_fps_pvp.clip.monster.long_armed_husk.punch", "clip": "punch" }
  ]
}
```

（示意：這些 id 還沒有檔案。）

| 值 | 意思 | 不寫 |
|---|---|---|
| `model` | 模型的 AssetId。照檔案的大小與方向放：腳底在原點，臉朝 +Z，節點不能有縮放。遊戲裡沒有可以縮放或轉它的值 | 拒收 |
| `stand`、`walk`、`hurt`、`fall` | 站著、走路、被打中、倒下，各寫動作檔的 AssetId 與片段名。走路要在原地：頭尾差超過 1 公分就拒收 | `stand` 拒收；其他的照站著的樣子 |
| `run` | 跑步，寫法同 `walk`，要有 `walk` 和 `feet`。走多快用哪一段由遊戲從兩段腳下的速度算：不到走路那段的速度就走，到了跑步那段就跑，中間照比例混。跑要比走快，兩段要在一圈的同一處伸出同一隻腳：差超過 1/8 圈時「只檢查」會提醒，但不擋 | 多快都用走路的 |
| `attacks` | 哪一招播哪一段；`attack` 是 `character.json` 裡招式的 `name`，同一招只能寫一次 | 那一招站著打 |
| `events` | `gyo.anim_events` 檔的 AssetId。招式片段的 `hit` 會對齊招式打到的那一刻，一段最多一個，不能在片段的頭或尾 | 招式照片段原本的速度播 |
| `feet` | 著地的兩根骨頭，寫前腳掌（例 `LeftToeBase`、`ball_l`），不寫腳踝：腳踝在踩地時還會往前轉，算出來的一圈會偏短。走路的快慢會跟著走過的距離，一圈多長由遊戲算 | 走路照片段原本的速度播（沒有腳的怪物） |
| `fade_seconds` | 兩個動作之間混多久 | 拒收 |
| `private` | 動作在私人素材包。沒帶包的建置裡，用它的怪物是方塊 | `false` |

`hitbox.json` 可以多一段 `model_shapes`：有模型時子彈打的形狀，掛在骨頭上的球或膠囊（不收盒子），每個部位都要有；沒寫骨頭的掛在怪物身上，不跟著動作。沒寫就用 `shapes`。

有 `model` 的角色不能有 `solid_part`，招式不能有 `moves` 或 `exposes`。

`ui/block_bodies.json` 的顏色對它也有用：被打中整隻亮一下；沒有動作的招式在預告時變色；沒有 `fall` 的死後往後躺平、變暗。有動作的就看動作，不變色。血條在 `body.height` 和站著的動作第一格最高點之中較高的上方。主控台的 `show_hitboxes 1` 會畫出子彈打的形狀。

## 4. 命名

- 作者自己寫的檔案（JSON、轉換出的 WAV）與所有資料夾，一律小寫 snake_case。
- 交付的模型、貼圖、字型保留原檔名與大小寫。
- 同一個 product 內不能有只差大小寫的路徑。檢查比對 catalog 的路徑字串，不靠掃檔，因為 macOS、Windows 的檔案系統不分大小寫。
- 既有的不一致只在「有 Feature 碰到它」的批次才順便修，不為了整齊追溯改名。

## 5. AssetId 與 catalog

- AssetId 是契約。整理結構只改 `asset_catalog.json` 的 `path`，不改 `id`，C++ 不動。
- id 的語法：`object_fps_pvp` 開頭，之後是一個以上以 `.` 分隔的段，每段是小寫英數與底線。中間的段（例如 `model`、`texture`）不檢查。
- type 和副檔名要對得上：

  | type | 副檔名 |
  |---|---|
  | model | `.fbx` |
  | image | `.png` |
  | font | `.ttf`、`.otf` |
  | sound | `.wav` |
  | text | `.json` |

  要用新的 type 或副檔名時，在這張表與守衛的對照表各加一行。
- 在編輯器換檔時 id 與路徑不變（字型例外：路徑跟著新的檔名）；兩個版本要並存時才新增 id（例如 `player_v19` 與 `player_v20`）。內容變了由遊戲的 digest 查得到，不靠 id。

## 6. 依路徑載入的檔

- 一般的素材由程式以 AssetId 經 catalog 讀取。
- 依路徑讀的檔，在 `test_asset_catalog.py` 的 `RETAINED` 列出 id 與理由。目前有 6 個：`maps/` 的 `arenas.json`、`pvp_arena.json`、`pvp_corners.json`、`pvp_arena.voxel_mesh.json`、`pvp_corners.voxel_mesh.json`，以及 `rules/movement_rules.json`。
- 新增依路徑載入的檔時，也要列進 `RETAINED`。位置照第 3 節的種類決定，不因為依路徑載入就放根目錄。
- 依路徑載入的檔放在哪裡不寫成固定清單：hitbox 由誰、怎麼讀還沒定，而 Match 也已經開始經 catalog 以 AssetId 讀檔。

## 7. 只有測試用的素材

- 出貨的素材都要被產品用到：被 `apps/object_fps_pvp/` 的程式以 id 引用，或被這樣的素材的內容引用（可以一層一層往下）。只被測試引用的不算。
- 只有測試用的素材放 `tests/object_fps_pvp/fixtures/`，不列進產品的 catalog。

## 8. 來源與授權、原始檔

- 用內容編輯器匯入或換掉的素材，記在 `assets/object_fps_pvp/LICENSES/sources.json`：誰做的；別人做的再加授權和網址。編輯器寫，格式見 [game-contract.zh-Hant.md](../../tools/editor/docs/game-contract.zh-Hant.md) 第 2.4 節。
- 之前的，和不是用編輯器放進來的，記在 `assets/object_fps_pvp/LICENSES/SOURCES.zh-Hant.md`。沒有資料時寫明沒有，不猜。
- pack 的授權（例如 Universal Animation Library、Universal Base Characters 為 CC0）記錄在[附錄 A](#附錄-a素材包清單與授權記錄)。只在那裡維護，不在兩處維護同一事實。
- text 項目由作者在 repo 裡寫，來源就是 git 歷史，不用記。
- 授權只允許放進成品、不允許單獨散布的動作，不進這個 repo，放在私人素材包。模型與貼圖照舊放這裡。用法見 [creating_games.md](../creating_games.md) 的 Private animations；沒帶私人素材包的建置也要能玩。
- 原始檔（DCC 原檔、交付包、原始錄音）不進 repo，放 repo 外的美術儲存：主 checkout 的 `build/art-source/object_fps_pvp/<對象>/<交付版本>/`（git 不追蹤，不上 GitHub）。對象的路徑和本資料夾裡的一致，例如 `weapons/nailer_v2/viewmodel/version02/`。
  - 這裡的檔大多無法從 repo 重建：清建置輸出時只清 `build/target/` 與 `build/target-private/`，不要整個清掉 `build/`。說明與清單在該資料夾的 `README.md`。
  - 交付檔不要留在 `assets/object_fps_pvp/` 裡：未追蹤的檔會讓本機的 `object_fps_pvp.asset_catalog` 失敗；和要拉進來的檔同路徑時，即使內容相同，git 也會拒絕更新。

## 9. 例外

- 現有結構不符標準的地方列在 `test_asset_catalog.py` 的 `LAYOUT_EXCEPTIONS`。每筆寫違反的規則、路徑，以及由哪一批解除。
- **例外只能減少**：
  - 新增例外等於放寬守衛，要經使用者核准（舊 AGENTS §14.4）。
  - 某一批解除了不一致，就在同一批刪掉對應的例外。例外不再需要時守衛會失敗，所以例外不會留著過期。
  - 刪除已解除的例外只締不緩，已經事先核准，事後在 dev_log 報告 舊 AGENTS §14.4 的 1～5 項。
- 依路徑載入的檔原本放在根目錄，是例外；2026-11-05 由 `v8-product-asset-path-loaded-move`（併進 `v8-product-arena-v2`）搬進 `maps/`、`rules/`，例外已刪除。

## 10. 工具與其他程式

- 工具（audio_editor 寫入 catalog）與工具和遊戲共用的 `framework/` 保持中立。PvP 的標準不寫進工具，落點由 PvP 的守衛在 CI 上檢查。
- 其他 product、Engine、共通層不引用 PvP 的素材路徑。

## Design Invariants

改這一節（含刪除）要經使用者同意（舊 AGENTS §3；現行 AGENTS §2-6）。違反這一節的變更，再小也是 Architecture Delta。

| 編號 | 約束 | 守衛（`tests/object_fps_pvp/test_asset_catalog.py`） |
|---|---|---|
| DI-1 | `assets/object_fps_pvp/` 只放 catalog 列出的檔與 2 個 manifest；catalog 列出的每個檔都存在，而且被產品用到（第 7 節）。 | `test_every_asset_file_is_in_the_catalog`、`test_every_entry_points_at_an_existing_file`、`test_every_id_is_used_by_the_product` |
| DI-2 | 根目錄只放 2 個 manifest；第一段資料夾只能是第 3 節列出的種類，各放它能放的 type；貼圖放在 `textures` 資料夾。 | `test_paths_follow_the_layout` |
| DI-3 | 自足引用：text 項目以 id 引用的 model 與 texture，檔案要在該 text 項目的資料夾或它的 `textures/` 下。例外只有 `animations/`、`textures/<group>/`。 | `test_definitions_reference_their_own_files` |
| DI-4 | 整理結構時不改 AssetId，只改 catalog 的 `path`。 | 無自動守衛；審查時確認 diff 裡 catalog 只改了 `path` |
| DI-5 | 新增依路徑載入的檔，要列進 `RETAINED` 並寫理由。 | `test_every_id_is_used_or_retained_with_a_reason`、`test_retained_ids_are_still_in_the_catalog_and_otherwise_unused` |
| DI-6 | Engine、共通層、工具、其他 product 不寫 PvP 的素材路徑。 | `test_no_other_owner_names_a_pvp_asset_path` |

命名（第 4 節）、id 與 type（第 5 節）、來源記錄（第 8 節）也由守衛檢查（`test_names_follow_the_naming_rules`、`test_no_paths_differ_only_by_case`、`test_ids_and_types_match`、`test_every_file_asset_has_a_source_record`），但不列為 Design Invariants：它們是標準的細節，可以隨 Feature 調整。例外的政策見第 9 節，`test_every_exception_is_still_needed` 檢查例外沒有過期。

### Replacement Criteria

出現下面任何一種情況時，不再修補本標準與守衛，改向使用者提出「重新設計還是繼續修補」：

1. 例外表或種類表要靠條件（「若…則…」、依檔案內容判斷）才寫得出來。
2. 新增一種素材時，必須改守衛的判斷邏輯，而不只是在表裡加一行。
3. 例外不減反增：連續兩批都需要新增例外。
4. 第二個啟用中的 product 需要同一套標準，或工具需要讀這套標準才能把素材放對位置。這時標準要變成明確的 Data Contract，屬 Architecture Delta。

## 附錄 A：素材包清單與授權記錄

2026-11-12 自 `docs/architecture/3d-assets.md` 第 146～212 行移入（`v8-arch-remove-object-fps`）。原文件描述已移除的 `object_fps`（v1）的素材組裝，隨該產品刪除；這一段記的素材包授權仍有效，因為 `assets/object_fps_pvp/animations/ual_mannequin/` 用的是同一個包，所以歸到實際使用者 PvP。下文照原文翻譯，事實與日期不改；描述 v1 組裝行為的句子保留為當時的紀錄。原文見 git 歷史 `56b8dda3`。

### A.1 歷史來源清單

2026-09-20 的歷史來源清單記錄了 **511 個檔／1,076,255,418 bytes**，包含 189 個 FBX、72 個 Blender 檔、10 個 Blender 備份、61 組 OBJ/MTL、18 組 glTF/BIN、5 個 GLB、66 個 PNG，以及隨附的參考資料、readme 與授權檔。清單（`apps/object_fps/art_source/source_inventory.json`，放在本機的美術儲存，從未進 repo）的每一筆記錄原始絕對路徑、相對於 repo 的封存路徑、bytes、SHA-256、runtime 複本與只留在原始檔的理由。Runtime 對應另記 catalog ID 與 type。二進位 FBX 的項目含 mesh／骨骼／材質／片段的 metadata 與材質樣板、骨骼階層、原始 rest／bind 指紋、座標設定與原始權重統計；glTF/GLB 的項目含外部引用是否存在。其他創作檔只記身分與格式，不解碼。

| 封存的 pack | 檔數 | 選進 runtime 的內容／延後的內容 |
| --- | ---: | --- |
| Animated FPS Guns, June 2018 | 25 | 只有 Pistol。其他武器、Blender 與 OBJ 留在原始檔。 |
| Retro Weapon Pack V1 | 130 | 全部只留在原始檔：分開的手臂／槍與 84 個只含動畫的 FBX（手臂 70、槍 14）需要額外組裝／外部綁定。 |
| Ultimate Gun Pack, July 2019 | 222 | 只有 Pistol_1。其他武器／配件與其他格式留在原始檔。 |
| Universal Animation Library Standard | 9 | Standard FBX 與它自己的 mannequin。Root Motion 與其他格式留在原始檔。 |
| Universal Animation Library 2 Standard | 13 | 2026-11-30 選進 Standard FBX（`animations/ual_mannequin/UAL2_Standard.fbx`，`v8-arch-gyo2-ual2-standard`）。Root Motion、glb 與分開的女性 mannequin 留在原始檔。 |
| Universal Base Characters Standard | 112 | 兩個 FullBody FBX 與六份角色專屬的貼圖複本。其餘髮型、變體、normal／roughness 貼圖與其他格式留在原始檔。 |

### A.2 模型的限制（當時的檢查結果）

兩個 superhero 模型有三個原始 mesh、65 個骨骼節點，沒有片段。UAL1 與 UAL2 各含一個 mannequin mesh、65 個骨骼節點與 43 個片段。檢查原始檔發現這些人形來源的骨骼名稱／階層相同，但 superhero 的 rest transform 與蒙皮綁定和兩個動畫庫不同。UAL1／UAL2 在比對過的本地 rest transform 與 bind 矩陣上一致；這不代表 Engine 實作了節點對節點的對應。Retro 的手臂與其動畫檔共用 63 根骨骼的階層，同樣不能把一個檔的節點索引匯入另一個檔。Animated Pistol 有七個骨骼節點、四個 skin cluster，每個控制點最多兩個影響。

因此（v1 的）可執行組裝只在 AnimationSet 的 canonical model ID 與不可變的來源模型歸屬都和角色／武器模型相符時才接受它。不同檔案即使骨骼名稱或階層相同也拒絕。原始指紋是清單的證據，不是相容性的關卡；節點索引、參考姿勢、單位、座標轉換與綁定都有關係。不提供 retargeting、外部綁定、root motion 抽取或新的動畫狀態機。UAL1 只和它自己的 mannequin 一起使用。superhero 的定義刻意沒有 AnimationSet。

匯入器維持既有的「取最大四個權重再正規化」。正權重超過四個的原始控制點：

| 原始身體 mesh | 受影響的控制點 | 捨棄的權重占原始總權重的最大比例 |
| --- | ---: | ---: |
| Superhero male | 275 / 6,287 (4.374%) | 7.6608% |
| Superhero female | 130 / 6,408 (2.029%) | 2.2612% |
| UAL mannequin | 145 / 6,994 (2.073%) | 9.5054% |

這些數字指原始控制點，不是 renderer 拆開後的頂點。CPU 蒙皮測試涵蓋的是匯入後的表示；它們不證明和保留所有原始權重的 DCC 工具逐像素相同。

部分原始 glTF 引用了不存在的 `T_Eye_Normal_png.png`，男性模型另有 `T_Hair_1_Normal_png.png`；對應的不帶 `_png` 的檔在 pack 的其他位置。清單保留並回報這些缺失的引用。選用的 runtime FBX／base-color PNG 路徑不依賴那些 glTF 引用；原檔不改寫。

### A.3 授權

Ultimate Gun Pack、兩個 UAL pack 與 Universal Base Characters 隨附的本地授權檔都寫明 CC0。Retro 隨附的 `Readme.pdf` 允許個人／商業使用，並寫明不需要標示出處。Animated FPS Guns 沒有隨附授權檔或 readme，所以它的授權狀態在這份封存裡仍未記錄；不把其他 pack 的 CC0 套到它身上。所有隨附的授權／參考檔都逐 byte 保留在各自的 pack 裡。這是隨附文件的紀錄，不是替代授權，也不對未提供的條款做任何主張。
