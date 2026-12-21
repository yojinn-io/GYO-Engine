<!-- batch: 2026_11_28_gyo2_overhead_ui -->
# 2026-11-28 頭頂 UI（名字與血條，`v8-arch-gyo2-overhead-ui`）

Owner：頭頂 UI 的任務卡。分支 `claude/gyo2-overhead-ui-f702b2`（PR #372，開向 `gyo2`）。作者 Opus 5.5／high。宣告：[overhead-ui-declaration.zh-Hant.md](../architecture/target/v2/overhead-ui-declaration.zh-Hant.md)（修訂 3，e32eaf02）。

## 前提（使用者的決定，經主會話轉達）

1. O1：敵方玩家不顯示血條，怪物顯示，參考 Overwatch。O2：名字用和房間同一個字串（之後 #376 換成 `PlayerLabel(userId, name)`）。
2. O3／O4：顯示名字、隊友也顯示；驗證用測試地圖裡的靶子。
3. O6 (b)：隊友只顯示名字；O7 (a)：靶子放 `pvp_arena`＋`sandbox`＋門的 scene 檔；O8 (a′)：`JudgeShots` 只記打到的實體。
4. 動工核准：使用者「開工」（HANDOFF `v8-arch-gyo2-overhead-ui-start-impl`）。#367（99e20ae3）、#376（1bfb527b）已合併並 merge 進這條分支。
5. O9 (a)（2026-11-29，HANDOFF `v8-arch-gyo2-overhead-ui-o9`）：名字與聲音看同一份擋物（地圖的牆＋門＋靶子）；聲音模型照現狀，不開聲音傳播研究。

## 各步

- **第 1 步**：`present/Overhead`（logic：`OverheadSettings`、`ParseOverheadSettings`、`HealthFraction`、`OverheadBarAlpha`）、`assets/object_fps_pvp/ui/overhead.json`（version 1，進 asset catalog）、`client/Overhead`（client：`PlaceOverhead`＝`WorldToViewport`→`ViewportToWorld2d`，隱藏原因 `NoView`／`Behind`／`OffScreen`／`Occluded`）。`LoadPresentation` 讀 `ui/overhead.json`。P1、P2（client 的純測試）、P3、P4、P5（logic）。
- **第 2 步**：Frame World 的 `Overhead`／`OverheadPart`、`OwnHits`、`ArenaWalls`（牆從 `ClientSound` 移出，聲音與名字共用；聲音行為不變）、`NoteOwnHits`、`TagPlayerOverheads`（名字＝`PlayerLabel(userId, PlayerName)`、沒有血條）、`ShowOverheads`（Main／PostUpdate，camera 的 `kUpdateSet` 與 transform 的 `kPropagateSet` 之後）。`PlayerSnapshot` 帶 `PlayerName`；`PoseCharacters` 把頭的中心留在 `ClientCharacters::heads`。C1～C3。
- 和宣告不同的地方：宣告第 11.1 節（九條）。
- 第一次跑全部 Client 測試時，單人的案例 assert：Solo World 沒有登記 `PlayerName`，`SnapshotOf` 照樣 `Get`。改成先看 `ComponentIdOf`。

## 突變（D184：新的、find 在改動範圍裡）

- 新增 15 個 `pvp-overhead-*`。第一輪 13 killed；`pvp-overhead-no-hold` 是 wrong_failure（打中當下那一條沒有標記），補上 `[pvp-overhead-hold]`；`pvp-overhead-own-labelled` survived：自己本來就沒有 `CharacterPart`，「不是自己」這個條件是多的，拿掉條件與這個突變（剩 14 個）。修正後 `pvp-overhead-no-hold` killed：14／14 killed。

## 檢驗（第 1、2 步）

- 本機（macOS，`test` preset）：全部建置通過；`ctest -L "cpu|shader"` 260 項全過。
- 沒跑：L1 三平台（PR 線完成時 dispatch）、實機看畫面（名字晃不晃、字的大小：交使用者 playtest）、設計審查與純淨 Code Review（合併前，第 5 步）。

## 停在第 2 步（2026-11-28）

- 第 3、4 步（靶子）要等門線（#375）的 `Placed`、scene、`sandbox` 合併；2026-11-28 查 `origin/gyo2`，三者都還沒有（門線最新是宣告的 85e15d27）。照主會話的指示停下回報，不自己發明 scene 格式。
- 同日 #379（arena 規則拆分，30616969）合併：merge 進來（56a474a7），`PlaySounds` 的身體高度改讀 `rules.body`。

## 第 3、4 步（2026-11-29）

- 門線 #375（0322c45b）、#381（ba02aa57）合併後 merge `gyo2` 753c9005（655991d3，只放衝突的解法：`ArenaWalls`、流程畫面改名 `Scene → Screen`、`pvp-viewmodel-bind-parent` 的 find 加長成一處）。
- **第 3 步**（上段）：
  - `sim::WorldHitCandidate{distance, target}`、`ShotOutcome::player` → `target`。
  - 核心元件 `Shootable`（`BuildWorld` 登記）：`JudgeShots` 打到的第一個 collider 有 `Shootable` 時，`ShotRecord::target` 記它（`kind` 照舊 `World`、`damage` 0），`ShotRecord` 的 Codec 1 → 2。
  - `targets` 組（`world/Targets.hpp`／`.cpp`）：`TargetState`（決策資料，Codec 1）、`TargetShape`、`readScene`（`at`、`yaw`、`size`、`health`、`reset_seconds`、`overhead`、選填 `name`、`color`）、`DamageTargets`、`ResetTargets`（authority）。
  - `sandbox` 開 `targets`；`scenes/pvp_arena.json` 加 101～103。
  - W1～W3：`tests/object_fps_pvp/world/TargetTests.cpp`；`ChooseShotOutcome` 的名字測試在 `RulesTests.cpp`。
- **第 4 步**（下段）：
  - `TargetSnapshot`／`TargetsOf`／`ApplyTargets`（`client/TargetView`）：Frame 的靶子是同號實體（`TargetShape`、`TargetState`、`Mesh3d`，打壞時變暗）。
  - `TagTargetOverheads`：名字、有 state 時的血條、`engaged`／`always`。
  - 命中標記：`World` 而且 `target` 不是 0 也出。
  - `ClientOccluders`＋`GatherOccluders`＋`client::Occluded`：名字與聲音都看地圖的牆＋畫出來的門與靶子。
  - C4、C5 在 `ClientTests.cpp`；`Occluded` 的純測試在 `client/OverheadTests.cpp`。
- 和宣告不同的地方：宣告第 11.2 節（十條）。
- 實作中修的：
  - W2 原本假設 60 Hz，實際是 64 Hz，改成用 World 自己的步長算。
  - 兩人同時打的測試，第二個人原本站在第一個人後面，改成站在靶子側面。
  - C4 的淡出幀數改成 64 幀／秒。

### 突變（D184）

- 移動的 find 三個（`pvp-shot-wall-ignored`、`pvp-tie-higher-id`、`pvp-overhead-not-occluded`）改對到新的程式。
- 新增 20 個（`pvp-target-*`、`pvp-overhead-*` 的第 4 步），第一輪結果：
  - 20／23 killed。
  - `pvp-target-any-kind` survived：`DamageTargets` 的 `kind` 條件是多的，拿掉條件與突變。
  - `pvp-target-resets-at-once`、`pvp-target-state-while-hidden` 是 wrong_failure（先失敗的 REQUIRE 沒有標記）：補標記後 killed。
- 最後 22／22 killed；目錄 409 個，id 不重複，每個 find 都只對到一處。

### 檢驗（第 3、4 步）

- 本機（macOS，`test` preset）：全部建置通過；`ctest -R object_fps_pvp` 10 項全過。
- **A/B**（主 checkout `build/evidence/gyo2-overhead-ui/ab.py`，複製自門線；base `gyo2` 753c9005，head 這條分支）：
  - 權威 digest 1257 行、`rest` 2182 行、`input` 2866 行逐位元組相同。
  - report 的差異：protocol hash；`ShotRecord` v1 → v2；`TargetState` v1；三端的 dataset 各多 `component TargetState`、`system DamageTargets`、`system ResetTargets`。
- 沒跑：實機看畫面（交使用者 playtest）；merge commit 655991d3 單獨的建置（只建了加上第 3、4 步之後的樹）。
- L1 dispatch：run 46229316165（head 3864d278）。

## 第 5 步（2026-11-29）

- **Linux A/B**（Ryzen 7 6800H、g++ 13.3；主 checkout `build/evidence/gyo2-overhead-ui/linux.sh`，git bundle 傳 commit，重用 `gyo2-mode-config` 在主機上的建置樹；base 753c9005、head 3864d278）：權威 digest 1257 行、`rest` 2182 行、`input` 2866 行逐位元組相同；report 的差異和 macOS 相同。輸出在 `build/evidence/gyo2-overhead-ui/linux/`。macOS 與 Linux 之間的 digest 不比（A/B 只比同一台的 base 與 head）。
- **設計審查**（Opus／high，唯讀）：blocker 0、should 4、nit 8。**純淨 Code Review**（Fable／high，只給範圍 `753c9005...3864d278`）：10 項。報告都在 `build/evidence/gyo2-overhead-ui/`，處置在宣告 11.3。
- 採用的改動：
  - 擋物帶擁有者：被標示的東西自己的方塊不擋，眼睛在方塊裡也不算擋。
  - 命中標記改用 `target != 0`。
  - `NoteOwnHits` 照時間忘記命中。
  - `DoorLeafPose(shape, turned)`。
  - C5 加上柱子後面的情況。
  - 名字長度的訊息改用常數；`gap_pixels` 可以是 0。
  - `HitMarker::Observe` 的參數改名。
- 寫柱子的測試時，第一次的視線剛好沿著柱子的邊（x 11），沒有擋到。地圖解碼時的 x／z 可能看反了，改成走柱子中間（x 10.5）；宣告 11.2 第 10 列不再寫柱子的座標。
- 突變（D184：新的、改過的，以及 find 在這條線改到的段落 ±3 行內的）：47／47 killed。目錄 412 個，id 不重複，每個 find 都只對到一處。另外修正兩個 find：`pvp-overhead-not-occluded`，和門線的 `pvp-door-swing-ignored`（`DoorPose` 改成呼叫 `DoorLeafPose`）。
- 處置後的檢驗：`ctest -R object_fps_pvp` 10 項全過；A/B（macOS，base 753c9005）權威 digest、`rest`、`input` 仍逐位元組相同，report 和第 3、4 步相同。
