<!-- batch: 2026_12_09_gyo2_animation_pure_review_2 -->
# 2026-12-09 動畫 Profile 線 純淨 Code Review②（遊戲：M0、M3～M5）的處置（`v8-arch-gyo2-animation-profile` review-2）

Owner：「任務卡」動畫 Profile 實作（GYO2 主會話 2026-12-08 開）。分支 `claude/gyo2-animation-profile-51a111`（PR #462，開向 `gyo2`）。審查 `pure-code-reviewer`（Fable 5.2／high，照 navigator 不另徵同意；遊戲端接上 Profile、兩端各自 Resolve 並以淡入中的姿勢判命中，屬複雜功能，照 12-09 試行的規則用 Fable）；處置 Opus 5.5／high。

## 前提

1. 宣告 `docs/architecture/target/v2/animation-profile-declaration.zh-Hant.md` 修訂 1 第 6.5 節：純淨 Code Review②給遊戲的 git 範圍（M0、M3～M5），預算「審查與處置 3 小時」。
2. 審查的 prompt 只寫範圍：`24ebf2027..7f7f4ba2b` 下的 `games/object_fps_pvp/src`、`games/object_fps_pvp/include`、`tests/object_fps_pvp`（不含基準 JSON 與 `CMakeLists.txt`）。
3. 報告：主 checkout 的 `build/evidence/v8-arch-gyo2-animation-profile/review-2/pure-review-2.md`。結論：blocker 0、should 6、nit 7。
4. 處置的判準照審查①（dev_log `2026_12_09_gyo2_animation_pure_review_1`）：小、確定、不動已核准設計的這次就改；指向已核准設計的轉主會話；改的是大形狀、超過預算的記為後續候選；誤用的檢查不加。

## should

| # | 審查的論點 | 處置 |
|---|---|---|
| S1 | 遊戲值與 Profile 的接線手寫在六處、數量用魔術數字檢查；`JumpPhase`、`ActionHit` 與值名的對應只靠 enum 的順序；多出的名字報不出來 | **改**：`CharacterRig.cpp` 的三張表——狀態維度（名字、值名、取哪個值的函式；enum 用 `switch` 逐個寫明，調換 enum 順序不會錯）、參數與時鐘（名字＋`ProfileValues` 的成員指標）。`ProfileSlots` 只剩依表序的 id；`FindSlots`、`ResolveBody` 走表；Profile 宣告而遊戲不給的名字逐一報出（「clock 'extra' the game does not give」，`[pvp-profile-slots]` 改成檢查名字）。新突變 `pvp-profile-jump-airborne-as-land`（enum 對應錯位） |
| S2 | `Locomotion` 的 `jumpSince` 與 `leftGround`／`landed` 重複，`ProfileValuesOf` 的三個三元式兩邊同值，只對測試手組的狀態有作用 | **改**：刪 `jumpSince` 與 `JumpTimeOf`；跳的三個時鐘都從 `leftGround`、`landed` 算；`Advance` 的相位轉移也看它們。「從未」統一成「一個相位前就結束了」（開始時兩者都倒填）。基準與 Profile 測試的夾具改設 `leftGround`／`landed`（下面改判定）。基準比較照過 |
| S3 | `respawned` 是存在狀態裡的一次性事件，`Advance` 與 `ResolveBody` 時序耦合；`JudgeShots` 讀到同一個旗標再重設一次；`diedAt` 被清淡出狀態抵銷、觀察不到；`Locomotion` 名字不對 | **改**：`Advance` 回傳「這一刻開始新的生命」，`Locomotion` 不再存旗標；新的 `character::AnimateBody`（`Advance`，新生命就清淡出狀態，再 `ResolveBody`）給 Match、Client 與測試共用，`JudgeShots` 只 `ResolveBody` 副本、不再重設。刪 `diedAt`：活著時沒有死亡的片段在播或淡出（新生命從新的淡出狀態開始），`deathSeconds` 活著為 0。新測試 `[pvp-anim-new-life]`（同一條命、死亡、重生、漏看死亡、從死亡開始看），新突變 `pvp-anim-new-life-same-life`。**不改名** `Locomotion`：它在 `PlayerMotion::locomotion` 與兩端、約 40 處測試，主體仍是步態；註解寫明它也記片段的開始時刻 |
| S4 | `BodyPoser` 的緩衝在 Match 端每步重做；`JudgeShots` 每對射手與目標深拷貝淡出狀態 | **改**：Match 的 `AnimatePlayers` 與 `JudgeShots` 用 Kernel 的 `Local<T>`（照 Bevy 的 `Local`，system 自己的狀態，不進 Match 的狀態）跨步保留 `KeptPoser`；`JudgeShots` 的淡出狀態副本也放在 `Local`，賦值沿用容量。`KeptPoser` 記住它是為哪個角色（`shared_ptr`）做的，角色換了（內容重新讀取）就重做；Client 的資源也改用它（以前只在第一次做，沒有看角色）。新測試 `[pvp-poser-kept]`、新突變 `pvp-poser-kept-for-another`。**不改**：resolve 與 pose 的緩衝不拆（兩端都是 resolve 完接著 pose，同一個生命週期）；`JudgeShots` 每對射手與目標擺一次姿勢是舊結構就有的（每個目標每步只擺一次要快取命中形狀並處理同一步內的變化），記為後續候選 |
| S5 | `LoadCharacterRig` 約 165 行；武器片段的手工走訪重複 `Compile` 已整理的清單；同函式兩個不同意義的 `pooled` | **改一點**：lambda 改名 `put`，不再和片段序號的 map 同名。**後續候選**：抽出「Profile＋武器片段＋綁定」成函式、錯誤脈絡改從編譯後的規則 id（已帶 `weapon.path/` 前綴）反查以刪手工走訪、`Bind` 直接查池。約 1.5 小時，牽動 M4 的錯誤訊息測試（`[pvp-equipment-clip-unnamed]` 等），超過這次預算 |
| S6 | 依 holding 的三張平行表由兩個迴圈填；`setShotSeconds`／`SetShotSeconds` 名字過時 | **改**：改名 `shotSecondsByHolding`、`ShotSecondsOf`；三張表在同一個迴圈填。不併成一個 struct：開槍的跨度在 `sim`（Match 與 Client 共用、不認得 Profile），`equipment`／`weapon` 的值在 `character`，依賴方向不允許放在一起 |

## nit

| # | 論點 | 處置 |
|---|---|---|
| N1 | 錯誤訊息寫死檔名；版本號是裸常數 | **不改**：出貨的 catalog 把 id 對到這兩個檔名，訊息照檔名讀起來直接；武器 fragment 的 `Compile` 錯誤指到規則時，規則 id 帶武器路徑（`weapon.path/`），不指到規則的錯誤（例如維度不是 open）看不出是哪把，併進 S5 的後續候選。版本號各在讀它的一處 |
| N2 | 進度算了沒人用；`ReadRoleClips` 位置；`ModelSpace` 公開；`ResolveBody` 的回傳值 | **改一半**：`ProgressOf`、`ReloadProgressOf` 改成回 `bool` 的 `During`、`Reloading`。`ReadRoleClips` 的搬移、`ModelSpace` 與回傳值不改：搬到 Client 要拆 `sim` 的檔與 CMake，只換位置；後兩者測試直接用 |
| N3 | 同名異義 | **改一個**：`ProfileValues::lifeSeconds` → `lifeElapsedSeconds`。`lifeElapsedSeconds` 可負是讀快照時的實況（輸入的生命開始在這一刻之後），死亡的時鐘夾 0 是片段的取樣起點，兩者意思不同；`ThirdPersonHold::rules` 對應 weapon.json v2 的鍵 `rules`（M4 的資料契約），不改 |
| N4 | presentation 與 Profile 各自指名步態片段 | **不改**：M5 之一的 dev_log「和宣告不同的地方」第 1 點比過三種做法，選了這個（`assets.zh-Hant.md` 3.5 節寫明兩邊要一致） |
| N5 | Client 兩張同鍵的 map 與兩個清除迴圈 | **改**：一張 `std::map<EntityId, PW::PlayerMotion>` |
| N6 | `"none"` 與資料的名字共用值空間；沒有自帶規則的武器的 hold 合不合法取決於別的武器 | **不改**：擋 `"hold": "none"` 是誤用的守衛（AGENTS §3）；open dimension 由 fragment 加值是 M4 核准的形狀（宣告第 3.2 節），hold 合法就是「Profile 有這個值」 |
| N7 | 測試的設計 | **改一個**：淡入時間窗從出貨 Profile 的層與規則的最長淡入取，不再寫死 0.15。`PlanSamples` 是 M0 宣告的基準生產端（第 8 節，M4 起只剩新路徑），情境表、掃描參數、`23U`、讀改寫檔的 helper 不改：可讀性，不影響判定 |

## 改判定（宣告第 8 節）

| 既有判定 | 改成 | 守的性質與誰接著守 |
|---|---|---|
| `AnimationTests.cpp` 的 `[pvp-profile-clocks-held] the death's clip keeps its time`（活著時死亡的時鐘接著上一次死亡走） | 活著時 `deathSeconds` 為 0；測試名改成「the reload's as the state kept it; alive, no death's」 | 原本守的是「淡出中的死亡片段照自己的時間走」。M5 起新的生命清淡出狀態，活著時沒有死亡片段在播或淡出，這個值觀察不到（審查 S3）。死亡中照輸入算的時鐘照守（同一測試的 `deathSeconds == 0.5`），重生不帶死亡姿勢由 `[pvp-profile-respawn-afresh]` 守 |
| `AnimationBaselineTests.cpp` 的跳躍情境、`AnimationProfileTests.cpp` 的跳躍選擇：夾具設 `jumpSince` | 設 `leftGround`（空中：離地＝進入空中的時刻減去起跳的時間）、`landed` | 情境的時鐘值相同（推算；基準比較照過）；選擇照舊 |
| `HoldingTests.cpp` 的 `[pvp-profile-slots]`：訊息「10 clocks, the game gives 9」 | 訊息指名「clock 'extra' the game does not give」 | 變緊：多出的名字被指出 |

## 驗證

證據在主 checkout 的 `build/evidence/v8-arch-gyo2-animation-profile/review-2/`。

- `gyo_object_fps_pvp_world_tests` 262 passed（1 skipped：寫基準的測試案）、`gyo_object_fps_pvp_logic_tests` 120 passed、`gyo_object_fps_pvp_client_tests` 204 passed、`gyo_animation_model_tests` 23 passed。基準比較照過（S2 改了跳躍時鐘的算法與夾具）。M5 開淡入的 A/B 數值不變（窗內 0.517／0.0096／0.167／0.080／0 m，窗外 0）。
- `ctest -L 'cpu|shader'`：300/300 passed（`ctest-cpu.log`）；建置無 warning。
- 突變（D184）：
  - 新 4 條：`pvp-profile-jump-airborne-as-land`、`pvp-anim-new-life-same-life`、`pvp-poser-kept-for-another`，以及改名的 `pvp-profile-aim-as-lowered`（原 `pvp-profile-aim-negated`：參數走成員指標的表後，取負做不到，改成「aim 讀到 lowered 的值」）。
  - find 因改動而更新的 14 條：`pvp-profile-stance-unset`、`pvp-profile-jump-clock-life`、`pvp-profile-slots-count-unchecked`、`pvp-profile-respawn-kept-fades`、`pvp-anim-respawn-never`、`pvp-client-fades-dropped`、`pvp-profile-match-fades-reset`、`pvp-gait-not-judged`、`pvp-tp-set-shot-seconds-ignored`、`pvp-tp-digest-no-set-shot-seconds`、`pvp-profile-death-clock-negative`、`pvp-profile-reload-blocked-by-hit`、`pvp-equipment-clip-unnamed`，以及上面的 aim。
  - 相關 47 條（find 在改動行內、殺它的測試案改過、基準夾具改過）：46 killed，`pvp-profile-aim-as-lowered` 是 `wrong_failure`（aim 為 0 時 aim 層的 1D 混合只取一個點，基準在比數值前先比到取樣數 4 對 3）。expect 改成和其他基準突變相同的正規式後重跑 killed（`mutations.log`、`mutations-2.log`）。
  - S4 之後相關 4 條：4 killed（`mutations-3.log`）。目錄共 981 條。
- 開淡入 commit `7f7f4ba2b` 的 L1（run 48180811658）：被這個 commit 的 push 取代、取消（macOS arm64 的 runner 緊，主會話指示只看最新 code commit 的 L1）；這個 commit 的 L1 結果寫在 PR 的回報。

## 時間

宣告第 6.3 節：審查②與處置估 3 小時。審查 07:53 開始（約 6 分鐘），處置從 07:59 到 08:33（`date`）。
