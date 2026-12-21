<!-- batch: 2026_12_09_gyo2_animation_judge_set_mutants -->
# 2026-12-09 GYO2 動畫 Profile：完整突變重跑的兩條 survived（`[tp-judge-set]`）

批次：v8-arch-gyo2-animation-profile（PR #462），完整突變重跑之後的處置。

## 發現

Linux 的完整突變重跑（head `cd0a22b5d`，主 checkout `build/evidence/pr462-cd0a22b5d{,-alone,-base}/`，紀錄在 #466 `04b88e870` 的 dev_log）：

- `pvp-tp-judge-own-set`：判命中時目標的 holding 一律當成「沒拿武器」。
- `pvp-tp-holding-off-by-one`：`HoldingOf` 回傳武器的序號，少了 + 1。

這兩條在 head 單獨跑是 survived，在基點 `24ebf2027` 是 killed。殺它們的是 `SwitchTests.cpp` 的 `[tp-judge-set]`，這次沒改過。本機（macOS）重現同樣是 survived（`head-survived.log`）。

## 原因

1. **`pvp-tp-judge-own-set`：判命中用的是淡出狀態的複本。**
   - `JudgeShots` 拿 AnimatePlayers 留下的淡出狀態的**複本**做 `Resolve`。Engine 規定新選中的規則從權重 0 開始淡入（`Resolve.cpp:189-192`）。
   - 所以判命中時就算傳錯 holding，base、aim、action 這幾層的新規則也只是「開始淡入、權重 0」，姿勢仍是 AnimatePlayers 用正確 holding 擺出的那個。
   - 沒有淡入的 lowered 層不看 `equipment`；目標也沒在開槍，開槍的跨度用不到 holding。
   - 所以出貨的淡入下，這條突變在這個情境看不出差別。M3、M4 的淡入全是 0，看得出來；是 M5 開淡入讓它活下來的。主會話轉來的推測是 M4（holding 改寫進 `equipment`／`weapon` 槽），實際上不是。
2. **`pvp-tp-holding-off-by-one`：測試的期望值用的是被測的函式。**
   - 期望的形狀用 `PW::HoldingOf(0U)` 算。突變改的就是這個函式，所以 Match 和測試一起錯，兩邊的期望對得上。
   - 基點沒有淡出狀態，armed 和 empty 兩個 World 只差在 holding，突變一來兩邊相同，`AimBetween` 找不到射線，測試失敗。
   - head 的 `ShapesOf` 在 World 的淡出狀態上擺姿勢，這個狀態帶著 AnimatePlayers 原來的姿勢，所以兩個 World 在 holding 相同時仍有差別，測試照過。
   - 上一點只把淡入關成 0 還不夠：本機只做那一步時，這條仍是 survived（`unfaded-only.log`）。
   - armed 和 empty 在 holding 相同時差在哪個維度，沒有逐一確認。

## 處置（只改測試，不改突變、不改產品程式）

`[tp-judge-set]` 改了兩處，三個斷言都沒改：

1. 同一個情境跑兩輪：出貨的內容，以及淡入全為 0 的同一套內容（`Unfaded()`）。淡入為 0 時，判命中傳進去的 holding 就是姿勢，接線看得出來。
2. 期望的形狀改成 `ShapesHeldAlong`：從新的淡出狀態，擺「一直拿著」的姿勢。holding 用 `sim::AnimationInput` 的契約字面值：Nailer 是武器表第一把，所以是 1；沒拿武器是 0。不再用被測的 `HoldingOf` 算期望值。

## 改判定的檢證（宣告第 8 節）

- **守的性質**：Match 用目標手上那一組的姿勢判命中；holding 照「0 沒有，武器表的序號 + 1」計算。
- **緩的面**：期望的形狀不再取 World 的淡出狀態，只看「一直拿著」的姿勢。測試裡雙方都不切換，出貨的淡入下兩種寫法擺出的姿勢相同（兩輪的斷言照過）。
- **緊的面**：
  - 多了淡入為 0 的一輪。
  - 期望值不依賴被測的函式。
  - holding 的換算有了獨立於實作的字面值。
- **其他判定是否繼續守**：
  - 淡出狀態在 Match 步與步之間保留：`[pvp-profile-match-fades]`。
  - 淡入時間窗：`[pvp-profile-fade-window]`。
  - 兩者都沒有變。
- **證據**：主 checkout 的 `build/evidence/v8-arch-gyo2-animation-profile/judge-set-mutants/`。
  - `head-survived.log`：重現。
  - `unfaded-only.log`：只加淡入為 0 時 1/2。
  - `fixed.log`：2/2 killed。

## 驗證

- `[tp-judge-set]` 在沒有突變時通過（101 個斷言）。手動套上 off-by-one 時，修改前的版本通過，也就是看不出來（套完已還原）。
- 這 2 條突變：2/2 killed（`fixed.log`）。
- L1 的結果記在 PR 的回報。

## 不屬於本線（基點就有，列後續）

`pvp-gw-kick-old-removes-player`、`pvp-gw-kick-same-endpoint-respawns`、`ei-not-default`：在基點 `24ebf2027` 一樣沒有被殺，或是建置失敗。
