<!-- batch: 2026_12_06_gyo2_target_hit_marker_fix -->
# 2026-12-06 射擊壞掉的靶子不再亮命中提示（`v8-product-target-hit-marker-fix`）

Owner：「任務卡」靶子命中提示（GYO2 主會話 2026-12-06 開）。分支 `claude/gyo2-target-hit-marker-69c86b`（從 gyo2 `adb177f54` 開，開向 `gyo2`）。實作 Opus 5.5／high。

## 前提

1. 使用者試玩回報：「我射擊屍體依然出現命中提示。」主會話問「『屍體』是不是訓練場裡被打壞、變色的靶子？修法 A」，使用者回「是的，照建議」（HANDOFF `v8-arch-gyo2-target-hit-marker-fix`）。
2. 修法 A：靶子壞掉時拿掉 `Shootable`、重設時加回；碰撞體不動（子彈照樣被擋）；不改 wire；不在 Client 另加判斷（那是 B，沒選）。
3. 主會話讀源碼的推斷（未重現）：壞掉的靶子仍有 `Shootable`，`JudgeShots` 照樣把它寫進 `ShotRecord::target`；`DamageTargets` 扣 0；Client 只看 `shot->target != 0` 就亮命中提示（`ClientWorld.cpp` 的 `HitMarker::Observe`），頭頂血條的「被打過」（`NoteOwnHits`）同一個判斷。

## 再現

先寫測試、不改程式，跑一次（證據 `build/evidence/target-hit-marker/before-world.txt`、`before-client.txt`，主 checkout，git 不追蹤）：

- 世界層 `world: targets: a broken target stops a shot but is not named until it is whole again`：壞掉後 `Shootable` 還在（`TargetTests.cpp` `[pvp-target-broken-not-shootable]`），射它 `target` 是靶子（`[pvp-target-broken-not-named]`）。
- Client 層 `client: overhead: an own shot at a broken target shows no hit marker; whole again, it does`：自己的滑鼠點擊開槍、Match 的 `JudgeShots` 判定，命中提示亮了（`[pvp-target-broken-no-marker]`），`ShotRecord::target` 是靶子。
- 兩個 TEST_CASE 只在「射壞掉的靶子」這幾個判定失敗，重設後的部分本來就通過。原因和主會話的推斷一致，沒有別的東西亮提示。

## 做了什麼

- `ResetTargets`（`src/world/Targets.cpp`）：每步更新完靶子的狀態後，`Shootable` 跟著狀態走——壞掉（`brokenTick != 0`）就移除，完好就加回（只在和現況不同時下 command）。仍是權威端的 System（`OnServer`；Local World 本來就是權威）。
- 打壞靶子的那一發：`JudgeShots` → `DamageTargets` → `ResetTargets` 同一步依序跑，`Shootable` 在這一發判定之後才拿掉，所以那一發仍點名靶子，擊殺提示（`KilledBy` 看「在那一發的 tick 壞掉」）照舊。
- Client 不改：它從 Match 收 `ShotRecord`，Match 不再點名壞掉的靶子，命中提示與血條計數一起好。
- 註解：`Components.hpp` 的 `Shootable`（「兩端從場景放」之外加上「權威端的 set 在它不接受射擊時拿掉、之後放回」）、`Targets.hpp` 的 `ResetTargets` 說明。

## 測試

本機（Intel Mac，`test` preset；證據 `build/evidence/target-hit-marker/`）：

- 改後：`world: targets:*` 11/11、`client: overhead: *`＋`client: hit marks*`＋`client: an own shot*` 21/21 通過（`after-world.txt`、`after-client.txt`）。
- `ctest -L "cpu|shader"`：295/295 通過（`ctest.txt`）。
- network 標籤（本機才跑）沒有跑：這次只改權威端的 `ResetTargets`，wire 不變。
- 三平台 L1：見下面「L1」一節。

## 改判定的檢證

| 判定（所在 TEST_CASE） | 守的性質 | 放寬的面 | 收緊的面 | 放寬的性質由哪個判定繼續守 | 證據 |
|---|---|---|---|---|---|
| `CHECK(match.Shot(shooter).target == kTarget)` →「`== 0`」（`TargetTests.cpp` `at nothing left a target breaks, takes no more, and is whole again after its reset time`，沒有 tag） | 壞掉的靶子被射時的判定 | 「壞掉的靶子仍被點名」不再成立（這正是使用者回報的不良，修法 A 改掉的規格） | 改成「壞掉的靶子不被點名」 | 「壞掉的靶子仍擋子彈」：新 TEST_CASE 的 `[pvp-target-broken-stops]`（距離仍是 2.85 m）與 rival 不被打到；「打壞的那一發仍點名」：`[pvp-target-breaking-shot-named]`；「壞掉不扣血」：同一 TEST_CASE 的 `[pvp-target-broken-takes-none]` 不變 | `tests/object_fps_pvp/world/TargetTests.cpp` |

## 突變（D184）

8/8 killed（本機 Intel Mac，`run_mutations.py --only`；證據 `build/evidence/target-hit-marker/mutations.txt`）：

- 新的 3 個：`pvp-target-broken-stays-shootable`（壞掉不拿掉 `Shootable`；世界層 `[pvp-target-broken-not-shootable]` 殺）、`pvp-target-broken-marker-client`（同一個突變，Client 層 `[pvp-target-broken-no-marker]` 殺）、`pvp-target-reset-not-shootable`（重設不加回；`[pvp-target-reset-shootable]` 殺）。
- find 在改動範圍、殺它的測試被改到的 3 個：`pvp-target-never-breaks`、`pvp-target-never-resets`、`pvp-target-resets-at-once`。
- 順帶：`JudgeShots` 對 `Shootable` 的 2 個（`pvp-target-every-wall-named`、`pvp-target-shootable-unnamed`）。
- 目錄裡 `file` 是這次改到的檔案的 16 筆，find 都還恰好找到一次。

## 純粹的 Code Review

`pure-code-reviewer`（Fable／high，報告自述 Fable 5.2），範圍 `adb177f54..dc3090b0e`，只給範圍。沒有阻擋合併的項目。

| 項 | 內容 | 處置 |
|---|---|---|
| 1（中） | Client 端的 `Shootable` 是場景給的、永遠在，和權威端「現在接受射擊」的意思不同；Client 現在沒有程式讀它 | 不在這張卡改（修法 A 的範圍外，牽涉場景建構兩端共用）；轉主會話 |
| 2（中） | `brokenTick` 與 `Shootable` 是同一個事實兩份，靠每步對齊；經別的路徑改 `TargetState` 時晚一步 | 遊戲內 `TargetState` 只經 `DamageTargets → ResetTargets` 改，同一步對齊；把恢復那一刻也釘住：`[pvp-target-reset-shootable]` 改成「狀態恢復的那一幀就有 `Shootable`」（原本多跑 2 幀才查） |
| 3（低～中） | `ShotRecord::target == 0` 多一種意思（擋下的是暫時不接受射擊的 `Shootable`）；之後每種 `Shootable` 都要各寫一份對齊 | 現在不動；轉主會話，第二種 `Shootable`（怪物、箱子）出現時再看要不要抽成共用機制 |
| 4（低） | 測試：打壞靶子的迴圈重複、`400`／`Run(2)` 盲等、`2.85` 寫兩次、Client 測試到不了的防禦分支 | 改：`TargetMatch::Break`、恢復 tick 用 `sim::TicksFor` 算、`kToNearFace`、直接解參考。點擊的 helper（檔內既有的債）不在這次抽 |
| 5（低） | `ResetTargets` 的巢狀 `if` | 攤平成兩個條件。`was` 的命名是既有程式，不動 |

審查修正後：世界層 11/11、Client 層 21/21（`review-world.txt`、`review-client.txt`）；突變的 find 跟著改（`pvp-target-broken-stays-shootable`、`pvp-target-broken-marker-client`、`pvp-target-reset-not-shootable`），同樣 8 個重跑 8/8 killed（`mutations-review.txt`）；`ctest -L "cpu|shader"` 295/295（`ctest-review.txt`）。

## 和指示不同的地方

1. 卡片說「既有的 `a hit on a Shootable shows no hit marker` 等也要過」：repo 裡沒有這個名字的測試。最接近的是 `client: overhead: a target's bar shows once the own shot hits it, by its health, with the hit marker, and fades`（`[pvp-overhead-target-marker]`），通過。
## L1

run 47621963565（dispatch，head `87bb803ac`，審查修正後）：linux-x64、windows-x64、macos-arm64 三平台 success，CI gate success。第一次的 run 47620916956（`dc3090b0e`）因審查修正而取消。
