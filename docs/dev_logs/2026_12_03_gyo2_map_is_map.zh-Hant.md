# 2026-12-03 地圖與模式分開（`v8-arch-gyo2-map-is-map`）

Owner：「任務卡」地圖與模式分開（主會話 2026-12-03 開）。分支 `claude/gyo2-map-is-map`（PR #422，開向 `gyo2`，draft）。作者 Opus 5.5／high。宣告：[map-is-map-declaration.zh-Hant.md](../architecture/target/v2/map-is-map-declaration.zh-Hant.md)（修訂 2，`e991bee4`）。

## 前提

1. 動工前核准：`v8-arch-gyo2-map-is-map-start-impl`（「#422 核准」，對象是修訂 2）。
2. Q1～Q6 全照推薦（`v8-arch-gyo2-map-is-map-q1-q6`）。
3. 合併順序：#421 E1 → 本卡 → #404、#421 T／S1（`v8-arch-gyo2-421-e1-before-422`）。第 2 步（規則分層、刪 `modes/`）碰 E1 的檔案，等主會話通知 E1 合併後 merge gyo2 再做。
4. 動工時 merge 了 origin/gyo2（含 #384 換槍，`cdd3402e`）：宣告第 7 節 #384 列照合進來的程式改寫。

## 做了什麼

### 第 0 步：核心 PvP 腳本可指定 arena（`6875b02f`）

- `CorePvpScript` 加 `--arena <id>`（預設照舊 0 號）。
- 改前的輸出（gyo2 `67cae72c`＋這個改動）存在主 checkout `build/evidence/gyo2-map-is-map/ab/before/`：(a) `core_pvp`＠`pvp_corners_v1`、(b) `sandbox`＠`pvp_training_v1`，各有一般與 `--report` 兩份。各跑兩次，逐位元相同。

### 第 1 步：地圖物件與模式脫鉤（宣告第 3 節）

- `GameplaySet` → `SceneKind`（`world/SceneKinds.hpp`）：只有名字、登記、`readScene`；表 `SceneKinds()` = 門、靶子、擺放點。`readMode`、`SetReader`、`SetData`、`SetBlocks`、`ReadSetBlocks`、`SetsOn`、`ActiveMode::on`、`GameplaySetOn`、`GameplaySetFixed／Frame` 與兩個 Kernel set、`needs` 與它的讀檔檢查，全部刪除。
- System 不帶條件（3.3 的 S1）：掛載輔助 `GameSystem`（`world/GameSystems.hpp`，只剩 schedule、stage、after、authority）。
- 交互是玩家的功能：`RegisterInteraction`，每個 World 都登記。地上物品與撿起也是：`RegisterGroundItems`（`PoseGroundItems`、`PickUpItems`）；擺放點（`PickupPoint`、`PickupSlot`、`SpawnPickups`）是 `PickupsKind`。登記順序照舊（核心 → 交互 → 地上物品 → 門 → 靶子 → 擺放點）：authority 的登記號碼不動。
- 新規則表 `rules/interaction_rules.json`（`reach` 1.5、`ground_item_reach` 2.0）。這一步還在模式的 `rules` 裡當一個規則種類 `interaction`（必填）；第 2 步移到共通規則。`PickupRules` 刪除；地上物品一律帶 `ground_item_reach`。`rulesDigest` 收 `interaction`，不再收 `sets`（tag `rules/5`）。
- `SceneObject` 帶種類名（不再是表的 slot）；`SceneDigest(scene)`、`PutScene(scene, world)` 不收模式。`GameContent::SceneDigest(mode, arena)` 刪除（呼叫處直接用 `SceneDigest(scenes[arena])`）。
- `ActiveMode{id, rulesDigest}` 移到 `Modes.hpp`。
- Client 的 `FocusInteraction` 拿掉「交互規則可能不在」的分支（現在一定在）。
- 模式檔拿掉 `sets`，`rules` 加 `interaction`；catalog 加 `object_fps_pvp.interaction_rules`。

測試（宣告 6.3）：

- `GameplaySetTests.cpp` 整檔刪除（驗的是被刪的機制）。
- 改判定（使用者推翻的行為本身，宣告 0.1）：門、靶子、擺放點、Client 的門，各把「core PvP 沒有」改成「core PvP＠訓練圖也有；`pvp_corners_v1`（沒有 scene）沒有」，標 `[pvp-map-is-map]`。
- `[pvp-interact-off]`：改成「沒有可交互物件的地圖上按 E，除 `PlayerInput` 外的決策資料都和沒按相同」。
- `[pvp-scene-digest]`：每個物件都算（值、id、種類）；同一張圖兩個模式的 scene digest 相同；`[pvp-scene-digest-off]`、`[pvp-scene-put-off]` 隨機制刪除，`[pvp-scene-mismatch]` 加「shelf 不同也是另一種擺設」。
- 模式：`needs`、未知的組刪除；加「沒有 interaction 規則不讀」「`rulesDigest` 收兩個 reach」。交互規則表的讀取檢查在 `PickupTests`（`[pu-read-reach]`）。
- `InventoryTests` 的 `[pvp-entry-list-used]`（數 Match 上全部物品）改在 `pvp_corners_v1` 跑：判定不變（全部物品＝入場清單做的），只是換到沒有擺放點的圖。這是改判定的檢證：守的性質「入場清單只用一次」不變；緩的面沒有（判定式相同）；為什麼要換圖：第 1 步後 core PvP＠訓練圖有 6 個擺放點的物品。

## 驗證（Mac，皆加逾時）

- 建置：`test` preset 的 world、client、logic tests、core script、`-match`、`gyo_object_fps_pvp`（Apple clang）。gcc-14、MSVC 交給 L1。
- 測試：world 131／131；client 四段與 logic 全過；`ctest -R object_fps_pvp\.` 全過（`match`、`match_load_threads`、`match_mode_unknown`、`match_process`、`gateway_client` 在建好 `-match` 後重跑通過）；`asset.catalog`、`build.assembly` 通過。
- A/B（宣告 6.2；`build/evidence/gyo2-map-is-map/ab/step1/`）：
  - (a) `core_pvp`＠`pvp_corners_v1`：和改前**逐位元相同**（停止條件「沒有 scene 的地圖也被改到」沒有發生）。
  - (b) `sandbox`＠`pvp_training_v1`：和改前逐位元相同。
  - 另跑 `core_pvp`＠`pvp_training_v1`：已經和改前的 sandbox＠訓練圖逐位元相同（兩個模式的規則表是同幾個檔，scene 現在照地圖放）。這就是第 2 步 (b′) 要守的性質，第 1 步已成立。
- 突變（D184；選法：新的、`find` 在改動範圍、殺它的測試被改；`build/evidence/gyo2-map-is-map/mutations/step1-*`）：
  - 刪除 9 條（守的是被刪的機制，內容存在 `step1-dropped.json`）：`pvp-set-always-on`、`pvp-set-never-on`、`pvp-set-unknown-accepted`、`pvp-set-settings-undigested`、`pvp-set-mode-settings-not-put`、`pvp-set-needs-unchecked`、`pvp-door-needs-missing`、`pvp-scene-digest-off-counted`、`pvp-scene-put-ignores-mode`。
  - 新加 6 條：`pvp-scene-digest-filtered`、`pvp-scene-put-filtered`（「又篩」的代替：只算／只放第一個物件那一種）、`pvp-rules-digest-no-interaction`、`pvp-interaction-ground-reach-unhashed`、`pvp-mode-no-interaction-accepted`、`pu-ground-reach-not-rules`。`find` 因改動而更新的 6 條（意圖不變）：`pvp-mode-unknown-rule-kind`、`pvp-scene-digest-value-ignored`（只改 expect）、`pvp-scene-not-put`、`pvp-focus-not-found`、`pvp-rules-digest-no-death`、`pu-spawn-on-client`。
  - 第一輪 57 條：56 killed；`pvp-death-rules-optional` 失敗但訊息不對——「缺 death」那一案也缺新的必填 `interaction`，突變後被 interaction 的檢查先擋。那一案補上 `interaction`（每一案只缺一樣，原本的意圖），重跑該條與 `pvp-mode-no-interaction-accepted`：2／2 killed。
  - PR 線合併前的完整重跑沒有跑。
