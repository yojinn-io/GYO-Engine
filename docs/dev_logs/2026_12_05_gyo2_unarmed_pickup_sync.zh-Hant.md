<!-- batch: 2026_12_05_gyo2_unarmed_pickup_sync -->
# 2026-12-05 空手揮拳的後續：撿槍走正常換手、開槍聲從對齊點起播（`v8-arch-gyo2-unarmed-punch` 修訂 20）

Owner：「任務卡」空手揮拳（主會話 2026-11-30 開）。分支 `claude/gyo2-punch-pickup-sync`（從 `origin/gyo2` `f767dc596` 開，#397 合併 `efeb9dd2a` 之後）。作者 Opus 5.5／high。宣告：[unarmed-punch-declaration.zh-Hant.md](../architecture/target/v2/unarmed-punch-declaration.zh-Hant.md) 修訂 20。

## 前提

1. 使用者決定：HANDOFF `v8-arch-gyo2-unarmed-pickup-sync-seconds`，原話「兩題都照你的建議」（主會話轉來）。兩題是 #397 第 6 步審查留給主會話的：設計審查 should 2、3；純粹的 Code Review 第 5、11 項（dev_log `2026_12_04_gyo2_unarmed_punch`）。
2. 第 2 題改判：HANDOFF `v8-arch-gyo2-shot-sound-sync-offset`。使用者問「那我如何對其音效？例如換彈時的音效我如何與音頻文件對其。」，看完主會話的 A、B 後原話「改選B」：`sync_seconds` 只有「音檔裡的對齊點」一個意思，兩種聲音都選填；開槍聲從對齊點起播（`clipOffset`）；先前「寫了就拒絕」作廢。改判前已照「拒絕」寫好一版（`EventSync`），改判後拿掉，沒有提交。
3. 主會話的指示：從最新的 gyo2 開新分支、開後續 PR；宣告加修訂；補測試、跑相關的突變；期望值改變的測試照改判定的檢證寫；寫 dev_log；L1 三平台綠之後做設計審查（Opus／high）和純粹的 Code Review（Fable／high），修完再回報。

## 做了什麼

### 撿槍走正常換手（修訂 20 第 1 點）

- `PickUpItems`（`GroundItems.cpp`）：空手（`slot == 0` 且沒在換）撿起武器時，`Holding(plan.slot)` → `target = plan.slot`、`since = Interacted::tick`（撿起那一步，和 `PickupRecord` 同一個 tick）。換手由 `SwitchWeapons` 照一般的走：拳頭的 `hide_seconds` → 換到那一格 → 槍的 `draw_seconds`（`readyTick`）。
- 拳頭還在拔出時撿起：拳頭的拔出被切掉，和選槍時一樣；`readyTick` 不歸零，換到槍時改成槍的。
- 正在換時撿起：照舊只放進那一格（`[ws-pickup-changing]` 不變）。
- 聲音：撿起後會聽到拳頭收起與槍拔出，和選槍時同一條路（`PlayerSoundWatch` 不改）。`SoundCuesTests` 的 `[sound-pickup-not-draw]` 判定不變，註解改寫（它的前提「撿起時 tick 不變」不再是撿起的寫照）。

### `sync_seconds`＝音檔裡的對齊點；開槍聲從那裡起播（修訂 20 第 2 點）

- `ParseEventSound`：`sync_seconds` 改成選填（不寫＝0＝從頭）；寫了仍不可為負。
- `present::SyncFrames(sound, framesPerSecond)`：對齊點前的 frame 數（取最近的 frame；超過 `uint32` 取最大值，混音器把「偏移超過 clip」當成不出聲）。
- Client：`SendSound` 多一個 `clipOffset`；開槍聲送 `SyncFrames(shot, AU::kSampleRate)`，在開槍那一刻起播、前段跳過。換彈聲不變（提前 `syncSeconds` 起播）。
- 出貨的 Nailer、AK 的 `shoot` 拿掉 `"sync_seconds": 0.0`；`magazine_in` 的 0.33 不動。
- 端到端的對齊點測試用測試的 `setupPresentation`（載入後、交給 Client 前改呈現內容）。本分支原本給 `Setup` 加了同樣作用的參數 `editPresentation`；merge gyo2（#435 帶來 `setupPresentation`）時拿掉，改用 gyo2 的。

## 測試

Linux 容器（`docker --context gyo-linux`，`gyo-unarmed-punch`，`ci-linux` 建置）：

- `ctest -L cpu -R "^(object_fps_pvp|asset)|build.assembly"`：20/20 通過。
- `ctest -L network -R object_fps_pvp`：4/4 通過（本機才跑的 network 標籤）。
- 新測試：`[ws-pickup-change]`（`PickupTests.cpp`）；`[sound-sync-optional]`、`[sound-sync-frames]`、拒絕輸入「開槍聲的對齊點是負的」（`SoundCuesTests.cpp`）；`[pvp-shot-sound-sync]`（`ClientTests.cpp` `client: a shot's sound is played from its sync point on`）。
- `[pvp-shot-sound-sync]` 第一次寫只收排程中（`Scheduled`）的播放，失敗（`starts.size() := 0`）：開槍聲在開槍後 30 幀才 Render，送出時刻已過，混音器讓它在區塊開頭晚到起播（`Playing`，已混一個 frame）。改成兩種都收：排程中的看 `clipFrame == 對齊點`、已起播的看 `clipFrame == 對齊點 + 1`。測試的寫法改了，判定的對象不變（播放從第幾個 frame 起）。
- 三平台 L1：見文末「merge gyo2」一節（run 47501402881，三平台 success）。

## 改判定的檢證

| 判定（tag，所在 TEST_CASE） | 守的性質 | 放寬的面 | 收緊的面 | 放寬的性質由哪個判定繼續守 | 證據 |
|---|---|---|---|---|---|
| `[pu-local-pickup]`（`PickupTests.cpp` `E at a gun on the ground picks it up…`） | 空手撿起的槍會拿到手上，之後能換彈 | 撿起後「`slot == kPrimary`」→「`target == kPrimary`」（開始換手，還沒拿上） | 換手走完（跑 1 s）後再查 `slot == kPrimary`（新加）；換彈的部分照舊 | 「最後拿在手上」由同一 TEST_CASE 新加的斷言守；換手的時間由 `[ws-pickup-change]` 守 | `tests/object_fps_pvp/world/PickupTests.cpp` |
| `[ws-pickup-ak]`（`PickupTests.cpp` `the training map's AK, picked up empty-handed, is changed to…`；TEST_CASE 名「is held」→「is changed to」） | 訓練地圖的 AK 空手撿起後能開槍、用步槍子彈換彈 | 「`ActiveItem{2, 2, 0, 0}`（立刻拿上手）」不再成立 | 「`ActiveItem{0, 2, 撿起的 tick, 0}`」（開始換手、`since` 是撿起那一步）；走完後 `slot == 2` | 「拿上手、能開槍」：同一 TEST_CASE 走完換手後的 `slot == 2` 與之後的開槍、換彈；時間：`[ws-pickup-change]` | 同上 |
| Local World 的撿起（`PickupTests.cpp` `a Local World … its own player picks one up`，沒有 tag 的 `CHECK`） | Local World 是權威：自己的玩家撿得起來、拿到手上 | 「`slot == kPrimary`」→「`target == kPrimary`」：撿起後只再跑 5 步，拳頭的收起（0.1 s＝7 步）還沒走完 | — | 「撿起後會拿到手上」：`[pu-local-pickup]`、`[ws-pickup-change]`（同一個 `PickUpItems`，Local World 與 Match 走同一條） | 同上 |

## 突變（D184）

14/14 killed（Linux 容器，`run_mutations.py --only`）：

- 新的 6 個：`pvp-pickup-held-at-once`（撿起就拿上手）、`pvp-pickup-since-kept`（換手沿用上次的 tick，拳頭的收起被跳過）、`pvp-shot-sync-unsent`（開槍聲不送對齊點）、`pvp-sync-frames-none`、`pvp-sync-frames-truncated`（截斷而不是最近的 frame）、`pvp-sync-required`（對齊點必填）。
- find 改寫的 3 個：`pu-no-active-on-pickup`（不開始換手）、`pvp-k3-pickup-not-holding`（改 `slot` 不改 `target`；殺它的測試改成 `[ws-pickup-change]`）、`pvp-shot-sound-unread`（`eventSound` 的呼叫照舊，find 跟著改回）。
- 殺它的測試被改到的 5 個：`pu-view-misses-ground`、`pvp-ws-training-ak-not-placed`、`pvp-event-sound-group-unknown`、`pvp-event-sound-gain-unbounded`、`pvp-pickup-changing-replaced`。
- 全目錄的 find 都還找得到（掃過 `mutations.json` 每一筆）。
- 改判前那一版（拒絕 `sync_seconds`）加過的 3 個突變（`pvp-shot-sync-accepted`、`pvp-shot-sound-synced`、`pvp-reload-sound-at-event`）跟著拿掉，沒有提交。

## 和宣告不同的地方

1. A/B（宣告第 9.5 節）沒有重跑：宣告修訂 20 第 4 點寫了理由（腳本不撿槍、不讀事件聲音）；這是讀程式的判斷。
2. `[pvp-shot-sound-sync]` 用 `SoundHandle` 的公開編碼（`Mixer.hpp`：送出者的序號加一放在最高 7 bit、下面是序列）逐一查播放頭，因為 Client 不保留送出的 handle。編碼改了這個測試要跟著改。

## merge gyo2（`5c79da6cc`，主會話轉使用者的話「叫各卡 merge gyo2 解衝突」）

衝突四個檔，都是機械性的（兩邊都留、名字對齊），沒有設計判斷：

- `ClientWorld.cpp` 開槍聲：gyo2（#435）改成先查 shot cue（`cueOf`，沒寫就不出聲、音量讀 cue 的），本分支加了 `clipOffset`。兩邊都留：用 gyo2 的寫法，`send` 多帶 `SyncFrames(shot, AU::kSampleRate)`；註解兩句都留。
- `SoundCues.cpp`：gyo2 加的 `LeftOut` 和本分支加的 `SyncFrames` 在同一個位置，兩個函式都留。
- `ClientTests.cpp`：gyo2 加了全域的 `setupPresentation`（作用和本分支的 `Setup` 參數 `editPresentation` 相同）。拿掉本分支的參數，`[pvp-shot-sound-sync]` 改用 `setupPresentation`（設定後建 `Setup`，再清掉，和 gyo2 的用法相同）。
- `mutations.json`：兩邊都在結尾加了突變，兩邊都留（807 個、id 不重複、每個 find 都找得到）。

merge 的當下本機的建置、測試、突變沒有跑：Linux 主機連不上（`docker --context gyo-linux` 的 ssh：`connect to host 192.168.3.20 port 22: Host is down`）。主機開機後補跑（容器 `gyo-unarmed-punch` 重新啟動，同一個建置目錄）：

- 建置通過；`ctest -L cpu -R "^(object_fps_pvp|asset)|build.assembly"` 20/20、`ctest -L network -R object_fps_pvp` 4/4 通過。
- 突變 14/14 killed（和 merge 前同一組）。
- 三平台 L1：run 47501402881（head `5434a3a64`）linux-x64、windows-x64、macos-arm64 都 success。merge 前 dispatch 的 run 47397199962（head `3f704e079`）的結果沒有讀，由這一次取代。
