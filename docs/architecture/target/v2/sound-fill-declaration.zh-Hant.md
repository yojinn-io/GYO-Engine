<!-- batch: old-architecture-target-v2 -->
# 事前宣告：音效補齊——P1 的四個佔位音效、音量分組在遊戲層（`v8-arch-gyo2-sound-fill`）

任務卡（音效補齊）2026-12-04。作者 Opus 5.5／high。一條功能線、一個 PR（基底 `gyo2`）。這份只是宣告；**使用者在主會話核准之前不寫實作程式**。

依據：HANDOFF `v8-research-asset-inventory-q1-q5`（使用者 12-03 原話「Q1 選 A，其他照建議」）；#424 研究 `asset-inventory-research.zh-Hant.md` 第 2.1、3、5.2、7、10 節；批次表〈遊戲流程規格帶出的功能〉的「音效補齊」；gyo2 `8c6c72c9f`（分支點）。程式行號都以這個 commit 為準。

---

## 現況

（本節是這條線的持續記錄；每步開始、里程碑、停下時更新。）

| 步 | 狀態 | 備註 |
|---|---|---|
| 宣告 | Q1～Q4 已答（第 10 節，都是 A）；動工前已核准（第 10.2 節） | draft PR #427 |
| 第 1 步 | 完成：五個 WAV、`wav16.py`、catalog、SOURCES；門的 WAV sha256 不變，重跑兩次逐位元相同 | `6903f20ff` |
| 第 2～4 步 | 完成 | `568b229ca` |
| 第 5 步 | 相關突變、設計審查、純淨 Code Review 完成，處置見第 11 節（`e6ae27b39`）；L1 見 dev_log | 證據在主 checkout `build/evidence/v8-arch-gyo2-sound-fill/` |
| 合併 gyo2 | #410 已跟上（`b2376a114`），相關突變 52/52；#404、#425、#417、#430 已跟上（`c46475c1e`，入座的 `PickupRecord{}` 移進 `SpawnSeated`），相關突變 118/118，L1 三平台成功（run 47332586555） | 主會話 12-04 指示 |

---

## 0. 前提與結論先講

### 0.1 遊戲的例子

小林在訓練圖按 `2` 從射釘槍換 AK：先聽到收槍的「沙沙＋喀」，AK 拿出來時聽到拉起的「唰＋喀嚓」。他把彈匣打空、再按左鍵：聽到一聲乾的「喀」（現在什麼都沒發生）。他走到地上的彈藥前按 E：聽到「撿起」的短聲。旁邊的對手被打死：聽到倒地聲，越遠越小。這五個聲音都是卡片程序合成的佔位，使用者之後交正式檔，只要換 WAV（同名覆蓋）或改 `sfx.json` 指的 asset id。

### 0.2 已定的前提（這份宣告不推翻）

| 前提 | 誰定的 | 掛在它上面的決定 |
|---|---|---|
| Q1 A：P1 的 S5 拔收槍、S6 空扣、S15 玩家死亡、S19 撿起，由卡片照 `door_sounds.py` 程序合成佔位（固定 seed），使用者之後換檔 | 使用者 12-03（`v8-research-asset-inventory-q1-q5`） | 第 4 節的腳本、WAV、catalog |
| Q3 A：音量分組放遊戲層，每個 cue 帶群組名、送出前乘係數，不改 Engine | 同上 | 第 3 節的資料格式、單一送出口 |
| Q2 A 圖示維持文字、Q4 C 地圖材質晚點、Q5 A 背景音樂用 WAV 整段 loop | 同上 | 本批都不做 |
| P2 的 S21～S25（商人、交易、UI、倉庫）跟安全屋那一期 | 同上 | 本批不做 |
| 開槍聲掛在武器上由 #397 第 4.8 節做 | #397 宣告（draft，未合併） | 本批不碰開槍聲；第 6.4 節的協調 |
| Engine 只提供機制（AGENTS §1.1）；ECS 相關以 Bevy 為主參考（批次表〈每批的設計審查〉第 5 項） | AGENTS、使用者 11-23 | 第 1 節的對照 |
| 下載任何音效素材前先問使用者；本卡只用程序合成 | 主會話的卡片指示 | 第 4 節 |

### 0.3 結論

- **Engine 不改**。混音器現有的 `Submitter::Play`／`SetGain`／`Stop`（`engine/modules/audio/include/engine/audio/Mixer.hpp:35-54`）已夠用。
- **五個 cue、五個 WAV**：`weapon_holster`、`weapon_draw`（S5 拆成兩個）、`dry_fire`（S6）、`player_death`（S15）、`item_pickup`（S19）。
- **S5、S15 不用新的遊戲資料**：拔收槍與死亡在現有的複製 component 上已經有「記錄式」的 tick（`ActiveItem::since`／`readyTick`、`PlayerCombat::lifeTick`），Client 的表現層照這些 tick 判斷就夠。
- **S6、S19 要在規則的源頭記一筆**（本卡推薦，Q1、Q2）：
  - **空扣**：現在「彈匣空了還扣扳機」**完全沒有行為**（`UseWeapons` 只在 `rounds > 0` 時開槍，其餘什麼都不寫，`games/object_fps_pvp/src/world/PvpWorld.cpp:628-631`）。這一批在 `UseWeapons` 加：按下扳機、彈匣空、可以開槍的時刻 → 寫 `PlayerCombat::lastDryTick`。
  - **撿起**：撿起只在權威端發生（`PickUpItems`，`games/object_fps_pvp/src/world/GroundItems.cpp:122-157`），它讀的 `Interacted` 是權威的決策 Message，**Client 收不到**（`Interaction.cpp:72` 只登記成 authority 的 Message，沒有 net 的複製）。這一批讓 `PickUpItems` 在撿起的玩家身上寫 `PickupRecord{tick}`（照 `ShotRecord` 的先例）。
- **音量分組**：`sfx.json` 升 version 6，加 `groups`（群組名 → 係數），每個 cue 帶 `group`；武器的 `viewmodel.event_sounds.json` 也帶 `group`（升 version 2）。遊戲裡所有送進混音器的聲音都走同一個送出口，在那裡乘係數。
- **合成腳本**放 `games/object_fps_pvp/sounds-src/`（門的先例），**生成的 WAV 進 repo**（門的先例：`door_open.wav`、`door_close.wav` 都在 git 裡，`assets/object_fps_pvp/LICENSES/SOURCES.zh-Hant.md:8` 記來源）。

---

## 1. 成熟方案的對照（AGENTS §2.1）

參考源碼都在 `~/Code/GitHome`，只讀。

### 1.1 音效怎麼掛到遊戲事件上

| 家 | 怎麼掛 | 出處 |
|---|---|---|
| **Bevy**（主參考） | 規則發出 event，聲音的 System／observer 收到後 spawn 一個 `AudioPlayer`：breakout 在碰撞時 `commands.trigger(BallCollided)`，`play_collision_sound` 這個 observer 只負責播聲音。規則和聲音是兩個 System，規則不知道聲音 | `bevy/examples/showcase/breakout.rs:70`（`add_observer`）、`:349-350`（`trigger`）、`:384-390`（observer spawn `AudioPlayer`）；`bevy/examples/audio/play_sound_effect.rs:45-55`（按鍵的 `just_pressed` → spawn） |
| **bevy_replicon**（Bevy 生態的網路） | 伺服器的 event 要另外登記成 server event 才送得到 Client，並進 protocol hash | `bevy_replicon/src/shared/message/server_event.rs:28`（`add_server_event`）；`bevy_replicon/src/shared/protocol.rs:107-109`（hash） |
| **Godot** | 每個發聲的東西是一個 `AudioStreamPlayer` 節點，遊戲腳本在 signal 裡呼叫 `play()`；節點自己帶 `bus` 名字 | `godot/scene/audio/audio_stream_player.h:96-97`（`set_bus`／`get_bus`） |
| **DOOM 3／Source**（#424 已讀） | 聲音的鍵掛在「誰發出」的定義上（`snd_*`、腳本音名），規則的程式碼在事件點呼叫 | #424 第 4.1 節：`doom3-files/neo/game/Actor.cpp:685-688`、`source-sdk-2013-files/src/game/server/hl2/npc_headcrab.cpp:2409-2417` |

**GYO 怎麼做**：和 Bevy 同一個切法——**規則只記「發生了什麼」，聲音由表現層的 System 看到之後播**。GYO 現有的聲音已是這個形（`ClientWorld.cpp:1238-1331` 的 `PlaySounds` 看 `PlayerCombat::lastShotTick`、`ShotRecord::tick`、`HitRecord` 的變化）。

**和 Bevy 不同的一處**：Bevy 用 event（在同一個 App 裡），GYO 用**複製 component 上的記錄 tick**，不用網路 event。理由：

1. GYO 的權威決策 Message（`Interacted`）不送到 Client（上面第 0.3 節）；要送就得像 replicon 一樣另外登記成網路 event，等於給「撿起」單獨開一條新的訊息路。
2. 現有先例是記錄式：`lastShotTick`（`world/Components.hpp:72`）、`ShotRecord`（`:87-95`）、門的 `DoorState`。照先例，Client 的聲音只有一種讀法（看 tick 變大）。
3. 記錄式的值會跟著 rollback 預測（自己的空扣由 Client 預測，按下就響，和開槍聲一樣），晚加入的 Client 拿到的是狀態、不會補播舊事件（第一次看到時只記基準，`ClientWorld.cpp:1284-1288` 的先例）。

衝突點與膠水：沒有和 Bevy 的機制衝突（Engine 沒有提供 event 的網路複製，這一批也不加）；膠水只有每個 cue 的「上次聽到的 tick」，和現有的 `shotsHeard` 同形。

### 1.2 音量分組（bus／group）放在哪一層

| 家 | 放哪 | 調整時正在播的聲音 | 出處 |
|---|---|---|---|
| **Bevy**（主參考） | **沒有 bus**；只有一個 `GlobalVolume` Resource，在建立 sink 時乘上去 | 不受影響（文件明寫） | `bevy/crates/bevy_audio/src/volume.rs:5-12`；`bevy/crates/bevy_audio/src/audio_output.rs:193`、`:263`（`settings.volume * global_volume.volume`） |
| **Godot** | 引擎的 `AudioServer` 有 bus；播放節點帶 bus 名字；**名字找不到時默默退回 `Master`** | 跟著改 | `godot/servers/audio/audio_server.cpp:822-829`（`set_bus_volume_db`）；`godot/scene/audio/audio_stream_player_internal.cpp:335-343`（退回 `Master`） |
| **Kira** | 音訊庫的 mixer：sub track，聲音從 track 播 | 跟著改（`set_volume` 帶 tween） | `kira/crates/kira/src/manager.rs:109-125`（`play`、`add_sub_track`）；`kira/crates/kira/src/track/sub/handle.rs:44-58`、`:88` |
| **SoLoud** | 音訊庫：`Bus`（聲音經 bus 播）與 voice group（一組 handle） | 跟著改 | `soloud/include/soloud_bus.h:52-60`；`soloud/include/soloud.h:341`（global volume）、`:410-419`（voice group） |
| **miniaudio** | 音訊庫的 node graph：`ma_sound_group`，文件的例子就是「sfx、voice、music 各一組」 | 跟著改 | `miniaudio/miniaudio.h:415-421`（說明）、`:11490`（`ma_sound_group_init`）、`:11496`（`ma_sound_group_set_volume`） |

**GYO 怎麼做**（使用者 Q3 A）：放在遊戲層，送出時乘係數。**最接近 Bevy**：Bevy 的 Engine 也不做 bus，`GlobalVolume` 在送出（建 sink）時乘、之後不追。Godot、Kira、SoLoud、miniaudio 都把 bus 放在混音器那層。

**和它們不同的地方與理由**：

1. **不放在混音器**：使用者 Q3 A。代價：已在播的聲音不會跟著係數變（要改得 `SetGain`）、沒有 ducking 與濾波；要這些時回到 Q3 B（Engine 加 bus，觸發 audio Replacement Criteria 2，`audio.zh-Hant.md:185`）。P1 的聲音都短於 1 秒、沒有 loop，送出時乘就夠。
2. **群組名找不到＝讀檔失敗**，不像 Godot 默默退回 `Master`。理由：群組名寫在產品自己的固定資料裡，打錯字應該在讀檔時就失敗（`ParseSoundSettings` 對其他欄位也是這麼嚴：`games/object_fps_pvp/src/present/SoundCues.cpp:39-73`），而不是播出一個音量不對的聲音、沒人發現。
3. **群組是平的**（沒有父子），不像 Kira／miniaudio 可以巢狀。理由：要的是「主音量／音效／音樂」三條滑桿那一層；主音量已經有 Engine 的 `Mixer::SetMasterGain`（`Mixer.hpp:215`），遊戲層只需要一層。

---

## 2. 每個音效對應的遊戲事件

「誰寫」＝改變狀態的 System 在哪裡跑；「誰播」一律是 Client 的 Frame World 的 `PlaySounds`（連線時看 Sim World 的畫面，單人時看 Local World 的畫面，兩種都走同一條路）。

| # | cue | 遊戲事件 | 判斷用的狀態（記錄式的 tick） | 誰寫 | 自己 | 別人 |
|---|---|---|---|---|---|---|
| S5 | `weapon_holster` | 開始換槍，手上原本有武器 | `ActiveItem::since` 變大、`target ≠ 0`，且前一個看到的 `slot ≠ 0` | `SwitchWeapons`（兩端：Client 預測自己、Match／Local 權威；`PvpWorld.cpp:544-574`）；`ActiveItem` 複製給所有人（`:1533`） | 置中 | 空間化 |
| S5 | `weapon_draw` | 新的武器開始拿出來 | `ActiveItem::readyTick` 變大且不為 0（只有 `SwitchWeapons` 的換槍會寫它，`:566`；重生寫 0、空手撿槍不動它，所以不會誤播） | 同上 | 置中 | 空間化 |
| S6 | `dry_fire` | 彈匣空時按下扳機（**新行為**，第 2.1 節） | `PlayerCombat::lastDryTick` 變大（**新欄位**） | `UseWeapons`（兩端：Client 預測自己、Match／Local 權威） | 置中 | 空間化 |
| S15 | `player_death` | 玩家死亡 | `PlayerCombat::life == Dead` 且 `lifeTick` 比上次看到的死亡 tick 大 | `JudgeShots`（Match／Local）、`MovePlayers` 的摔死與掉出（兩端，`PvpWorld.cpp:501-527`）；`PlayerCombat` 複製給所有人 | 置中 | 空間化 |
| S19 | `item_pickup` | 玩家撿起地上的東西（整件拿走、或併進已有的堆疊） | `PickupRecord::tick` 變大（**新 component**，第 2.2 節） | `PickUpItems`（只在權威：Match／Local；Client 不跑、不預測） | 置中 | 空間化 |

共同規則（照現有的先例）：

- **第一次看到一個玩家時只記基準、不播**（加入、場景切換、重新看見；`ClientWorld.cpp:1284-1288`）。
- 自己的用置中增益；別人的照 `HeardGains`（距離衰減、`maximum_distance` 以外不播、地圖擋住時降低，`SoundCues.hpp:59-68`），位置用身體中心（同 `spatial`，`ClientWorld.cpp:1273-1275`）。
- 判斷寫成 `present/` 的純函式或小的 tracker（同 `FootstepTracker`、`HitTakenSounds` 的形），`PlaySounds` 只接線；這樣判斷能從外面測（第 5 節）。

### 2.1 空扣的行為（S6 的前提）

現況：`UseWeapons` 在 `trigger && rounds > 0 && now >= nextShotTick` 時開槍（`PvpWorld.cpp:628-631`），彈匣空時什麼都不寫。**遊戲裡沒有「空扣」這個行為**，所以這一批要加（Q1 推薦 A）。

規則（推薦 A 的寫法）：

- 條件＝能開槍的其他條件都成立（活著、手上的武器就緒、沒在換彈、這一步沒開始換彈、冷卻到了），而且**這一步按下**扳機（`Pressed(kPressFire)`），而且彈匣是 0。
- 全自動武器**按住不重複**：只有按下那一步算一次（不然 60 Hz 每步都「喀」）。這一點是本卡的判斷，參考源碼裡沒有讀到可對照的（Source 的武器程式不在本機，#424 第 4 節）。
- 寫 `combat.lastDryTick = now`；不動 `shots`、`lastShotTick`、`nextShotTick`、彈匣，不寫 `ShotRecord`。
- 重生（`RespawnPlayers`，`PvpWorld.cpp:821-828`）像 `lastShotTick` 一樣保留 `lastDryTick`（不然 Client 會把重生後的值當成新的空扣）。
- 沒有彈匣的武器（以後的拳頭）不會空扣。
- 不自動換彈（現況就不會；要不要「空扣後自動換彈」是遊戲手感的另一件事，不在這一批）。

### 2.2 撿起的記錄（S19 的前提）

- 新 component `PickupRecord{std::uint64_t tick}`，放在玩家實體上（和 `ShotRecord` 同處；入座時一起加）。
- `PickUpItems` 在一次撿起**有東西移動**時寫 `tick = now`：整件進格子（`plan.slot != 0`）、或有任何數量併進已有的堆疊（`merged > 0`）。被拒絕（`plan.refused`）不寫。
- 只有權威寫、不預測：登記成 authority 的 component，`RollbackChoice::NoRollback`（同 `Item`、`ItemIn`、`OnGround`，`PvpWorld.cpp:1485-1492`），排在既有的決策資料**之後**登記，既有的 digest 位置不動（`OnGround` 的先例，`:1490-1491` 的註解）。
- 複製給所有人（`net.Replicate<PickupRecord>`，不是 private）：別人也聽得到你撿東西（Q2 推薦 A）。
- 自己聽到的時間＝東西進背包的時間（權威判、經網路回來），和畫面上背包變化一致。

---

## 3. 資料格式

### 3.1 `assets/object_fps_pvp/audio/sfx.json`：version 5 → 6

```json
{
  "version": 6,
  "groups": { "effects": 1.0 },
  "cues": {
    "local_shot": { "clip": "object_fps_pvp.audio.gun_shoot", "volume": 0.8, "group": "effects" },
    "...": "（既有的八個 cue 都加 \"group\": \"effects\"）",
    "weapon_holster": { "clip": "object_fps_pvp.audio.weapon_holster", "volume": 0.6, "maximum_distance": 15.0, "group": "effects" },
    "weapon_draw":    { "clip": "object_fps_pvp.audio.weapon_draw",    "volume": 0.7, "maximum_distance": 15.0, "group": "effects" },
    "dry_fire":       { "clip": "object_fps_pvp.audio.dry_fire",       "volume": 0.7, "maximum_distance": 10.0, "group": "effects" },
    "player_death":   { "clip": "object_fps_pvp.audio.player_death",   "volume": 1.0, "maximum_distance": 40.0, "group": "effects" },
    "item_pickup":    { "clip": "object_fps_pvp.audio.item_pickup",    "volume": 0.7, "maximum_distance": 10.0, "group": "effects" }
  },
  "spatial": { "...": "不變" },
  "footsteps": { "...": "不變" }
}
```

- `groups`：群組名 → 係數，係數在 [0, 1]。**只列有人用的群組**：P1 只有 `effects`；音樂（Q5）、UI（S24）的聲音進來時加 `music`、`ui`，只改資料。
- 每個 cue 的 `group` **必填**、必須是 `groups` 裡的名字；不然讀檔失敗（第 1.2 節第 2 點）。
- 音量數字是佔位的起點，使用者聽過再調（只改資料）。
- 送出的增益＝cue 的 `volume`（或空間化後的左右增益）× 群組係數。
- `SoundCue` enum 從 8 個加到 13 個（`SoundCues.hpp:18-19`），`CueNames` 同步（`SoundCues.cpp:18-19`）。

### 3.2 `weapons/*/viewmodel/viewmodel.event_sounds.json`：version 1 → 2

每個事件加 `group`（換彈聲也是聲音，同樣乘群組係數）。群組表只有一份，在 `sfx.json`；事件的 `group` 照那一份查，找不到＝讀檔失敗。

```json
"magazine_in": { "sound_asset_id": "object_fps_pvp.audio.gun_reload", "sync_seconds": 0.33, "gain": 0.8, "group": "effects" }
```

兩把武器（`nailer_v2`、`patchwood_ak`）都改。換彈聲現在直接呼叫 `Submitter::Play`（`ClientWorld.cpp:1062-1071`）；這一批改成走同一個送出口（下面 3.4）。

### 3.3 `asset_catalog.json`

- 加五列，照門的寫法（`asset_catalog.json:81-82`）：`object_fps_pvp.audio.{weapon_holster,weapon_draw,dry_fire,player_death,item_pickup}`，type `sound`，path `audio/<名字>.wav`。
- catalog 的 `version` 仍是 1（加列不改格式）。

### 3.4 單一送出口

遊戲裡送進混音器的聲音（cue、動畫事件）都經一個函式：取 clip、乘群組係數、`Submitter::Play`。`PlaySounds` 的 `play` lambda（`ClientWorld.cpp:1249-1256`）與換彈聲那一段改成呼叫它。設計審查第 1 項（機制不分散）看的就是這個。

### 3.5 版本、digest、wire 有沒有變

| 項 | 變不變 | 說明 |
|---|---|---|
| `sfx.json` version | 5 → 6 | 加 `groups` 與每個 cue 的 `group` |
| `viewmodel.event_sounds.json` version | 1 → 2 | 加 `group` |
| `asset_catalog.json` version | 不變（1） | 只加列 |
| Match 與 Client 的內容比對（content digest） | **不變** | 聲音只在 Client 的表現層；`world/ContentHash.cpp` 不讀 `audio/`（實作時再用 `git grep` 確認一次） |
| `PlayerCombat` 的 Codec | 3 → 4 | 多 `lastDryTick`（Q1 A 時） |
| 新的複製 component `PickupRecord` | 新增 | Q2 A 時；Codec 1 |
| 權威 hash（決策資料） | 變 | `PlayerCombat` 多一欄；`PickupRecord` 是新的決策資料，排在既有之後 |
| net protocol hash | 變 | 兩端同一份程式，舊版的 Client 連不上新版的 Match（正常的 protocol 檢查擋下）；沒有釘死 hash 值的測試（`git grep` 查過 `tests/object_fps_pvp`） |
| `ClientSettings`（本機設定檔） | 不變 | Q4 A 時 |

---

## 4. 合成腳本與生成的 WAV

- **腳本**：`games/object_fps_pvp/sounds-src/placeholder_sounds.py`，固定 seed（`random.Random(20261204)`），一次產出五個 WAV 到 `assets/object_fps_pvp/audio/`。和門一樣：48 kHz、立體聲、16 bit PCM（`WavLoader` 只收這種，#424 第 1.5 節），峰值正規化到 0.8。
- **寫檔的共用部分**：門的 `write()`（`door_sounds.py:16-23`）抽到同目錄的 `wav16.py`，兩支腳本都 import 它。驗證：抽出前後重跑 `door_sounds.py`，`door_open.wav`、`door_close.wav` 的 sha256 不變。
- **生成的 WAV 進 repo**：照門的先例（兩個門的 WAV 由 `c6e31d6a7` 提交、在 git 裡）。Client 從 asset store 讀檔，建置不跑 Python；repo 裡只多腳本與 bake 出來的 WAV。
- **來源紀錄**：`assets/object_fps_pvp/LICENSES/SOURCES.zh-Hant.md` 加一列（同門那一列的寫法：程式合成、腳本路徑、固定 seed、批次代號）。
- **不下載任何素材**。佔位聲音的配方（實作時可微調，長度都在 1 秒內）：

| cue | 配方 | 長度（約） |
|---|---|---|
| `weapon_holster` | 帶通的雜訊（布料）淡出＋結尾一個短的金屬 tick | 0.25 s |
| `weapon_draw` | 頻帶往上滑的雜訊（滑出）＋結尾的 latch「喀嚓」（兩個 tick） | 0.3 s |
| `dry_fire` | 一個高頻、快速衰減的 click（約 2.5 kHz 的 tone＋雜訊脈衝） | 0.06 s |
| `player_death` | 從 220 Hz 降到 70 Hz 的低音衰減＋倒地的雜訊 thud | 0.8 s |
| `item_pickup` | 兩下短的雜訊 rustle | 0.2 s |

- **決定性**：同一台機器重跑兩次，五個 WAV 逐位元相同（門腳本的約定）。`math.sin` 在不同平台的最後一位可能不同，所以**不在 CI 重跑腳本比位元組**；WAV 以 repo 裡的那份為準。

---

## 5. 判定（Test）、突變、步驟、停止條件

### 5.1 新的測試（外部可驗；L1 三平台）

**logic（`gyo_object_fps_pvp_logic_tests`，`tests/object_fps_pvp/SoundCuesTests.cpp`）**

1. 產品的 `sfx.json` v6 讀得進來：13 個 cue 各有 clip 與 group；新的五個指到新的 asset id；`effects` 係數 1。
2. 拒絕：version 5；`groups` 缺；cue 缺 `group`；`group` 不在 `groups`；係數超出 [0, 1]。
3. 送出的增益＝`volume` × 群組係數（置中與空間化都測；係數 0.5 時左右都減半）。
4. event_sounds v2：讀得到 `group`；名字不在 `groups`＝失敗；version 1＝失敗。
5. 拔收槍的判斷：換槍開始（手上有武器）→ 收；`readyTick` 變大 → 拔；重生（slot 變、`readyTick` 0）→ 不播；空手撿槍（slot 變、`readyTick` 不變）→ 不播；第一次看到 → 不播；拔到一半又換（新的 `since`）→ 再收一次。
6. 死亡的判斷：活→死播一次；同一次死亡看兩次只播一次；第一次看到時已經死了 → 不播；重生 → 不播。
7. 記錄 tick 的判斷（空扣、撿起共用）：變大播一次；不變不播；第一次看到不播。

**world（`gyo_object_fps_pvp_world_tests`）**

8. 空扣（Q1 A）：彈匣 0、就緒、按下 → `lastDryTick == now`，`shots`、`lastShotTick`、`ShotRecord` 不變；全自動按住的下一步不再寫；彈匣有子彈 → 開槍、`lastDryTick` 不變；換彈中、換槍中、死了、冷卻沒到 → 不寫；重生保留 `lastDryTick`；Client 的預測與 Match 一致（用既有的 `PlayedMatch` 比法，`SwitchTests.cpp` 的寫法）。
9. 撿起（Q2 A）：整件撿起、全部併進、部分併進（地上留一些）都寫 `PickupRecord::tick`；被拒絕（沒格子、沒空間）不寫；Local World 也寫；另一個 Client 收到同一個 tick。

**asset**

10. catalog 的五列都存在，每個 WAV 由 Engine 的 `WavLoader` 載入成功（48 kHz、PCM16）。放既有的資產測試裡；放哪一支實作時照現有的「catalog 裡每個 sound 都載得進來」的檢查定，沒有就加在 `tests/object_fps_pvp/`。

**改判定的檢證**：既有的 `SoundCuesTests.cpp:52-65` 寫死了 `"version": 5`（拒絕 version 4 的那一案也用它）。改成 6 之後，守的性質不變（拒絕上一版），沒有放鬆；在 PR 說明寫明。

### 5.2 相關突變（D184）

新增到 `games/object_fps_pvp/docs/mutations.json`，每批只跑相關的：

- 群組：不乘係數；乘了兩次；找不到群組時退回 1（不失敗）；`group` 改成可省略。
- 送出口：換彈聲繞過送出口（不乘係數）。
- 拔收槍：重生也播拔槍；空手撿槍也播；收槍不看「手上原本有武器」。
- 死亡：同一次死亡播兩次；第一次看到也播。
- 記錄 tick：第一次看到也播；tick 不變也播。
- 空扣：全自動按住每步都寫；彈匣有子彈也寫；換彈中也寫；冷卻沒到也寫；重生把 `lastDryTick` 清 0；空扣也減彈匣或算 `shots`。
- 撿起：被拒絕也寫；部分併進不寫。
- 既有的 SoundCues 突變（`pvp-sound-no-range`、`pvp-sound-no-occlusion` 等）的 `find` 若因改寫而對不上，照 D184 只重跑受影響的。

### 5.3 步驟

```
v8-arch-gyo2-sound-fill（一個 PR，開向 gyo2；動工前核准後才動工）
├─ 第 1 步｜Opus/medium｜下段｜合成腳本、wav16.py、五個 WAV、catalog、SOURCES；門的 WAV sha256 不變
├─ 第 2 步｜Opus/high  ｜上段｜sfx.json v6、event_sounds v2、群組係數、單一送出口；測試 1～4、10
├─ 第 3 步｜Opus/high  ｜上段｜UseWeapons 的空扣與 lastDryTick（Codec 4）、PickupRecord（權威、複製）；測試 8、9
├─ 第 4 步｜Opus/high  ｜下段｜present 的判斷（拔收槍、死亡、記錄 tick）、PlaySounds 接線；測試 5～7
└─ 第 5 步｜Opus/medium｜下段｜相關突變、設計審查、純淨 Code Review、dev_log；使用者在訓練圖聽一次（不是關卡）
```

| 步 | 上段／下段（根據） | 實作者 | 審查者 | 檢驗者 |
|---|---|---|---|---|
| 1 | 下段（產生資料檔，不動程式與格式） | Opus／medium | 併入第 5 步 | Opus／medium |
| 2 | **上段**：資料格式（`sfx.json`、`event_sounds` 升版） | Opus／high | Opus／high | Opus／high |
| 3 | **上段**：wire（`PlayerCombat` Codec、新的複製 component）、權威 hash、核心 System（`UseWeapons`、`PickUpItems`、`RespawnPlayers`） | Opus／high | Opus／high | Opus／high |
| 4 | 下段（Client 的表現，不寫決策資料、不動 wire） | Opus／high（多個 Client 檔） | Opus／high | Opus／high |
| 5 | 下段（執行與紀錄）；檢驗上段的成果，不用小模型 | Opus／medium | — | Opus／medium |

- **審查**：設計審查 Opus／high（唯讀，看第 1 節的對照與單一送出口）；純淨 Code Review Fable／high（只給 git 範圍；Fable 不能用時用 Opus，報告寫明）。報告放主 checkout 的 `build/evidence/v8-arch-gyo2-sound-fill/`。
- **先後**：第 1 步不依賴別的；第 2 步要第 1 步的 asset id；第 3 步不依賴第 1、2 步；第 4 步要第 2、3 步。開工前先 fetch＋merge `gyo2`。
- **時間**：第 1 步約 2 小時；第 2 步約 3 小時；第 3 步約 4 小時；第 4 步約 4 小時；第 5 步約 3 小時（純淨 Code Review 另計）。超過估計 1.5 倍就停下回報。

### 5.4 停止條件（停下、回報主會話）

1. 任何一步發現要改 Engine（audio、net、authority、rollback 的 Module）。
2. `PickupRecord` 或 `lastDryTick` 被權威的開機檢查（例：AU-E6）擋下，而且不是照既有先例（`PickUpItems` 的 `SkipDuringResimulation`、`OnGround` 的登記）就能過。
3. 抽出 `wav16.py` 後門的 WAV sha256 變了；或同一台機器重跑腳本兩次，WAV 不是逐位元相同。
4. #397 先合併，而它的「開槍聲由武器帶」的資料形狀和第 3 節的 `group` 接不上（例：開槍聲的資料不經 `sfx.json` 也不經 `event_sounds`）。
5. 既有的測試要改判定才會過（除了 5.1 寫明的 version 那一案）。
6. 時間超過估計 1.5 倍。

---

## 6. 範圍與不碰

### 6.1 範圍

- `games/object_fps_pvp/sounds-src/`（新腳本、`wav16.py`、`door_sounds.py` 改 import）。
- `assets/object_fps_pvp/audio/`（五個新 WAV、`sfx.json`）、兩把武器的 `viewmodel.event_sounds.json`、`asset_catalog.json`、`LICENSES/SOURCES.zh-Hant.md`。
- `games/object_fps_pvp/include/object_fps_pvp/present/SoundCues.hpp`、`src/present/SoundCues.cpp`（cue、群組、判斷）。
- `games/object_fps_pvp/src/client/ClientWorld.cpp`（`PlaySounds`、換彈聲、讀 `event_sounds`）。
- `games/object_fps_pvp/include/object_fps_pvp/world/Components.hpp`、`src/world/PvpWorld.cpp`（`lastDryTick`、`UseWeapons`、`RespawnPlayers`、Codec、登記）、`src/world/GroundItems.cpp`（`PickUpItems`）、入座的地方（`PickupRecord` 隨玩家加上）。
- 測試、`mutations.json`、dev_log。

### 6.2 不碰

- Engine 的任何 Module（混音器的 bus、串流、搶占等都不在這一批；#424 第 5.3 節 E-A2～E-A5）。
- 開槍聲（#397 第 4.8 節）、AK 自己的開槍與換彈聲（S2、S4：等使用者的素材）。
- P2 的 S21～S25、背景音樂（Q5）、圖示（Q2）、地圖材質（Q4）。
- 設定頁（Q4 A 時）。
- 撿起以外的交互聲（丟下 S20：沒有丟下的行為）、爆頭確認（S14）、落地（S10）。

### 6.3 卡片自己判的（列出來讓你知道；要改就說）

- S5 拆成兩個 cue（收、拔），各一個 WAV。
- 死亡、拔收槍、空扣、撿起**別人也聽得到**（空間化、有 `maximum_distance`），同腳步聲的先例。空扣會讓附近的人知道你沒子彈了（現實裡也聽得到）。
- 群組只列有人用的（`effects`），`group` 必填、找不到就讀檔失敗，群組不巢狀（第 1.2 節）。
- 寫檔的共用部分抽成 `wav16.py`（門的腳本改 import，位元組不變）。
- 全自動武器空扣只在按下那一步算（2.1）。
- 撿起不帶「撿了什麼」：佔位只有一個聲音；以後要依物品分聲音時，再看是加欄位還是放在物品定義上。

### 6.4 和其他卡的協調

- **#397**（素手的殴り，draft 宣告）：第 4.8 節要改 `SoundCue::LocalShot`／`RemoteShot` 與 `PlaySounds`，`UseWeapons` 也可能因「揮拳就是一槍」而動。和本批碰同一批檔；誰後合併誰 merge `gyo2` 解衝突。#397 的開槍聲資料要帶 `group`（本批合併後，由本卡轉告主會話，再轉 #397）。
- **#410**（持握類型，open）：改 `ClientWorld.cpp` 的第三人稱部分，和 `PlaySounds` 不同處，預期沒有實質衝突。

---

## 7. 沒查到、未確認的

- Source 的武器聲表（是否有 empty／deploy 的鍵）與 DOOM 3 的 `.def`：本機沒有（#424 第 4 節），空扣「按住不重複」與拔收槍分兩聲是本卡的判斷。
- 權威端藏起地上物品（#415 I4-net 的 N1「跟隨實體可藏」）會不會影響 `PickupRecord`：`PickupRecord` 在玩家身上、不在物品上，預期不受影響；未實跑。
- 摔死在 Client 預測錯誤而被回滾時，自己的死亡聲可能誤播一次（和現在自己的開槍聲一樣的性質）。沒量過發生的頻率。
- `ContentHash.cpp` 不含 `audio/`：只用 `git grep` 看過 `world/` 下沒有 `audio`、`sfx`，實作時再確認。
- 資產測試裡是否已有「catalog 的每個 sound 都載得進來」的檢查：沒找到，實作時再查（5.1 第 10 項）。

---

## 8. 參考的位置（彙總）

- 遊戲：`games/object_fps_pvp/include/object_fps_pvp/present/SoundCues.hpp:18-68`；`src/present/SoundCues.cpp:18-73`；`src/client/ClientWorld.cpp:376-388`、`:1062-1071`、`:1238-1331`、`:2704-2710`、`:2813-2817`；`src/world/PvpWorld.cpp:501-574`、`:581-636`、`:797-846`、`:1474-1492`、`:1524-1539`；`src/world/GroundItems.cpp:117-157`；`src/world/Interaction.cpp:52-72`；`include/object_fps_pvp/world/Components.hpp:63-95`、`:209-247`；`sounds-src/door_sounds.py`。
- 資料：`assets/object_fps_pvp/audio/sfx.json`、`asset_catalog.json:76-82`、`weapons/*/viewmodel/viewmodel.event_sounds.json`、`LICENSES/SOURCES.zh-Hant.md:8`。
- Engine：`engine/modules/audio/include/engine/audio/Mixer.hpp:22-54`、`:215`。
- 參考源碼：第 1 節各表。

---

## 9. 要使用者決定的點

| # | 問題 | 選項 | 推薦 |
|---|---|---|---|
| **Q1** | 空扣（S6）：遊戲現在沒有「彈匣空時扣扳機」的行為。要不要在這一批加，記在哪裡？ | **A**：加。`UseWeapons` 在按下扳機、彈匣空、其他條件都成立時寫 `PlayerCombat::lastDryTick`（Client 預測自己、別人照複製聽到；`PlayerCombat` 的 Codec 3→4，wire 變）。**B**：加，但只有自己聽得到：Client 的表現層用每一幀的輸入加自己的彈匣判斷（wire 不變；規則在兩處各寫一份，一幀內有多步時可能漏或多）。**C**：這一批不做 S6，只做 S5、S15、S19 | **A**：事件記在規則決定它的地方（同 `lastShotTick`），只有一份規則；B 要在表現層重寫一次 `UseWeapons` 的條件，會和規則分開漂移 |
| **Q2** | 撿起（S19）：Client 收不到權威的 `Interacted`。怎麼讓 Client 知道「撿起了」？ | **A**：`PickUpItems` 在玩家身上寫 `PickupRecord{tick}`，複製給所有人（新的複製 component；wire、權威 hash 變）。**B**：只有自己聽得到：Client 比較自己背包的變化（多了一件、或堆疊變多）；wire 不變，但換彈的預測被修正時可能誤播，以後商人、倉庫讓背包變多時也會誤播。**C**：從地上那一邊看（地上的東西不見了、或數量變少就在原地播）；wire 不變，但東西因為別的原因消失（換場景、看不見）時會誤播 | **A**：和 `ShotRecord` 同一個先例，判斷只有一處、不靠推測；B、C 都是從結果反推事件 |
| **Q3** | 拔收槍（S5）的聲音放在全域還是每把武器自己帶？ | **A**：這一批放 `sfx.json` 的全域 cue（所有武器共用一組佔位）；#397 第 4.8 節的「聲音由武器帶」落地後，要每把不同時再搬到武器的資料。**B**：這一批就放每把武器自己的資料（兩把武器的檔都加；和 #397 要改的檔同一批，可能要等 #397） | **A**：佔位本來就是同一組聲音；B 會和 #397 搶同一份資料的形狀 |
| **Q4** | 音量分組要不要在這一批就有設定頁的調整？ | **A**：不做。係數只在 `sfx.json`，改資料才會變；本機設定檔不改版。**B**：設定頁加「効果音」一項（例：0～100%，每格 10%），存在本機設定（`ClientSettings` version 1→2），送出時乘「資料的係數 × 玩家的設定」。**C**：設定頁只加主音量（Engine 的 `Mixer::SetMasterGain`），不經群組 | **A**：P1 只有一個群組（`effects`），一條滑桿等於主音量，分組的價值要等音樂（Q5）或 UI 聲（S24）進來才出現；那時一次做兩條以上的滑桿 |

---

## 10. 使用者的決定

### 10.1 Q1～Q4 的答案（2026-12-04）

使用者在 side chat 答，主會話轉交（HANDOFF `v8-arch-gyo2-movement-sound-q`，gyo2 `a77ea97cd`）。**這是題目的答案，不是動工前核准**；核准要使用者在主會話另外說「#427 核准」，在那之前不動工。

| 題 | 定下的 | 比過、沒選的 | 原話與理由 |
|---|---|---|---|
| Q1 | **A**：`UseWeapons` 寫 `PlayerCombat::lastDryTick`（Codec 3→4），別人也聽得到 | B 只有自己聽到（表現層判斷）；C 這一批不做；**D**（使用者提的）：只在本機記、不進 Codec——「能不能只做client自己的播放，而不做網路傳輸，網絡管的是行為，而不是表演」 | 「本機 lightyear 和 bevy_replicon 的源碼，只有網絡實現，應該管不到遊戲自己的實作。這樣把Q1不變，Q2走A，後面看看效果，有問題再調」 |
| Q2 | **A**：`PickUpItems` 在玩家身上寫 `PickupRecord{tick}`，複製給所有人 | B 比對自己背包；C 看地上的東西 | 同上原話 |
| Q3 | **A**：拔收槍先放 `sfx.json` 的全域 cue | B 每把武器自己帶 | 「A，下一個」 |
| Q4 | **A**：這一批不做設定頁的音量調整 | B 設定頁加「効果音」；C 只加主音量 | 「A，下一個」 |

**先採、看效果再調**：Q1、Q2 是先照 A 做，實際玩過之後效果不好再調（使用者原話「後面看看效果，有問題再調」）。可能的調整方向是 Q1 的 D（空扣只在本機記、不進 wire）、或讓 Q2 的撿起聲只有自己聽得到。要調的時候是新的決定：由使用者在主會話定，不在本批實作中自行改。

### 10.2 動工前核准

使用者在主會話說「#411 修訂 3 核准，#427 核准」（HANDOFF `v8-arch-gyo2-1204-approve-411-427`，gyo2 `69e6712d0`）。主會話同時交代：

- `PickupRecord` 照 `ShotRecord` 的先例在入座時就加（`PlayerSpawn` 與兩處 `spawn.New`），不改成第一次撿起時才加。
- #410、#404 預計先合併；之後 fetch＋一般 merge `gyo2`，解掉 `PvpWorld.cpp` 的入座那幾行與 catalog／mutations／CMake 的小衝突，重跑相關測試與突變。

---

## 11. 實作和宣告不同的地方

| 地方 | 宣告寫的 | 實作 | 理由 |
|---|---|---|---|
| 測試 8、9 的檔案 | 沒指定 | 空扣放新檔 `tests/object_fps_pvp/world/DryFireTests.cpp`；撿起記錄接在 `PickupTests.cpp` 後面，另在既有的 Local World 與「兩個 Client 都收到」兩案各加一個檢查 | 撿起的輔助（`PickupMatch`、`PointItem`）在那支檔的匿名 namespace 裡 |
| 測試用的玩家 | — | `PickupMatch::AddBare` 自己組玩家，加上 `PickupRecord{}`（和 `ShotRecord`、`HitRecord` 並列） | 入座時就有這個 component，測試組的玩家也要有 |
| 測試 10 的位置 | 既有的資產測試；沒有就加在 `tests/object_fps_pvp/` | 沒有「catalog 裡每個 sound 都載得進來」的既有檢查，加在 `SoundCuesTests.cpp`：讀 catalog 的每個 `sound`，用 Engine 的 `WavLoader` 載入；cue 與換彈聲的 clip 都要在 catalog 裡。logic 測試因此多連 `GYO::Audio` | 照宣告的後備做法 |
| 腳步的送出 | — | 腳步和補齊的 cue 共用同一個 `sounded`（自己置中、別人空間化） | 原本兩段一模一樣的分支 |
| 突變「換彈聲繞過送出口」 | 列在 5.2 | 不登記 | 產品的 `effects` 係數是 1，繞過與否送出的增益相同，測試看不出來；要看出來得為測試改產品資料。單一送出口改由設計審查看 |
| 突變「收槍不看手上原本有武器」 | 列在 5.2 | 不登記 | 手上沒武器時 `HeldView` 不存在，換槍的 tick 沒有可看的；這個條件由資料的形狀保證。改登記「沒武器時把換槍的 tick 當 0 看（第一次拿著武器就響）」與「換槍中每次觀察都收槍」 |
| 突變「空手撿槍也播拔槍」 | 列在 5.2 | 不登記 | 撿槍不動 `ActiveItem::readyTick`，判斷只看它有沒有變大；「空手時忘掉看過的 tick」在改成 `RecordWatch` 後也不會響（忘掉後的第一次觀察是基準）。測試 `[sound-pickup-not-draw]` 照留 |
| 突變（多登記的） | — | 戰鬥 Codec 不帶 `lastDryTick`、`PickupRecord` 不複製、武器事件聲的群組不在設定裡也收、事件聲的增益不設範圍、撿起記錄還沒到時當 0 看、新的一條命也播死亡、記錄變小也響 | wire 與資料格式的契約 |
| 三種判斷 | `WeaponChangeWatch`、`DeathWatch`、`RecordWatch` | 只留 `RecordWatch`；`PlayerSoundWatch` 把玩家的狀態（`PlayerSoundState`）轉成這一幀要響的 cue：收槍看「換槍中 ? since : 0」、拔槍看 `readyTick`（兩個都只在手上有武器時看）、死亡看「死了 ? lifeTick : 0」、空扣與撿起看各自的 tick | 純淨 Code Review S1、S5：同一個機制寫了三種，基準的寫法不一致；設計審查 should 1：第一次觀察沒拿武器（武器的畫面晚一幀到）就把基準定成 0，之後會誤播。只在有武器時看，第一次拿著武器的觀察才是基準。接線（哪個欄位對到哪個 cue）移進 present，有測試 |
| 群組的名字 | `Grouped` 送出時用名字查，查不到就靜音 | 讀檔時把名字換成 index（`FindGroup`；`Cue::group`、`EventSound::group` 存 index），名字不在設定裡就讀檔失敗；送出時只用 index，`GYO_ASSERT` index 在範圍內 | 設計審查 nit 2、純淨 Code Review S2：同一個錯誤原本有兩種處理。名字來自作者可改的資料，所以錯在讀檔時回報（`ParseSoundSettings`／`ParseEventSound` 的錯誤）；送出時的 index 是讀檔給的，超出範圍是程式錯誤（AGENTS §1.9） |
| 武器事件聲的檢查 | — | `sound_asset_id` 不可空、`gain` 在 [0, 4]、`sync_seconds` 不可負（和 cue 的 `volume` 同範圍） | 純淨 Code Review S6：原本只讀不檢查 |
| `PickupRecord` 用 NoRollback | 只寫「同 OnGround」 | 不變；補理由：它唯一的寫入者 `PickUpItems` 登記成重模擬時跳過（`SkipDuringResimulation`，`GroundItems.cpp:175-176`），同一個 System 寫的 `Item`、`OnGround`、`ItemIn` 都是不回滾的決策資料，`PickupRecord` 跟它們一樣。`ShotRecord` 的寫入者 `JudgeShots` 沒有在重模擬時跳過，同一個 System 也寫會回滾的 `PlayerCombat`，所以它用預設的 rollback | 設計審查 nit 5 |
| 既有突變的 `find` | 對不上的照 D184 重跑 | `pvp-cooldown-ignored`（`UseWeapons` 的條件改了形）改寫 `find`；`pvp-remote-steps-silent` 的 `find` 現在落在共用的 `sounded`，`what` 改成「只播自己的聲音（腳步在內）」 | 判定（殺它的測試與 expect）不變 |
