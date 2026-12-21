<!-- batch: 2026_12_04_gyo2_sound_fill -->
# 2026-12-04 音效補齊（`v8-arch-gyo2-sound-fill`）

Owner：「任務卡」音效補齊（主會話 2026-12-04 開）。分支 `claude/gyo2-sound-fill`（PR #427，開向 `gyo2`，draft）。作者 Opus 5.5／high。宣告：[sound-fill-declaration.zh-Hant.md](../architecture/target/v2/sound-fill-declaration.zh-Hant.md)。

## 前提

1. Q1～Q4 都是 A（宣告第 10.1 節）；使用者的原話是「後面看看效果，有問題再調」，所以是先採用、看效果再調。
2. 動工前核准：`v8-arch-gyo2-1204-approve-411-427`（「#411 修訂 3 核准，#427 核准」）。
3. `PickupRecord` 照 `ShotRecord` 的先例，在入座時就加上。#410、#404 預計比這張卡先合併；它們合併後，用 fetch＋一般 merge 跟上，解決衝突（主會話 12-04 指示）。

## 做了什麼

### 第 1 步：五個佔位音（`6903f20ff`）

- 新增 `sounds-src/wav16.py`：把門的 `write()` 抽出來共用。抽出前後，門的兩個 WAV 的 sha256 都沒變（`3edadd43…`、`129f8bb0…`）。
- 新增 `sounds-src/placeholder_sounds.py`：seed 固定為 `20261204`，產生收槍、拔槍、空扣、死亡、撿起五個 WAV。同一台機器跑兩次，輸出逐位元相同。
- catalog 加五列，`LICENSES/SOURCES` 加一列。

### 第 2 步：音量群組與單一送出口（資料格式升版）

- `sfx.json` 升到 v6：加上 `groups`（`effects`: 1.0），13 個 cue 都必須寫 `group`，而且要在 `groups` 裡。新增五個 cue。
- `viewmodel.event_sounds.json` 升到 v2：`magazine_in` 加 `group`。讀取改由 `present::ParseEventSound` 負責，Client 不再自己讀這三個欄位。
- `present::Grouped`：增益乘上群組係數；未知的群組回傳 0（讀檔時已經拒絕）。
- Client 的所有聲音都經過 `SendSound` 送出：cue、換彈聲都一樣。腳步和補齊的 cue 共用 `sounded`：自己的聲音置中，別人的空間化。

### 第 3 步：空扣與撿起的記錄（wire、權威）

- `UseWeapons`：在可以開槍的時機（就緒、不在換彈、冷卻已過）按下 Fire，而彈匣是空的，就寫 `PlayerCombat::lastDryTick = now`。全自動武器按住不放，只寫按下的那一步。其他狀態都不動。戰鬥 Codec 升到 4，hash 也算入 `lastDryTick`。重生時保留它。
- `PickupRecord{tick}`：authority（NoRollback，登記在 `OnGround` 之後）加上複製（Codec 1）。入座時就有（`PlayerSpawn` 和兩處 `spawn.New`）。`PickUpItems` 只在真的有東西移動時寫入（整件撿起、或併進手上的疊）。被拒絕時不寫。
- Client：快照、內插、Frame World 都帶上 `PickupRecord`。

### 第 4 步：表現層的判斷

- `RecordWatch`（空扣、撿起共用）、`WeaponChangeWatch`（收槍、拔槍）、`DeathWatch`。第一次看到某個玩家時，只記下基準，不播放。
- `PlaySounds` 對每個玩家各放一組 watch。玩家離開後就刪掉。

## 測試

- logic：sfx v6 的讀取與拒絕、群組係數、event sounds v2、三種 watch、catalog 裡每個 sound 都能被 `WavLoader` 載入（測試 10）。logic 測試因此多連了 `GYO::Audio`。
- world：`DryFireTests.cpp`（新檔，4 案）與 `PickupTests.cpp`（新增 1 案、4 個 subcase，另在既有兩案各加 1 個檢查）。
- 本機（macOS arm64）：logic 101/101、world 143/143；`ctest -R object_fps_pvp -L cpu -j6` 10/10。第一次跑時 world 逾時（120 s），同一輪的 core_script 也花了 117 s（平常 1.3 s），是當時機器負載重；重跑一樣的指令，world 13.9 s。world 單獨跑 12.3 s，新加的 5 案合計 0.08 s。

## 第 5 步：突變與審查（`568b229ca` 之後）

- 相關突變（D184）：在 `568b229ca` 上跑了新的 24 個，加上 find 改寫的 2 個（`pvp-cooldown-ignored`、`pvp-remote-steps-silent`），結果 25/26 killed。`pvp-pickup-record-not-replicated` 是 wrong_failure：Client 上沒有 `PickupRecord`，測試直接解參考就 SIGSEGV，輸出裡沒有 expect。設計審查事先就指出了這一點。證據：主 checkout `build/evidence/v8-arch-gyo2-sound-fill/mutations-568b229ca.txt`。
- 設計審查（Opus／high）：沒有 blocker；should 2、nit 6。純淨 Code Review（Fable 5.2／high，只給 git 範圍）：沒有 blocker；should 8、nit 8。兩份都存在同一個目錄。

處置：

| 指出 | 處置 |
|---|---|
| 設計 should 1：第一次觀察沒拿武器就定死基準｜純淨 S1：同一個機制寫了三種｜純淨 S5：接線沒有測試 | 只留 `RecordWatch`。新增 `PlayerSoundWatch`，把玩家狀態轉成 cue。換槍只在手上有武器時看。接線移進 present，有測試（`[sound-change-first-held]` 等） |
| 設計 should 2：突變會 SIGSEGV | 測試先 `REQUIRE_MESSAGE(record != nullptr, "[pickup-record-public] …")`，再讀值 |
| 設計 nit 1：`[dry-predict]` 驗不到預測 | 按下的那一幀先確認 Match 還沒有，再確認 Client(0) 已經有 |
| 設計 nit 2、純淨 S2：送出時用名字查群組，查不到就靜音 | 見下段 |
| 設計 nit 3：測試輔助沒有 `PickupRecord` | `WorldTestSupport.hpp`、`WorldTests.cpp`、`InventoryTests.cpp` 補上。`CorePvpScript` 不改：它的輸出拿來做改前改後的 A/B 比對，而且它不撿東西 |
| 設計 nit 4：少了係數 < 0 | 加「a group below 0」 |
| 設計 nit 5：rollback 設定不同，沒寫理由 | 宣告第 11 節補上理由 |
| 純淨 S6：事件聲沒檢查範圍；版本號是裸數字 | 加檢查：clip 不可空、gain 在 [0, 4]、sync 不可負。版本號改成具名常數 |
| 純淨 S8：只驗 nailer 的事件聲 | catalog 測試改成兩把武器都驗；解參考前先 REQUIRE（N6） |
| 純淨 N1：`CueNames` 與 `SoundCueCount` 手動同步 | 改用 `std::to_array` 加 `static_assert` |
| 設計 nit 6、純淨 S3、S4、S7、N2～N5、N7、N8，以及 S1 裡的 `shotsHeard`／`steps` 合併 | 這張卡不處理，理由見下 |

**群組名的處置（設計 nit 2，主會話提醒的判準）**：群組名來自作者可以改的資料（`sfx.json` 的 cue、`viewmodel.event_sounds.json`），所以名字不存在是資料錯誤，讀檔時就回報：`ParseSoundSettings`、`ParseEventSound` 回傳錯誤，`LoadPresentation` 照原本的路徑報出。讀檔時把名字換成 index（`FindGroup`），送出時只用 index，不再用名字查，所以送出時沒有「查不到」這條路。index 是讀檔的程式給的，超出範圍就是程式錯誤，用 `GYO_ASSERT`（AGENTS §1.9）。原本「不存在的群組會靜音」的測試和突變 `pvp-sound-group-unknown-full` 一起拿掉。

**不處理的理由**：

- S3（跨命的紀錄放在 `PlayerCombat`）、S4（加一個複製 component 要改十幾處）、N5（槍聲用 enum 區分自己與別人）、`shotsHeard`／`steps` 合併：都是既有的結構，這張卡只是照先例加欄位。要改的話是另一條線。
- S7（武器聲有兩套掛法）：這是 Q3 A 的決定，拔收槍先放全域 cue。
- 設計 nit 6（換槍目標槽是空的，只會播收槍）：很少發生。
- N2～N4、N7、N8：都是小事，沒有改動行為；N8 改 seed 會讓已提交的 WAV 全部變掉。

處置之後的突變：sound-fill 的 23 個，加上 find 在這次改動範圍內的既有 8 個（`pvp-cooldown-ignored`、`pvp-remote-steps-silent`、`pvp-sound-no-range`、`pvp-sound-no-occlusion`、`pvp-crouch-steps-sound`、`pvp-remote-crouch-sounds`、`pvp-hit-sound-centred`、`pvp-hit-sound-silent`），結果 30/31 killed。

- 沒 killed 的是 `pvp-sound-holster-each-observation`（wrong_failure）。真正失敗的是 `.none()` 那一行，它的輸出裡沒有 expect 的字。
- 處理：那一行加上 `[sound-holster-once]`，expect 改成這個 tag。只重跑它，killed。合計 31/31。
- 證據：`mutations-review-fix.txt`。

改了 watch 之後拿掉的突變：

- `pvp-sound-draw-on-respawn`、`pvp-sound-death-first-heard`、`pvp-sound-death-twice`：這三條規則現在都落在 `RecordWatch` 上，由 `pvp-sound-record-smaller`、`-record-first-heard`、`-record-unchanged` 守。
- `pvp-sound-change-first-heard`：改成 `pvp-sound-change-before-held`。
- `pvp-sound-draw-on-pickup`：拿掉，理由見宣告第 11 節。
- `pvp-sound-group-unknown-full`：送出時已經沒有用名字查群組這條路。

本機 `ctest -R object_fps_pvp -L cpu -j6`：10/10（logic 103 案、world 143 案）。

## 跟上 gyo2（#410）與 L1

- `b2376a114`：fetch＋一般 merge `origin/gyo2`（含 #410，`51a04c14`）。衝突只有 `tests/object_fps_pvp/CMakeLists.txt` 的 world 測試清單（`HoldingTests.cpp` 與 `DryFireTests.cpp` 兩個都留）；`PvpWorld.cpp`、`ClientWorld.cpp`、catalog、mutations 都自動合併。合併後所有突變的 `find` 仍然只出現一次。
- 相關突變：這張卡的 31 個，加上 #410 新增或改過的 21 個，52/52 killed（`mutations-after-merge-410.txt`）。本機 ctest 10/10。
- L1：`568b229ca` 三平台成功（run 47268761861）。`b2376a114`（run 47278677173）：macOS、Windows 成功；Linux 的測試全過（285、8、15、252），但警告檢查擋下一個 GCC 的 `-Wmissing-field-initializers`（`ClientWorld.cpp:1325`，`PlayerSoundState` 的指定初始化沒寫 `.held`）。macOS 的 clang 不報這個警告。改成先預設建構、再逐欄指定，然後重新 dispatch L1。
- `c0a9f7654`（run 47285465048）第 1 次：macOS、Windows 成功；Linux 的 `object_fps_pvp.client` 有一案失敗，`[tp-client-lowered]` 的 `worst` 0.00106592 超過 `kSame` 0.001。只重跑失敗的 job（第 2 次）三平台成功，但重跑變綠不算驗證（AGENTS §2.5）。
- 主會話要求在 Linux 比較 gyo2 與本線：`docker --context gyo-linux`（不 bind mount、不碰實機），A＝gyo2 `51a04c14`，B＝本線 `c0a9f7654`，各 20 輪交錯，每輪照 CI 的負載跑 `ctest -R object_fps_pvp.client -j4`，再單跑這一案讀 `worst`／`lag`。兩邊都 0/20 失敗、`lag` 都是 3、`worst` 最大都是 0.39 mm；CI 的 1.07 mm 兩邊都沒重現。同一個 build 每次的 `worst` 都不同，所以這一案和幀的時機有關、不是決定性的。本線在 client 只讀 `HeldView`、`PickupRecord` 並複製 `PickupRecord`，沒有動到幀、時間或姿勢。主會話給的兩種情況（只有本線會出／gyo2 也會出）都對不上，所以沒改測試、沒改 `kSame`，停下回報（原始數據 `linux-ab-client-tp-lowered.txt`）。之後 gyo2 的 #430 把這一案改成和 Match 每一步的實際狀態比對，下面這次跟上 gyo2 時帶進來。

## 跟上 gyo2（#404、#425、#417、#430）

- `c46475c1e`：fetch＋一般 merge `origin/gyo2`（`78d5eb7b0`）。衝突三處：
  - `PvpWorld.cpp`：#404 把入座抽成 `SpawnSeated`（交還隨身物入座也走這裡），本線在原處的 `spawn.New` 加了 `PickupRecord{}`。兩邊決定不衝突：用 `SpawnSeated` 的形狀，把 `PickupRecord{}` 移進 `SpawnSeated` 的 `spawn.New`，交還入座的玩家也有這筆記錄。
  - `tests/object_fps_pvp/CMakeLists.txt`：#404 的 `HandInTests.cpp` 與本線的 `DryFireTests.cpp` 兩個都留。
  - `mutations.json`：兩邊都在尾端新增突變（本線的音效補齊、#425 的移動拆分），兩邊都留；合併後 699 個 id 不重複，所有 `find` 都只出現一次。
- 本機 ctest `object_fps_pvp` 19/19。
- 相關突變：上次的 52 個，加上 gyo2 自 `51a04c14` 之後新增或改過、`find` 落在本線改過的檔案裡的 66 個（#404 的 sv-／ks-、#425 的移動），118/118 killed（`mutations-after-merge-404.txt`）。
- L1：`c46475c1e` 三平台成功（run 47332586555，第 1 次就成功，沒有重跑）。

## 和宣告不同的地方

見宣告第 11 節。
