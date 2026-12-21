<!-- batch: 2026_11_30_gyo2_overhead_ui_followup -->
# 2026-11-30～12-01 頭頂名字的遠處顯示與擊殺時的準心（`v8-arch-gyo2-overhead-ui-followup`）

Owner：11-30 試玩問題的任務卡。分支 `claude/gyo2-overhead-ui-followup`（PR #400，開向 `gyo2`）。作者 Opus 5.5／high。宣告：[overhead-ui-followup-declaration.zh-Hant.md](../architecture/target/v2/overhead-ui-followup-declaration.zh-Hant.md)（修訂 1，1da45446）。HANDOFF 的來源列 `v8-arch-gyo2-playtest-1130-findings`。

## 前提（使用者的決定，經主會話轉達）

1. 試玩的兩件（測試包卡）：「名字顯示，在遠處反而成了一個顯眼的提醒」「擊中提示（準心）應該在擊殺的時候變成紅色」。
2. N＝A＋D：「N：我想選 A、D否則，偵查完全可以靠名字來做了。」平常不顯示名字，準心對到人才顯示，顯示的名字隨距離縮小（HANDOFF `-n`）。K1 (a)、K2 (a)：「K1、K2照建議。」（`-k1-k2`）。
3. 動工前核准：「核准」，理解也一起確認；R、S 照推薦（R-a＋停留、S1）（`-approved`）。
4. 改判定（宣告第 11 節）核准：「核准」（`-judgment`）。

## 各步

- **第 1 步（名字）**：
  - `present/Overhead`：`ui/overhead.json` v2（`name.aim{linger_seconds, fade_seconds}`、`name.scale{full_metres, min_scale}`）、`AimedNameAlpha`、`NameScale`。
  - `client/Overhead`：`CrosshairRay`（世界 camera 畫面正中的射線）、`AimedAt`（牆、門與靶子的長方體、活著的玩家的判定形狀，取最近的；同距離時牆、長方體、身體的順序）、`AimShape`。
  - `ClientWorld.cpp`：`PoseCharacters` 留這一幀所有的判定形狀；`AimNames`（PostUpdate，`ShowOverheads` 之前）寫 `AimedName`（一次一個）；`ShowOverheads` 的名字 alpha 看準心、大小看距離，血條不變。
- **第 2 步（擊殺）**：
  - `ui/hit_feedback.json` v3：`head_color` 黃、`hit_marker.kill{color, seconds}`。
  - `present::HitMarker`：`Observe` 回傳是否成為被標記的那一槍；`ConfirmKill`；`HitMarkerSample::kill`。
  - `client/HitMarks`：`KilledBy`（照 `shot.kind`：玩家看 `PlayerCombat` 的 `life`／`lifeTick` 與 `HitRecord` 的 `tick`／`attacker`；靶子看 `brokenTick`）。
  - `ShowHud`：記住被標記的那一槍、每幀問它是不是擊殺；`HitMarkerShape` 擊殺色優先於爆頭色。
- **第 3 步**：兩份審查的處置（宣告第 12 節）、突變、dev_log。
- 協議、Match、Engine 都不改。

## 和宣告不同的地方

宣告第 10 節（五條）與第 12 節（審查後的修正，最重要的是連射時的擊殺：用被標記的那一槍去問，不再要求它是最新的一槍）。

## 測試的判定

- 宣告預測 #372 的名字測試會變；實際**四個都沒有失敗**（對手、靶子本來就站在準心正前方），斷言不改。
- 改的只有兩個設定檔測試的三列（出貨檔升版後舊字串找不到），使用者核准後改（a671a9ef）。之後才跑到的、這個 PR 自己新加的兩列期望寫錯（`name.aim` → `aim`），改了（f45e5ebf）。

## 突變（D184）

- 第一輪（`mut1.log`）：#372 既有 29 條 29/29；新加的 21 條 19/21。存活的 `pvp-overhead-name-no-linger`（只測了停留的終點，剛好等於淡出的起點）與 `pvp-overhead-aim-last-met`（`CastRay` 已用最近距離當上限，`<` 只在同距離時有作用）各補一個測試後被殺。同距離的測試第一次用身體貼牆，浮點不是真的同距離，改成軸對齊的牆與長方體（面都在 z＝5）。
- 審查修正後全部重跑（`mut5.log`）：**54/54 killed**（#372 的 24＋6，這張卡的 24）。
- 跑突變途中改了程式，把舊的那一輪停掉：被中斷的那一隻留下改過的 `ClientWorld.cpp` 與突變版的測試執行檔，用 `git reset --hard` 回到乾淨的狀態後重建、重跑。

## 檢驗

- Linux（gcc-14，`ci-linux`）：完整建置通過、警告門檻通過、改到的檔 0 個警告；`ctest -L "cpu|shader"` 只差那兩列（已改），之後 Object_PvP 6/6；Lavapipe `-L gpu` 14/14。證據在主 checkout `build/evidence/gyo2-overhead-ui-followup/`。
- L1 三平台：dispatch run 46479986706（head 6c30d13f）linux-x64、macos-arm64、windows-x64 都 success，CI gate success。
- 沒跑：本機 macOS 建置；實機看畫面（瞄到才出的手感、停留秒數、縮小的下限、黃與紅好不好分、0.6 秒夠不夠）：交使用者 playtest。

## 已知、留給之後的

- 屍體不算瞄準候選：沒有測試守（要第三個玩家）。
- 同一步兩人打壞同一個靶子：兩人都紅（宣告第 2.2 節接受；怪物那張卡在狀態裡記兇手時再處理）。
- 「瞄著什麼」有三套（名字、子彈、互動）：用途不同，等互動或準心變色也要時再抽（純淨審查 3）。
