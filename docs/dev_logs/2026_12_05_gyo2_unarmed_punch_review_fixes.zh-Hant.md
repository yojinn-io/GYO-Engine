<!-- batch: 2026_12_05_gyo2_unarmed_punch_review_fixes -->
# 2026-12-05 空手揮拳 #437 審查的處置（`v8-arch-gyo2-unarmed-punch-review-fixes`，宣告修訂 21）

Owner：「任務卡」空手揮拳（主會話 2026-11-30 開）。分支 `claude/gyo2-punch-review-fixes`（從 `origin/gyo2` `c695e4a38` 開；#437 已合併 `60007b475`）。作者 Opus 5.5／high。宣告：[unarmed-punch-declaration.zh-Hant.md](../architecture/target/v2/unarmed-punch-declaration.zh-Hant.md) 修訂 21。

## 前提

1. 使用者的決定（主會話轉來）：原話「#437 兩題都 A」。
   - 題 1「主動收槍後撿槍要不要換手」：A。照現在，撿起就換手；不記「主動收槍」這個狀態。
   - 題 2「換彈聲的對齊模型」：A。和射擊聲同一個模型：起播時刻＝事件減對齊點，已過去的部分用 `clipOffset` 跳過。
2. 主會話交的範圍：
   - #437 審查處置裡建議採用的 8 條。
   - 題 2 的實作；題 1 補一個測試。
   - 先量 Client 會不會短暫取消換手；量到確實會，就停下回報。
   - #437 的「第 6 步：審查」寫在本 dev_log。
   - `PlaySounds` 抽純函式不做；暫緩的兩條維持。
   - 小宣告的範圍段不另交核准；碰到停止條件或要動 Engine 就停。
3. 處置的出處：共用筆記 `pr437-review-dispositions.md`（本卡寫，2026-12-05）。

## #437 第 6 步：審查（補記；#437 已合併，它的 dev_log `2026_12_05_gyo2_unarmed_pickup_sync` 不改寫）

範圍 `5c79da6cc...abdff7f17`。兩份都只讀碼、沒有執行。

- 設計審查：general-purpose，Opus／high。沒有 must-fix；兩個使用者決定都照做了；Engine 沒有改；present 不依賴 Engine audio。
- 純粹的 Code Review：pure-code-reviewer，Fable 5.2／high，只給 git 範圍。沒有阻擋性的問題。

| 指出 | 處置 |
|---|---|
| D-S1／P-1：「開始換手」寫了兩份，撿起那一份沒有 `StopReload` | 採用。本批抽成 `BeginChange`。P-1 說「沒排除有彈匣的預設武器」不對：載入時就拒了 |
| D-S2：改判定表第 3 列（Local World）「繼續守」寫錯，兩個測試都只跑 Match | 採用。**#437 dev_log 改判定表第 3 列的更正**：「Local World 會把換手走完」在 #437 沒有判定在守。本批在那個測試補斷言（見下面的改判定的檢證） |
| D-S3：宣告第 13.3、13.7 節與 `WeaponChangeTicks` 註解還寫「撿起直接拿上手」 | 採用，本批改 |
| D-S4：「撿起後會聽到收起與拔出」寫得太滿 | 採用，本批改宣告修訂 20 第 1 點 |
| P-6：`SyncFrames` 沒有下限，負數或 NaN 轉 `uint32` 是 UB | 採用，本批夾到 0 |
| D-C3：`[pvp-shot-sound-sync]` 的宣告描述沒寫 4801 | 採用，本批改 |
| D-C4 前半：新測試插在 punch 測試的說明註解和 TEST_CASE 之間 | 採用，本批移 |
| P-7 前半：`PlayRequest` 中間有一個裸的 `false` | 採用，本批改成 designated initializer |
| P-8a：主動收槍後撿槍也被強制換 | 交使用者，定 A（不改，本批補測試） |
| D-C2／P-2：換彈聲來不及提前時，對齊點落在事件之後 | 交使用者，定 A（同一模型，本批改） |
| P-3：為什麼不直接裁音檔 | 不採用：使用者選 B 時已回答 |
| P-4／D-C4 後半：Client 測試依賴 `SoundHandle` 編碼 | 現在不改；`PlaySounds` 抽純函式由主會話記進〈後續小事〉 |
| P-5：Pickup 測試寫死武器時間 | 暫緩 |
| P-7 後半／D-C5：`SyncFrames`、`[sound-pickup-not-draw]` 改名 | `SyncFrames` 因第 2 題的模型改成 `ClipFrameAt`（參數多一個，順帶改名）；tag 暫緩（sound-fill 宣告引用它） |
| P-8b：Client 可能短暫取消換手（未確認） | 本批量測，見下面「Client 的中間狀態」 |

## 做了什麼

### `BeginChange`：開始換手只有一個定義

- `world/Wielding.hpp` 加 `BeginChange(ActiveItem&, to, now, inHand, timings)`：設 `target`、`since`，手上的武器停換彈。`StopReload` 從 `PvpWorld.cpp` 的匿名命名空間搬過來，和它放在一起。
- `SwitchWeapons`（選槍）和 `PickUpItems`（空手撿起）都呼叫它。`inHand` 是手上武器保存狀態的 entity（`Wielded::state`；0＝手上沒有）；撿起傳玩家自己，因為預設武器的狀態在玩家身上。
- 行為不變。預設武器不會在換彈中，因為帶彈匣的預設武器在載入時就被拒，所以撿起時的停換彈是空操作。「撿起不經 `BeginChange`」的突變殺不掉（等價），沒有加。
- 預設武器的 `hide_seconds` 是 0 時，撿起比選槍晚一步換到（#437 設計審查 C1），沒有改。原因在排程：撿起在 PostUpdate，`SwitchWeapons` 在 Update，撿起那一步的換手已經跑過了。拳頭是 0.1 s，出貨內容碰不到。

### 換彈聲與射擊聲同一個對齊模型（使用者 A）

- `present::SyncFrames(sound, fps)` 改成 `present::ClipFrameAt(sound, sinceEvent, fps)`：事件後 `sinceEvent` 秒聽到的 frame＝`round((sync + sinceEvent) × fps)`。下限 0（負數、NaN 也是 0），上限 `uint32` 最大值。
- 射擊聲：`ClipFrameAt(shot, 0.0, kSampleRate)`，和以前一樣。
- 換彈聲：經 `present::StartOf(reloadSound, 這一 frame 的時刻 − 事件, 一個 step 的秒數, kSampleRate)`（純粹的 Code Review 後加，見第 6 步）：
  - 起播時刻在下一個 step 之內：預排，`at` 往後推到那一刻、從頭播。
  - 起播時刻已過（換彈開始得比「事件 − 對齊點」晚、frame 晚到）：現在送，跳過已過去的部分，對齊點仍落在事件那一刻。以前會從頭播，對齊點落在事件之後。
  - 更遠：這一 frame 不送。
- `SendSound` 的 `PlayRequest` 改成 designated initializer。

### 主動收槍後撿槍（使用者 A）

不改行為，補 `[ws-pickup-after-holster]`。流程：有 Nailer 的玩家選預設武器（收槍）→ 收完拿著拳頭 → 撿起 AK。結果：開始換到 AK（`ActiveItem{0, 2, 撿起的 tick, 收槍時的 readyTick}`），1 s 後 AK 在手上。

### 文件與註解

宣告修訂 21：
- 修訂 20 第 1 點「撿起後會聽到收起與拔出」改成實際行為：撿起只在權威端跑；Client 領先超過拳頭的收起（約 7 步）時只聽到拔出。
- 修訂 20 第 2 點的換彈聲與第 4.8 節的格式，註明修訂 21 的模型。
- 修訂 20 第 3 點 `[pvp-shot-sound-sync]` 的描述改成實際測試的寫法（4800／4801）。
- 第 13.3 節、第 13.7 節的「撿起直接拿上手」，以及第 9.6 節 Local World 那一列，都改了。

`SoundCues.hpp` 的 `WeaponChangeTicks` 註解，拿掉「撿起的武器留著 `readyTick`」那半句。`EventSound` 的註解改寫成同一個模型。

## 測試

Linux 容器（`docker --context gyo-linux`，`gyo-unarmed-punch`，`ci-linux` 建置）。結果見下面「本機的結果」。

新測試：
- `[sound-clip-frame-at]`（`SoundCuesTests.cpp`，`a play that starts after or before its event…`）：
  - 提前 sync 起播＝0；
  - 晚 50 ms＝2400；
  - 事件後 0.1 s＝`round((sync + 0.1) × 48000)`；
  - 比起點還早＝0。
- `[sound-sync-frames]`：加對齊點是負數＝0、NaN＝0。
- `[sound-start-of]`（`SoundCuesTests.cpp`，`a play is sent ahead to its start, or now into its clip…`；第 6 步後加）：對齊點 0.25 s、step 1/64 s：
  - 起播時刻還有 0.25 s：不送；
  - 還有 10 ms：延後 10 ms、從頭播；
  - 剛好：現在、從頭；
  - 已過 50 ms：現在、第 2400 個 frame；
  - 在事件：現在、第 12000 個 frame。
- `[pvp-reload-sound-late]`（`ClientTests.cpp`，`client: a reload's sound that starts after its time…`）：
  - 設定：用 `setupPresentation` 把換彈事件放在換彈開始（`magazineInSeconds = 0`），對齊點 0.2 s。Match 上 Nailer 少一發，按 R。
  - 判定：Client 的混音器裡有一個播放，從第 `(0.2 − 0.05) × 48000` 到 `(0.2 + 1.0) × 48000` 個 frame 之間起播。以前是 0。
  - 下限少 0.05 s：容許換彈開始的時刻取整到 step（1/64 s）。
- `[ws-pickup-after-holster]`（`PickupTests.cpp`）。
- `[pu-local-pickup]`：Local World 的撿起，再跑 1 s 後查 `slot == kPrimary`。
- `[pu-client-change-kept]`（`PickupTests.cpp`，`a Match and two Clients: the own Client never sees the change a pickup begins ended…`）：下面的量測。

測試的整理：
- Client 的兩個聲音測試共用 `DrainMixer`、`PlayStarts`：
  - `PlayStarts` render 一個 frame，回傳每個播放從第幾個 frame 起播。已起播的減 1。
  - `[pvp-shot-sound-sync]` 的判定不變：等於 4800。
- `[pvp-shot-sound-sync]` 移到 punch 測試的說明註解前面。

### Client 的中間狀態（#437 P-8b）

`[pu-client-change-kept]` 逐 frame 記錄自己的 Client 上的 `ActiveItem` 和槍的 `ItemIn`。條件：Session 的 MemoryLink，兩方向固定延遲 2 步、不掉包。結果（`-s` 印出的序列，前 7 個 frame）：

```
{0,0,0,0,-} ×5  {0,1,105,0,in}  {1,1,105,166,in} …
```

- Client 第一次看到換手（`target = 1`）的那一 frame，槍的 `ItemIn` 已經在。兩者在同一個快照到。
- 之後直接換到槍上，沒有一個 frame 回到「沒在換、拳頭在手上」。結果是 0 個 frame，所以照指示不用停下回報。
- 沒量到的：有掉包、或快照被拆開送的網路下會不會分開到。這個條件在測試的 Session 裡造不出來，未確認。

## 改判定的檢證

| 判定（tag，所在 TEST_CASE） | 守的性質 | 放寬的面 | 收緊的面 | 放寬的性質由哪個判定繼續守 | 證據 |
|---|---|---|---|---|---|
| `[sound-sync-frames]`（`SoundCuesTests.cpp` `a sound's sync point is the frames of its clip before it…`） | 對齊點換成 frame：0.25 s＝12000、照取樣率、最近的 frame、超過上限取最大值 | 無：呼叫從 `SyncFrames(s, fps)` 改成 `ClipFrameAt(s, 0.0, fps)`，期望值都不變 | 負數、NaN＝0（新加） | — | `tests/object_fps_pvp/SoundCuesTests.cpp` |
| `[pvp-shot-sound-sync]`（`ClientTests.cpp` `a shot's sound is played from its sync point on`） | 開槍聲從對齊點起播 | 無：掃播放頭的程式搬進 `PlayStarts`，已起播的「4801」改成先減 1 再比 4800，判定的對象不變 | — | — | `tests/object_fps_pvp/client/ClientTests.cpp` |
| Local World 的撿起（`PickupTests.cpp` `a Local World … its own player picks one up`） | 自己的玩家撿得起來、拿到手上 | 無 | 再跑 1 s 後 `slot == kPrimary`（新加）。這也更正 #437 改判定表第 3 列：那時寫「由 `[pu-local-pickup]`、`[ws-pickup-change]` 繼續守」，但兩者都只跑 Match | 本斷言 | `tests/object_fps_pvp/world/PickupTests.cpp` |

## 突變（D184）

用 `run_mutations.py --only` 跑（Linux 容器）：第 6 步前 14 個，第 6 步後 16 個。結果見「本機的結果」。

- find 改寫的 8 個：
  - `pu-no-active-on-pickup`：不寫回 `begun`。
  - `pvp-ws-reload-kept`：搬到 `Wielding.hpp` 的 `BeginChange`。
  - `pvp-k3-pickup-not-holding`：改 `slot`、不寫回。
  - `pvp-pickup-held-at-once`。
  - `pvp-pickup-since-kept`：`BeginChange` 收 `begun.since`。
  - `pvp-shot-sync-unsent`。
  - `pvp-sync-frames-none`、`pvp-sync-frames-truncated`。
- 新的 6 個（後 2 個是第 6 步後加的）：
  - `pvp-pickup-holstered-kept`：手上有別的物品就不換，也就是使用者的 B。
  - `pvp-clip-frame-no-floor`：拿掉下限。
  - `pvp-clip-frame-since-ignored`：不看起播時刻。
  - `pvp-reload-sound-from-start`：換彈聲的 `clipOffset` 填 0。
  - `pvp-sound-start-no-lookahead`：不預排，等起播時刻過了才送。
  - `pvp-sound-start-early`：起播時刻還沒到就現在送。
- 殺它的測試被改到的 2 個：`pvp-event-sound-group-unknown`、`pvp-event-sound-gain-unbounded`（`PvP event sounds*` 會跑到改過的 TEST_CASE）。
- 沒加的：`[pu-client-change-kept]` 是量測，沒有對應的單一突變；`BeginChange` 共用的停換彈是等價的，理由見上。
- 全目錄的 find 掃過一次。這批的都找得到；有 2 個在 `origin/gyo2` 上就已找不到：`pvp-lobby-ui-not-drawn`（`ClientWorld.cpp`）、`pvp-settings-not-saved`（`Screens.cpp`）。它們不是這批的範圍，列為後續。

## 第 6 步：純粹的 Code Review（#447）

pure-code-reviewer，Fable 5.2／high，只給 git 範圍 `c695e4a38..c0afadc79`；讀碼、沒有執行。沒有 blocker；should 6、nit 6。

| 指出 | 處置 |
|---|---|
| should 1a：`BeginChange` 收整個 `std::optional<Wielded>`，只用 `state`；撿起為此組一個 `Wielded` | 採用：改收 `K::EntityId inHand`（0＝手上沒有）；撿起傳玩家自己（預設武器的狀態在玩家身上） |
| should 1b：開始換手的前置條件沒收進去；兩邊判斷「是武器」用不同的 predicate（`BaseWeaponRules` 對 `FinalWeaponRules`） | 不採用（本批）：前置條件兩邊本來就不同（選槍要那一格有武器，撿起要空手），收進去會變成旗標；加 assert 是誤用守衛（AGENTS §3）。predicate 不同是 #437 之前就有的，目前等價；列為後續 |
| should 2：換彈聲的起播條件以 tick 為單位，第一個滿足的 frame 幾乎都晚 0～1 tick，正常情況也切掉 clip 開頭（沒有 fade-in） | 採用：本批引入的問題。改成預排（`StartOf`），起播時刻在下一個 step 之內就用未來的 `at`、從頭播；已過去才跳過。`at` 是單調時鐘、`clipOffset` 由模擬時間算，兩者只在模擬不暫停、不縮放時一致（審查附帶指出；以前的提前起播也是這樣） |
| should 3：Client 的換彈聲測試視窗寬，釘不住 `input.seconds − eventAt` 的接線 | 採用一半：「何時送、從哪裡播」抽成純函式 `StartOf`，用確定的輸入做等值測試（`[sound-start-of]`）；Client 測試只看接線（不從 0 起播），視窗照舊 |
| should 4：`PlayStarts` 用 Mixer 內部的 handle 編碼 | 不採用（本批）：和 #437 的 P-4 同一件，`PlaySounds` 抽純函式已記進〈後續小事〉，那時一起換成記錄 `PlayRequest` 的 test double |
| should 5：射擊聲寫死 `sinceEvent = 0`，晚看到的遠端開槍沒套同一模型 | 不採用：使用者定的是「開槍聲在開槍那一刻從對齊點起播」（修訂 20）；遠端開槍晚到時要不要跳過，是另一個行為決定，列為後續（交主會話） |
| should 6：撿起時對玩家自己 `StopReload` 沒有測試 | 不採用：預設武器帶彈匣在載入時就被拒，撿起時不會在換彈中，這一行是空操作、突變等價（上面「`BeginChange`」一節） |
| nit 7：`Wielding.hpp` 混進寫入操作 | 不採用：`StopReload`、`BeginChange` 是換手的規則，放在讀「手上武器」的同一處；另立 header 收益小 |
| nit 8：`sinceEvent` 沒帶單位 | 採用：改名 `secondsSinceEvent` |
| nit 9：測試標題與 tag 還是 `SyncFrames` 的；期望值重寫了公式 | 期望值採用（改成字面值 20640）；標題與 tag 不改：突變的 `cases`／`expect` 用它們，意思（對齊點換成 frame）也沒變 |
| nit 10：測試的迴圈沒有上限、秒數綁出貨內容 | 不採用：迴圈靠 tick 前進，和既有測試同一寫法；秒數綁內容是 #437 P-5 暫緩的同一件 |
| nit 11：`[pu-client-change-kept]` 只證明同一批送達時沒問題 | 同意，已寫在上面「沒量到的」；不另做 |
| nit 12：全域的 `setupPresentation` | 不採用：沿用 gyo2 的寫法，要改就整個檔一起改 |

## 本機的結果

第 6 步前（commit `c0afadc79`）：
- 建置通過；`ctest -L cpu -R "^(object_fps_pvp|asset)|build.assembly"` 20/20、`ctest -L network -R object_fps_pvp` 4/4 通過。
- 新的三個 Pickup 測試單獨跑：通過（819 個 assertion）；`[pu-client-change-kept]` 用 `-s` 印出上面的序列。
- `[pvp-reload-sound-late]` 單獨跑：通過，起播的播放 1 個、落在 7200～57600 之間（確切的 frame 沒有印出來；`pvp-reload-sound-from-start` 被殺，表示從 0 起播時這個判定會失敗）。
- 突變 14/14 killed。第一次跑的時候 `mutations.json` 還沒同步進容器，跑到一半停掉；停掉時 `SoundCues.cpp` 還是被改過的樣子，重新同步時還原（同步腳本照內容比對送檔），再從頭跑一次。上面的測試結果是在停掉之前、未改過的原始碼上跑的。
- 三平台 L1：run 47519032191（`c0afadc79`）。被第 6 步的 commit 取代，結果沒有讀。

第 6 步後：
- 第一次建置失敗：`CHECK_MESSAGE(StartOf(...) == SoundStart{0.0, 0}, ...)` 的大括號裡的逗號被巨集當成參數分隔。加括號後建置通過。失敗那一次的 ctest 跑的是舊的執行檔，不算。
- 建置通過；cpu 20/20、network 4/4 通過。
- 突變 16/16 killed。
- 三平台 L1：run 47520546941（`77132a7e8`）linux-x64、windows-x64、macos-arm64 都 success，CI gate success。

## 和宣告不同的地方

1. #437 處置第 1 列說 D-C1（預設武器 `hide_seconds` 是 0 時撿起晚一步）「可以在同一個函式裡一起處理」：做不到，原因在排程（撿起在 PostUpdate），不是在函式；沒有改，理由見上。
2. `BeginChange` 共用沒有對應的突變（等價）。
3. `[pu-client-change-kept]` 只在固定延遲、不掉包的 MemoryLink 量；其他網路條件未確認。
