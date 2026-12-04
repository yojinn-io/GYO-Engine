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

## 和宣告不同的地方

見宣告第 11 節。
