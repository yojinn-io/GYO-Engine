<!-- batch: 2026_12_04_gyo2_unarmed_punch -->
# 2026-12-04 空手揮拳 第 0～3 步、第一人稱事件表與拳頭的第一人稱片段（`v8-arch-gyo2-unarmed-punch`）

Owner：「任務卡」空手揮拳（主會話 2026-11-30 開）。分支 `claude/gyo2-unarmed-punch`（PR #397，開向 `gyo2`，draft）。作者 Opus 5.5／high。宣告：[unarmed-punch-declaration.zh-Hant.md](../architecture/target/v2/unarmed-punch-declaration.zh-Hant.md)（修訂 12 核准、修訂 13 照使用者已定的方向直接做）。

## 前提

1. 動工前核准：`v8-arch-gyo2-unarmed-rev12-approved`（「#397 修訂 12 核准」，head `67312c76f`）。第 0～2 步先做；第 3 步（K3′、收槍）等 #427 合併進 `gyo2`。
2. 第一人稱的事件表：`v8-arch-gyo2-viewmodel-event-clip-table`（「照 Bevy 的方式改，遺棄事件選 B」）；拳頭片段未交時：`v8-arch-gyo2-fists-fp-clips-d`（D：表先不列、事件全部遺棄、每事件記一次 log）。宣告修訂 13、第 14 節。
3. 動工時 merge 了 origin/gyo2（`f346f140f`，merge commit `8c51177d9`），沒有衝突。

## 做了什麼

### 第 1 步：拳頭＝預設武器（宣告第 4.1～4.5 節）

- 資料：`weapons/fists/weapon.json`（新，沒有 `magazine`、沒有 `world`；15 點、上限 30、1.5 m、冷卻 0.5 s、收拔各 0.1 s、非自動；第三人稱覆寫表 `shoot: [Punch_Jab, Punch_Cross]`、跨度 0.5 s）；`weapons.json` 第三把；`character.json` version 4 → 5，加 `"default_weapon": "fists/weapon.json"`；catalog 加拳頭三列。
- `CharacterRig::defaultWeapon`（路徑）；`LoadGameContent` 在武器表裡解析成索引 `GameContent::defaultWeapon`，不在表裡、有彈匣都是錯誤；`GameRules::defaultWeapon`。
- `FinalWeaponRules(view, 0, holder)`＝預設武器的規則（S10 擴充）。
- `Wielded` 搬到 `FinalStats.hpp`，加 `item`（0＝預設武器）與 `state`（放 `WeaponTiming`／`Magazine` 的實體：物品，或預設武器時的持有者）；`WieldedOf(world, player)` 公開。
- 玩家身上加 `WeaponTiming`（生成 bundle、重生歸零）；`UseWeapons`、`JudgeShots`、`Die`、`SwitchWeapons`、`AnimatePlayers` 讀 `wielded->state`。空手按開火＝用預設武器開一槍，走同一條路。
- `characterDigest` tag `character/6`、收 `defaultWeapon`。

### 第 2 步：第三人稱的片段序號（宣告第 4.6 節，D4）

- `ShotClipOf(owner, combat)`＝`Digest64(hash(userId, shots))`；`AnimationInputOf` 多收 `Owner`、填 `shotClip`。序號只選動畫：`JudgeShots`、`UseWeapons` 不讀它。
- 聲音看武器（宣告第 4.8 節）**延到 #427 合併後**：#427 改寫 `PlaySounds`，先做會整段衝突。（#427 合併後在修訂 18 做了，見第 3 步之後的一節。）

### 修訂 13：第一人稱的事件表（宣告第 14 節）

- `viewmodel.animset.json` version 1 → 2：`clips` 是「事件名 → 片段或片段陣列」，每列選填，不認得的名字照收。Nailer、AK 改成 2（內容不變）。
- `ViewmodelDefinition`：五個固定欄 → `clips`（名字 → 片段陣列）＋`ClipsOf(event)`；`weapon`（武器表路徑，log 用）。
- `ViewmodelClipAt` 回 `ViewmodelPick{clip, seconds, abandoned}`：沒有列的事件被遺棄、往下一個事件找；全沒有＝不取樣（Bevy 的不推進、不取樣）。`Shoot` 的陣列照 `shotClip % 個數` 選。
- `AbandonedEvents::Note(weapon, event)`：每把武器、每個事件只回一次 true；畫第一人稱的系統這時記一行 warning（`first person: fists/weapon.json has no clip for Draw: the event is dropped`）。log 在「沒有模型就不畫」之前，所以拳頭（沒有模型）也會記（決定 D）。
- 模型、`anchor_node`（沒有模型時）、事件檔、聲音檔都選填；錨點沒有 `Idle` 時取第一個模型的 rest pose；換彈聲只在 `Reload` 列、`magazine_in`、聲音都在時排。
- 拳頭：`weapons/fists/viewmodel/fists_viewmodel.json`（不寫模型＝不畫）、`viewmodel.animset.json`（空表）。片段交付後只在表裡補 `Idle`、`Shoot` 兩列＋手臂模型（資料，不改程式）。
- 文件：`docs/object_fps_pvp/assets.zh-Hant.md` 目錄樹、新 3.3 節（預設武器）、3.4 節（事件表）。

### 修訂 16：拳頭的第一人稱片段與 `seconds`（宣告第 14.3、14.8 節；HANDOFF `v8-arch-gyo2-fists-fp-clips-delivered-seconds`）

- `viewmodel.animset.json` 頂層加選填的 `"seconds": {"<事件>": <秒>}`：那一列的每個片段帶 `ViewmodelClip::seconds`；`Length()`＝秒數或片段長度，`At(經過)`＝經過 × 片段長度 ÷ 秒數。`ViewmodelClipAt` 的開槍、新的一條命的 `Draw`、`Idle` 改用 `Length()`／`At()`；規則時間段（`over()`）不變。秒數不大於 0、不是數字讀檔失敗；沒有列的事件的秒數照收、不用。version 仍是 2（本 PR 新加的）。
- 素材（主 checkout `build/art-source/punch-20261204/` → repo）：`weapons/fists/viewmodel/animations/Punch_{Idle,Attack_Left,Attack_Right}.fbx`、`characters/player/arms/models/Punch_Arms_FPS.fbx`（貼圖和 `Arms.fbx` 的逐位元組相同，FBX 引用 `../textures/`，不複製）；catalog 四列；`LICENSES/SOURCES.zh-Hant.md` 兩列。
- 拳頭的表：`Idle`＝`Punch_Idle`；`Shoot`＝`[Punch_Attack_Left, Punch_Attack_Right]`；`seconds`＝`{"Shoot": 0.5}`。定義：手臂 `object_fps_pvp.model.player.arms.punch`、`anchor_node: Armature`、offset `[0.069476, -1.623095, 0.89177]`、鏡頭欄同 Nailer。
- 素材五點的判斷在宣告第 14.8 節。要點：
  - 錨點：片段的 `Mark23_Root` 帶 0.48 的補償、`main_j` 跟著移，用 `main_j` 當錨點會把補償抵消；改用不動的 `Armature`，offset 算成和 Nailer 同一個「模型 → 鏡頭」轉換。暫時的探測確認兩邊 `Armature` 在鏡頭裡都是 (0.069476, −1.6231, 0.89177)（主 checkout `build/evidence/gyo2-unarmed-punch/fists_framing.txt`）。
  - Jab／Cross 是哪隻手：第 11 節的未確認，用 `fbxhands.py` 讀關鍵幀查了：`Punch_Jab` 左手、`Punch_Cross` 右手，和第一人稱 [左, 右] 同一邊。
- 文件：`assets.zh-Hant.md` 第 3.4 節加 `seconds` 與錨點的說明；原則第 5 條「空手的片段放手臂資料夾」改成「空手＝拿 `fists`，片段在 `weapons/fists/viewmodel/animations/`」（I1 已定，這裡沒跟上）。

### 第 3 步：K3′、`select 255`、長按 F（宣告第 4.9、4.9.1、13 節；修訂 17）

- 動工：#427、#416 合併後 merge `origin/gyo2` `44a696b4a`（merge commit `088ae1e89`）。衝突三檔（`ClientWorld.hpp`／`.cpp` 的換彈聲改成 #427 的 `present::EventSound`、`PvpWorld.cpp` 的玩家生成 bundle 同時有 `PickupRecord` 與 `WeaponTiming`）。
- `ActiveItem`：`target`＝想要的槽，`== slot` 沒在換；加 `Holding(slot)`（`{slot, slot, 0, 0}`）與 `Changing()`（`target != slot`）。`Ready()` 讀 `!Changing()`。
- `SwitchWeapons`：`select == kSelectDefaultWeapon`（255）＝想要槽 0；開始換的條件「沒在換、`select` 不是 0、想要的槽不是手上的、那一槽有武器（槽 0 一定有：預設武器）」。收完：那一槽仍有武器 → `slot = target`、拔出的 `readyTick`；空了 → `target = slot`（回到原處）。
- 重生、進場（`Carried.cpp`）、生成（`SeatPlayers`、`SpawnLocalPlayer`）、撿起（`GroundItems.cpp`，條件「`slot == 0` 且沒在換」）都經 `Holding`。
- `HeldChange` 加 `changing`；`AnimationInputOf` 與 #427 的換槍音效（`ClientWorld.cpp` 的 `WeaponChangeTicks`）讀它，不再讀 `target != 0`。
- `ActiveItemCodec` 版本 2 → 3（讀寫不變）。
- 長按 F：`assets/object_fps_pvp/controls/controls.json`（新，`{"version": 1, "holster_hold_seconds": 0.4}`，catalog `object_fps_pvp.controls.settings`）；`present::ControlsSettings`／`ParseControlsSettings`；`PresentationContent::controls`；`Controls` 要設定才能建（沒有預設值）。`ReadControls` 寫 `frame.holster`（F 按著）與 `frame.seconds`（Frame World 的 `RealTime`）。按住到門檻的那一幀留一個 `holster` press，一次按住只一個；Sim World 的 `StepInputOf` 寫成 `select = 255`（同一 step 有數字鍵時收槍優先）。
- 開槍聲看武器（第 4.8 節）不在這一步：會改 #427 的 `sfx.json` 格式，已轉主會話（修訂 17 第 7 點）。

### 修訂 18：開槍聲看武器（宣告第 4.8 節，A；主會話判）

- `audio/sfx.json` version 6 → 7：`local_shot`、`remote_shot` 只有 `volume`、`maximum_distance`；寫 `clip` 或 `group` 讀檔失敗（`present::IsShotCue`）。
- Nailer、AK 的 `viewmodel.event_sounds.json` 加 `"shoot"`（`gun_shoot`、sync 0、gain 1.0、`effects`）；拳頭沒有 event_sounds＝不播。
- `ViewmodelDefinition::shotSound`（`std::optional<present::EventSound>`）；`LoadViewmodel` 不再只在有 `magazine_in` 事件時才讀 event_sounds（`shoot` 和換彈片段無關）；`RequestAssets` 預載它的 clip。
- `PlaySounds`：開槍的人目前的武器（`HeldView.weapon`）的 `shotSound`；自己置中（`LocalShot.volume × gain`），別人 `HeardGains(RemoteShot, …) × gain`；group 用武器的。出貨的值和改前相同（同一 clip、gain 1.0、同一 group）。
- 和音效卡（`local_81a33a27`，G4，PR #435）的分工已講好：v7 只由本批升；`SoundCues.cpp` 的 cue 迴圈後合併的一方解衝突；它改 `std::optional<Cue>` 時，在 `shotHeard` 加「cue 沒有值就不播」。

## 測試

新增（TEST_CASE 名）：

- `PvP weapons: the shipped fists read…`：出貨的拳頭沒有彈匣、15／30 點、1.5 m、0.5 s、非自動、第三人稱 `shoot` 兩段、沒有 `world`。
- `world: a character's default weapon is read from its file…`：少 `default_weapon`、不在表裡、有彈匣都不讀；換成另一把（臨時 content 的 knife）就用那一把的射程；`characterDigest` 跟著變。
- `world: an empty-handed player fires its default weapon…`：`WieldedOf` 回拳頭（`item` 0、`state`＝玩家）；開一拳、冷卻內不出、冷卻後再出；按 R 不換彈；規則是拳頭的（`rules == fists`）。1.5 m 內打到 15 點、外面打不到在下一個 TEST_CASE（`[pvp-punch-reach]`、`[pvp-punch-damage]`）。
- `world: the shot's clip is a hash of the user and its shots…`、`…picks an animation only…`：序號只由 `userId`、`shots` 決定；兩段都會出現；不同人不一定同段；兩段的 `ShotRecord`、下一拳、傷害相同。
- 重生：預設武器的 `WeaponTiming` 歸零（`[pvp-respawn-timing]`）。
- `client: the first person plays an event's clip; an event without one is abandoned…`、`…an abandoned event is told once…`、`…a weapon's first-person table reads any of its rows…`、`…the fists have no first-person clip yet…`（第 14.5 節，含決定 D 的端到端）。
- `CorePvpScript` 多印每個玩家的 `own … timing=`（A/B 用）。

第一次回報後補的（第 9.7 節，主會話 2026-12-04 確認停止條件 7 後）：

- `world: targets: a punch is judged as a shot…`（`TargetTests.cpp`）：射程內打到 `Shootable` 寫 `World`、名字是那個標靶、標靶扣拳頭的身體傷害（`[pvp-punch-target]`）；標靶擋在中間時、後面射程內的人沒被打到；同一距離沒有東西擋就打到（`[pvp-punch-blocked]`）。
- `world: a punch on the head deals the struck player's head share…`（`InventoryTests.cpp`）：打頭＝被打的人的頭部倍率（`sim::ShotDamage(fists, stats, Head, hp)`）、比打身體多（`[pvp-punch-head]`）；臨時 content 把拳頭改成 20 點時，頭部封頂在 30、身體 20（`[pvp-punch-cap]`）；剩 10 點時一拳扣 10、死亡（`[pvp-punch-kill]`）。
- `the rules digest follows each rule value…`（`RuleLayerTests.cpp`）加 `[pvp-rules-digest-fists]`：拳頭的傷害、上限、射程、冷卻、收拔、自動各改一個都變。`the character digest follows…`（`ContentTests.cpp`）加：`default_weapon`（`[pvp-default-weapon-digest]`）、拳頭兩拳的順序、少一拳、跨度（`[tp-digest-fists]`）。
- `world: a Client predicts its own punch; every end plays the Match's punch with one clip…`（`InventoryTests.cpp`，Session：Match＋兩個 Client）：Client 先算到自己的拳（`[pvp-punch-predicted]`）；三端同一拳同一段（`[pvp-punch-clip-every-end]`）；Client 預測時的段＝重播後的段（`[pvp-punch-clip-replayed]`）；時序收斂到 Match 的值（`[pvp-punch-timing-settles]`）；Match 拒收的一拳在 Client 被撤回、`WeaponTiming` 回到 Match 的值（`[pvp-punch-refused*]`、`[pvp-punch-timing-corrected]`）。
- `world: the Match judges a shot on the pose of a player punching…`（`SwitchTests.cpp`）：兩個只差「目標有沒有出拳」的 Match，找一條穿過出拳姿勢的頭、避開站姿所有形狀的射線，出拳的那邊打到頭、站姿那邊打不到（`[pvp-punch-pose-judged]`）。
- 這幾個測試在 `world` 測試裡（`cpu` 標籤、記憶體連線），不是 `network` 標籤。
- 修訂 16（片段交付後）：
  - 新增 `client: an event's playing time plays its clip over it; a span of the rules' plays over the span`：兩拳 0.6 s、0.8 s 在 0.5 s 內播完（一半＝片段一半，`[pvp-viewmodel-seconds-played]`；0.49 s 仍是拳、0.5 s 回 `Idle`，`[pvp-viewmodel-seconds-length]`）。新的一條命的 `Draw` 照秒數（`[pvp-viewmodel-seconds-draw]`）；`Idle` 的一圈照秒數（`[pvp-viewmodel-seconds-idle]`）；換槍的 `Draw` 照規則的時間段、不讀秒數（`[pvp-viewmodel-seconds-span]`）。
  - 讀表的測試加：`seconds` 讀進每個片段（`[pvp-viewmodel-seconds-read]`）；沒寫＝沒有（`[pvp-viewmodel-seconds-optional]`）；`0`、`-0.5`、字串讀不進來（`[pvp-viewmodel-seconds-positive]`）；出貨的拳頭各列（`[pvp-fists-fp-rows]`）。
  - 拳頭的端到端：手臂的每個零件上鏡頭的層（`[pvp-fists-fp-arms-drawn]`），槍與槍的手臂都不在。
- 第一人稱與第三人稱選同一段：第一人稱 `shotClip % 個數`（`[pvp-viewmodel-shot-pick]`）與第三人稱的序號同一個值（`[pvp-punch-clip-every-end]`）；兩邊表的順序（左＝Jab、右＝Cross）是資料，用 `fbxhands.py` 查了（上面），沒有寫成測試。
- 第 3 步（K3′、收槍、長按 F）：
  - `world: the holster puts the weapon in hand away, then takes the default weapon out…`（`SwitchTests.cpp`，一把與兩把各跑一次）：進場時 `Holding(1)`（`[ws-entry-holding]`）；`select 255` → `{1, 0, began, 0}`、不能用（`[ws-holster-start]`）；`HeldChange.changing`、片段的 `hideStart`（`[ws-holster-changing]`）；收的期間不出手（`[ws-holster-hide-no-fire]`）；收完 `{0, 0, began, 收完＋拳頭的拔}`（`[ws-holster-put-away]`）；拔的期間不出手（`[ws-holster-draw-no-fire]`）；之後出一拳、Nailer 的彈匣不動（`[ws-holster-punch]`）；按 1 回槍，收的時間是拳頭的 `hide_seconds`（`[ws-holster-back]`）。
  - `world: the holster stops the reload of the weapon in hand; a respawn puts the first weapon in hand again`：換彈中止、彈匣與背包不變（`[ws-holster-stops-reload]`）；收槍後死亡，重生是 `Holding(1)`（`[ws-holster-respawn]`）。
  - `world: a change whose slot no longer holds a weapon when the one in hand is put away ends where it began`：#384 留下沒測的那一支（`[ws-target-gone]`）。
  - `[ws-holster-in-hand]`（加在 `a select of the slot in hand…`）：拳頭在手上時 `255` 不理。
  - `PvP controls: the controls' settings read the shipped file…`（`[pvp-controls-read]`、`[pvp-controls-refused]`）；`…held to its seconds is a holster press for one step, once a hold…`（`[pvp-holster-short]`、`-held`、`-once`、`-again`）；`…reaches its seconds in frames that run no step…`（`[pvp-holster-waits]`、`[pvp-holster-settings]`：門檻 1.0 s 時 0.5 s 不送）；`…nothing without the pointer, and a short press…`（`[pvp-holster-captured]`、短按不送也不是互動）。
  - `client: F held to its seconds holsters the Nailer at the Match, heard as a holster and a draw…`（端到端）：按住一半的門檻不換（`[ws-client-holster-short]`）；按住過門檻 Match 換到拳頭（`[ws-client-holster]`），Client 聽到收槍與拔出兩聲（`[ws-client-holster-sound]`，#427 那一行的守門）。
- 修訂 18（開槍聲看武器）：
  - `client: a punch is silent, the own and the other player's; the other player's Nailer shot is heard`：自己的一拳不出聲（`[pvp-punch-silent]`）；別人的拳不出聲（`[pvp-remote-punch-silent]`）；別人換回 Nailer 後開槍聽得到（`[pvp-remote-shot-heard]`）。自己的 Nailer 開槍聽得到由既有的「the shot was played」守。
  - 讀表的測試加：拳頭沒有 `shotSound`（`[pvp-fists-no-shot-sound]`）；兩把槍是 `gun_shoot`（`[pvp-gun-shot-sound]`）。
  - `SoundCuesTests.cpp`：開槍 cue 沒有 clip（`[sound-shot-cue]`）、volume 0.8、RemoteShot 200 m；讀檔拒絕多兩條（開槍 cue 寫了 clip、寫了 group）；兩把槍的 `shoot` 照出貨讀（`[sound-weapon-shot]`）。
- 沒寫的：複製與回滾的「收槍的 `select 255` 被 Match 修正時 `ActiveItem` 回到 Match 的值」沒有另寫：`select` 是一般的輸入、`ActiveItem` 的回滾與 #384 的換槍同一條路（`[ws-predict-active]`），K3′ 不改這條路。

## 改判定的檢證

宣告第 9.6 節、第 14.5 節列的，加上動工時才看到的（標「自判」）。檢證者（Opus／high）照實際資料確認在第 5 步。

| 判定（tag，所在 TEST_CASE） | 守的性質 | 放寬的面 | 收緊的面 | 放寬的性質由哪個判定繼續守 | 證據 |
|---|---|---|---|---|---|
| `[pvp-empty-handed-no-shot]` → `[pvp-default-weapon]`、`[pvp-empty-handed-punch]`、`[pvp-empty-handed-cooldown]`、`[pvp-empty-handed-no-reload]`（`InventoryTests.cpp` 同一個 TEST_CASE 改寫成 `an empty-handed player fires its default weapon…`；宣告第 9.6 節） | 沒有槍的人不會用到槍：不扣任何物品的子彈、不換彈 | 「空手按開火沒有 `ShotRecord`」不再成立（A4：空手＝拿拳頭，出拳就有 `ShotRecord`） | 空手的武器是 `defaultWeapon`（`item` 0、時序在玩家身上）；出拳用拳頭的射程、傷害、冷卻；冷卻內不出拳；按 R 不換彈 | 「不扣物品子彈」：`[ws-empty-hand]`（背包 60 發不變，`SwitchTests.cpp:411`）；「不換彈」：`[pvp-empty-handed-no-reload]`；「開的是拳頭不是槍」：`[pvp-default-weapon]`（`rules == fists`）與 `[pvp-punch-reach]`／`[pvp-punch-damage]`（`InventoryTests.cpp` 的 `…picks an animation only…`）；突變 `pvp-default-weapon-unused`、`-final-first`、`-magazine-accepted` | `tests/object_fps_pvp/world/InventoryTests.cpp` |
| `[ws-empty-hand]`（`SwitchTests.cpp`，空手的人按開火與 R；自判，和上一列同一個改法） | 空手的人不換彈、不動背包的子彈 | `shots == 0` → `shots == 1`：空手按開火會出一拳 | 加 `ActiveItem == {0,0,0,0}`、`StackIn(3) == 60`（沒有子彈被扣） | 「空手不開槍」改由 `[pvp-default-weapon]`（空手的規則＝拳頭的）與 `[pvp-punch-reach]`／`[pvp-punch-damage]`（實際打中的射程、傷害是拳頭的）守（檢證者更正：原寫 `[pvp-empty-handed-punch]`，它只斷言出一拳、有 `ShotRecord`） | `tests/object_fps_pvp/world/SwitchTests.cpp` |
| `[tp-pickup-set]`（`PickupTests.cpp` `a Match and two Clients: a pickup changes the body's set…`；自判） | 撿起 Nailer 後兩端的身體換成 Nailer 的片段組、換了就不回頭 | 撿起前的組從「角色自己的（`HoldingOf(nullopt)`＝0）」變成「拳頭的（`HoldingOf(defaultWeapon)`）」 | 加 `fists != 0`、`fists != nailer`：兩個組確實不同，換組可觀察 | 「空手時身體照角色自己的姿勢」：拳頭的表只給 `shoot`，其他角色的動作照角色自己的（`[tp-fists-set]`，`HoldingTests.cpp`）；`the Match judges a shot on the pose of the set in the target's hand…`（`SwitchTests.cpp`）未改、仍通過 | `PickupTests.cpp`、`HoldingTests.cpp` |
| 子彈守恆（`PickupTests.cpp` `conservation over a random play…` 的 nails adding up；自判） | 場上的子彈＝放下的－打出去的 | 「打出去的」從全部 `shots` 改成「上一幀手上的武器有彈匣時」增加的 `shots`：拳頭的出拳不算子彈 | 每一幀按手上的武器分開算（比原本細：撿起與出拳同一步時，算撿起前手上的） | 「出拳不耗子彈」：`[ws-empty-hand]`（`StackIn(3) == 60`）與守恆斷言本身（拳頭若扣彈，`now` 變少、`now + shots == placed` 就失敗）（檢證者更正：原列的 `[pvp-empty-handed-punch]` 與子彈無關） | `PickupTests.cpp` |
| `[pvp-weapon-table-read]`（`InventoryRulesTests.cpp`）、`[tp-pool-shared]`、`[tp-weapon-set]` 的迴圈（`HoldingTests.cpp:138-139`）、`content.weapons.size()`（`InventoryTests.cpp:196`）（自判，武器表多一把；後兩處檢證者補列） | 武器表照檔案的順序讀；共用片段池裡每段只讀一次；槍的組給六個手的動作 | 表 2 → 3 把；池 21 → 23 段（多兩拳）；`[tp-weapon-set]` 的迴圈從 `w < sets.size()` 縮成 `w <= 2`（拳頭的組只給 `shoot`，不給六個） | 新增 `[pvp-fists-read]`、`[pvp-fists-third-person]`（出貨的拳頭各值）、`[tp-fists-set]`（拳頭的組只給 `shoot`、兩段不同）、`[tp-shot-seconds]`（拳頭的跨度 0.5 s） | 表與池：同一斷言（期望值換成三把／23 段）；拳頭那一組改由 `[tp-fists-set]`（`HoldingTests.cpp:155-160`）一列一列查 | `InventoryRulesTests.cpp`、`HoldingTests.cpp` |
| `[pvp-character-version]`（`ContentTests.cpp`；自判，character 4 → 5） | 不認得的角色版本被拒 | 讀的版本從 4 換成 5 | 版本 4 被拒（4 沒有 `default_weapon`，空手什麼都不開） | 版本 1、3 仍被拒（同一 TEST_CASE）；`[pvp-default-weapon-read]`：少 `default_weapon` 不讀 | `ContentTests.cpp`、`InventoryTests.cpp` |
| 第一人稱的六個 client 測試（`drawn from their own models`（`ClientTests.cpp:1219`）、placement（:1718）、手臂的片段檔（:1736、:1747）、`a change of weapons plays Hide, then Draw`（:1905）、`without a skin`（:2215）、`[ws-grip]`（:2258、:2262）；宣告第 14.5 節；檢證者補列前兩個） | 有模型的武器照定義擺、片段綁得上；換槍播 `Hide` 再 `Draw`；有 `world` 檔的武器第三人稱拿著 | 「每把武器都有五個固定片段、都有模型、都有 `world`」不再成立（使用者拿掉的規定）；迴圈只走有模型／有 `world` 的武器 | 固定欄改成查表；`[ws-grip]` 加「有 `world` 檔＝第三人稱拿著、沒有＝不拿」，一把一把對 | 「沒有片段的事件怎麼辦」由新的事件表測試守（遺棄、往下找、時間段還沒開始不算、全沒有不取樣、一幀裡跳過的全記、每個（武器, 事件）log 一次）；突變 `pvp-vm-*`。迴圈用 `models.empty()` 跳過後，沒有判定守「出貨的槍有模型」（只有 Nailer 經 `[ws-viewmodel-hidden]` 間接守）：這屬於使用者拿掉的「每把武器都要有」那條規定 | `tests/object_fps_pvp/client/ClientTests.cpp` |
| I1 的「空手時第一人稱、第三人稱都不畫槍」 | 空手不畫槍 | — | 空手＝拳頭：第一人稱沒有模型＝不畫（決定 D，片段交付後才畫手臂）；第三人稱沒有 `world`＝不拿東西。修訂 16：片段交付，第一人稱畫拳頭的手臂（`[pvp-fists-fp-arms-drawn]`），槍與槍的手臂仍不畫（`[ws-viewmodel-hidden]`） | 拳頭的端到端 client 測試、`[ws-grip]` | `ClientTests.cpp` |
| 測試輔助函式（`WorldTestSupport.hpp:209-240` 的 `HeldMagazine`、`HeldTiming`、`InHand`、`HeldPoseOf`；檢證者補列） | 讀手上的武器的狀態 | 改走 `WieldedOf`：空手時 `InHand` 從回空變成回拳頭的規則 | — | 現有呼叫處都在有槍的情境，沒有期望值因此改變（檢證者查過） | `WorldTestSupport.hpp` |
| 宣告第 9.6 節「`select == 255` 換到預設武器」（檢證者補列；第 3 步做了） | `select` 指到空格、口袋、手上那一格、超過角色欄位都不理 | `[ws-one-weapon]`、`[ws-ignore]` 的迴圈拿掉 `255`：以前它代表「超過角色欄位的值」，現在是收槍（有槍的人會開始收） | 新增 `[ws-holster-in-hand]`（拳頭在手上時 `255` 不理）與第 3 步的收槍測試 | 「超過角色欄位不理」：同一迴圈的 `7`（角色 6 欄；和以前的 255 走同一條路：`SlotItem` 找不到物品）；空格 `2`、口袋 `3`～`5`、手上那一格 `1` 照舊；收槍這一面由 `[ws-holster-start]`（一把與兩把都跑）守；同一迴圈 `none` 那名玩家的 `[ws-empty-hand]` 也少了 255，改由 `[ws-holster-in-hand]` 守（檢證者補） | `SwitchTests.cpp:407-424` |
| `PvP sound settings parse the product content…`（`SoundCuesTests.cpp:59` 起；修訂 18，停止條件 7，主會話判 A 時給的條件） | 出貨的 `sfx.json` 讀得進來、每個 cue 的值照檔案；壞的值被拒 | `LocalShot.clip == gun_shoot` 不再成立：開槍 cue 沒有 clip（聲音是武器的）；「每個 cue 都在 effects 群組」縮成「有 clip 的 cue」（開槍 cue 沒有 group） | `LocalShot`、`RemoteShot` 的 clip 是空的、`IsShotCue` 只認這兩個（`[sound-shot-cue]`）；LocalShot 的 volume 0.8、RemoteShot 的距離 200 m；開槍 cue 寫了 clip 或 group 被拒；version 6 被拒（原本是 5） | 「開槍播 `gun_shoot`」改由武器的 `shoot` 守：`[sound-weapon-shot]`（兩把槍照出貨讀）、`[pvp-gun-shot-sound]`（Client 讀進 `shotSound`）；`[pvp-remote-shot-heard]` 與既有的「the shot was played」只數送出的聲音個數、不查是哪個 clip（和改前同樣強度）；拳頭不出聲 `[pvp-punch-silent]`、`[pvp-remote-punch-silent]`。第二個放寬面：開槍聲的 group 由 `[sound-weapon-shot]` 的 `shot->group == effects` 守；非開槍的 cue 仍每個都查，前提是讀檔拒絕空的 clip——這條原本沒有測試，第 6 步補「a cue with an empty clip」與突變 `pvp-cue-empty-clip-accepted`。`IsShotCue` 只直接斷言了 `!IsShotCue(HitConfirmed)`，其他 cue 由出貨檔讀得進來間接守（被當成開槍 cue 會因有 clip 被拒）。同一 TEST_CASE 的「現行版本缺欄位」`{"version":7}`、「version 2's animation_events」的版本字串跟著 6 → 7 改，同一斷言（檢證者補列）。突變 `pvp-shot-sound-first-weapon`、`pvp-shot-sound-unread`、`pvp-shot-cue-clip-accepted`（檢證者更正：原寫 `pvp-shot-*`，那個前綴還有第三人稱片段的突變） | `tests/object_fps_pvp/SoundCuesTests.cpp:59-112`、`ClientTests.cpp` |
| 同一 TEST_CASE 的兩條拒絕（「cue 沒有 group」「group 不在表裡」）、`event sounds` 的兩條（「沒有 group」「表裡沒有的 group」）的輸入（修訂 18） | 少 group、group 不在表裡的 cue／事件被拒 | 改寫的對象：sfx 的從 `local_shot`（不再有 group）換成 `hit_taken`；event_sounds 的從「唯一的 `group`」換成 `magazine_in` 那一列的（檔裡多了 `shoot`，原字串不再唯一） | — | 同一斷言、同一個期望（拒絕） | `SoundCuesTests.cpp` |
| `[sound-assets-load]` 的「cue 與換彈聲指到 catalog 的 sound」（修訂 18） | 每個被引用的 clip 都在 catalog 裡、是 sound | 收集時跳過空的 clip（開槍 cue） | 加入兩把槍的 `shoot` 的 clip | 同一斷言 | `SoundCuesTests.cpp` |
| K3′ 的「沒在換」寫法（第 3 步；宣告第 13.3 節） | 拿著一把、沒在換可以開槍換彈；換槍中不行；重生回到第 1 把；空手撿起武器直接拿在手上 | 沒有：期待值是同一狀態換一種寫法（`target` 從 0 改成等於 `slot`）：`[ws-put-away]`、`[ws-respawn-first]` 兩處、`[ws-one-weapon]` 的兩處、`[ws-ignore]`、`[ws-any-count]`（`target == slot`）、`[tp-ends-same]` 的 `!changing` 與等候迴圈、`[ws-pickup-ak]`（`PickupTests.cpp`） | `{1, 0, …}`（正在收槍）時 `Ready()` 是 false（`[ws-holster-start]`）；重生、進場、撿起後 `target == slot`（`[ws-respawn-first]`、`[ws-entry-holding]`、`[ws-pickup-ak]`）；收槍走完是 `{0, 0, …}`（`[ws-holster-put-away]`）；`hiding.change.changing`（`[tp-ends-same]`）；目標格空了回到原處（`[ws-target-gone]`） | 每一條舊斷言都改寫、沒有刪（第 6 步拿掉 `HeldChange::target` 時刪的一條見下一列）；突變 `pvp-k3-respawn-not-holding`、`-entry-not-holding`、`-pickup-not-holding` 守重生、進場、撿起三處經 `Holding`（檢證者更正：原寫「每個建 `ActiveItem` 的地方」；`SeatPlayers`、`SpawnLocalPlayer` 的 `Holding(0)` 和 `ActiveItem{}` 相等，做不出突變）。表外：沒改過的 `InventoryTests.cpp` 重生測試的 setup `->slot = 0` 在 K3′ 下變成「正在換到 1 號」，`[pvp-respawn-active]` 分辨不出重生有沒有重設（檢證者發現）；第 6 步把 setup 改回 `= ActiveItem::Holding(0)`（原意：拿拳頭）；這個性質另由 `[ws-holster-respawn]`、`[ws-respawn-first]` 守 | `SwitchTests.cpp`、`PickupTests.cpp`、`InventoryTests.cpp` |
| `[tp-ends-same]` 的 TEST_CASE 裡 `CHECK(hiding.change.target == 2U)`（第 6 步，`HeldChange::target` 拿掉） | 換槍途中呈現讀到的是「往 2 號換」 | 這一條刪掉：欄位不在了 | — | 「往 2 號換」由同一 TEST_CASE 前面的 `REQUIRE(ActiveItem.target == 2U)` 守；呈現讀的 `hiding.change.changing` 照舊斷言 | `SwitchTests.cpp` |
| `[pvp-viewmodel-abandoned]` 的寫法（本批新的測試，第 6 步後改） | 跳過的事件被記下 | `pick.abandoned == X` → `Abandons(pick, X)`（一幀裡跳過的事件改成全部記下，修訂 15） | 加 `[pvp-viewmodel-abandoned-every]`（沒有任何列時 `Shoot`、`Draw`、`Idle` 都在；拳頭的端到端多驗 `Idle` 記一次）、`[pvp-viewmodel-span-ahead]` | 同一 TEST_CASE | `ClientTests.cpp` |
| 拳頭的端到端（`ClientTests.cpp`，`…the fists have no first-person clip yet…` 改名 `…the fists' first person: their arms drawn, Idle and the punches played…`；修訂 16，宣告第 14.5 節） | 沒有列的事件被遺棄、每個（武器, 事件）只記一次；揮拳的時序照規則 | 「`Shoot`、`Idle` 各記一次」「沒有第一人稱模型上鏡頭的層」（`[pvp-viewmodel-no-model]`）不再成立：片段交了，決定 D 的過渡結束 | `Shoot`、`Idle` 一行都不記（`[pvp-fists-fp-rows]`）；拳頭手臂的每個零件上層（`[pvp-fists-fp-arms-drawn]`）；槍與槍的手臂的零件都不在（`[ws-viewmodel-hidden]`） | 遺棄與記一次：同一測試的 `Draw`（`[pvp-viewmodel-abandoned-once]`）與合成的事件表測試；「排在後面的 `Idle` 沒有列也記」原本兩處守，現在只剩合成測試（沒有任何列的定義，`[pvp-viewmodel-abandoned-every]`；突變 `pvp-vm-abandoned-first-only` 本來就由它殺） | `tests/object_fps_pvp/client/ClientTests.cpp` |
| 讀表（`…a weapon's first-person table reads any of its rows…`，標題加 `seconds`；修訂 16） | 每一列、模型、`anchor_node` 都選填；出貨的拳頭照資料讀 | 「出貨的拳頭沒有模型、空表」（`[pvp-viewmodel-no-model]`、`[pvp-viewmodel-empty-table]` 掛在出貨的拳頭上）不再成立 | 出貨的拳頭逐列查：一個模型、`Idle` 沒有秒數、兩拳各 0.5 s、沒有 `Reload`／`Draw`／`Hide`（`[pvp-fists-fp-rows]`、`[pvp-viewmodel-seconds-*]`） | 「沒有模型、空表的定義讀得進來」改由同一 TEST_CASE 在複製的內容寫一份沒有模型、空表的拳頭來守（同兩個 tag） | 同上 |
| 「每把有模型的武器」的測試（`drawn from their own models`、`arms follow the weapon's clip files`、`a change of weapons plays Hide, then Draw`；修訂 16） | 有模型的武器每個模型都照片段綁好、會動、畫出來；換槍播 `Hide` 再 `Draw` | 「有模型的武器剛好兩個模型（槍＋手臂）」→ 一或兩個（拳頭只有手臂）；手臂從「每把武器同一個」變成集合；換槍測試跳過沒有 `Hide`／`Draw` 列的武器（原本跳過沒有模型的） | 換槍測試要求至少兩把槍被測到（`played >= 2`）；兩個以上的手臂模型各自的零件數都要對 | 綁定與會動：`[pvp-viewmodel-as-clip]`、`[pvp-viewmodel-clip-moves]` 現在也走拳頭的三段（只有一個模型時逐個模型查）；槍與手臂共用節點同位置（`[pvp-viewmodel-arms]`）只在兩個模型時有意義，照舊對兩把槍查；拳頭沒有 `Hide`／`Draw` 時換槍的畫面由合成測試 `[pvp-viewmodel-abandoned-next]`、`[pvp-viewmodel-span-ahead]` 守 | 同上 |
| 刪除或合併的測試 | 沒有刪 TEST_CASE（第一列是同一個 TEST_CASE 改寫；`PickupTests` 一個改名、`InventoryRulesTests` 的拳頭測試名「alternating」改成「one of two」）。刪掉的斷言只有上面 `hiding.change.target` 一條 | | | | |

`[pvp-weapon-viewmodel-required]` 沒有改（viewmodel 這一欄仍必填；拳頭有自己的 presentation，修訂 16 起表裡有 `Idle`、`Shoot`）。

## 第 6 步：設計審查與純粹的 Code Review

- 改判定的檢證（Opus／high，只給表、宣告、git 範圍、A/B 證據）：沒有不成立的列；五列成立、四列部分成立（第 2、4 列的 tag 歸屬、第 5、7 列的列舉不完整），另有四處漏列。上表已照它更正。A/B：`shasum -c` 全 OK，`ab.py` 四組重現。限制：`step2/HEAD.txt` 寫的是「`1c9fb9e2a`＋未提交」，和 `496e4eae0` 是否相同無法驗證；`d5d5fecb0` 之後只改測試、文件與突變表，產品碼不變。
- 設計審查（Opus／high，`8c51177d9..d5d5fecb0`）：Engine 沒有改動；機制沒有分散（「目前的武器」一個出口、片段序號一個來源）；`Wielded.state` 是最小的接合（比過：時序全放玩家身上會繼承上一把的冷卻；給預設武器開實體＝使用者否決過的「一直在身上的物品」）。處置：
  - 應改：第一人稱的往下找。採用一半：時間段改成「開始 ≤ 現在 ＜ 結束」、一幀裡跳過的事件全部記下（修訂 15，新測試 `[pvp-viewmodel-span-ahead]`、`[pvp-viewmodel-abandoned-every]`，新突變 `pvp-vm-span-start-unread`、`pvp-vm-abandoned-first-only`）。「缺列一律回 `Idle`」沒有採用（理由見修訂 15）。
  - 可考慮（留給主會話）：拿掉 `HeldWeapon`（只剩測試在用，回傳 0 有兩個意思）；`RoleClipsJson.hpp` 移到 `include/`；第 8.2 節加 RC「`defaultWeapon` 改成每個角色一把」。
- 純粹的 Code Review（Fable／high，只給 git 範圍）：沒有會立刻造成錯誤結果的 bug。處置：
  - 已改：第 3 項 (b) 的「只記第一個」（同上）；第 7 項的測試名「alternating」與行為不符（改成「one of two punches」）。
  - 不改（使用者已定）：第 3 項「改成載入時列出」——使用者定的是「送出的事件沒有對應實現」才算遺棄（B），載入時列出會連從不送出的事件也記；第 7 項「挑法寫死成 hash」——使用者定的隨機（D4，修訂 7／8）。
  - 留給主會話：第 1 項 `FinalWeaponRules(…, 0, …)`＝預設武器和 `HeldWeapon` 的 0 撞在一起（拿掉 `HeldWeapon` 可解，和設計審查同一件）；第 2 項「切到預設武器」的輸入現在走不到——第 3 步 `select 255` 的範圍；第 5 項 `defaultWeapon` 改 `optional`（每個角色一定要有預設武器變成作者的選擇；動到 A4 的形狀）；第 11 項空手撿槍是瞬間換手、不經拳頭的收起與槍的拔出（I2 的寫法，拳頭現在有收拔時間）。
  - 可考慮（結構，不影響行為）：第 4 項 B 玩家生成的工廠函式（測試五處手工組玩家）；第 6 項第一人稱與第三人稱的 `Shoot` 段數沒有對齊檢查（第 4 步交片段時一起看）；第 8 項 `LoadViewmodel` 拆小、`std::optional<ReloadCue>`；第 9 項 `Wielded::state` 改名；第 10 項測試裡寫死的出貨索引。

### 第 3 步＋修訂 18 的第 5、6 步（範圍 `088ae1e89..1964d7b45`）

- 改判定的檢證（Opus／high）：五列沒有不成立的；第 2 列需更正（突變列太寬、「實際送出」寫過頭、第二個放寬面沒寫由誰守）、第 1、5 列補寫，漏列兩處（`SoundCuesTests.cpp` 的版本字串跟著改）。上表已照它更正。表外：K3′ 讓沒改過的 `InventoryTests.cpp` 重生測試的 setup（`->slot = 0`）變成「正在換到 1 號」，`[pvp-respawn-active]` 分辨不出重生有沒有重設——已把 setup 改回 `= ActiveItem::Holding(0)`（原意）。A/B：`before3`／`head4` 的 `shasum -c` 全 OK，`ab.py` 四組重現。限制：`head4/HEAD.txt` 寫的是「`088ae1e89`＋未提交」，和 `1964d7b45` 是否相同無法驗證（`1964d7b45` 就是那份未提交的改動提交的結果）。
- 設計審查（Opus／high）：符合宣告第 4.8、4.9、4.9.1、13 節，偏離都已寫；分層、預測與回滾合理；沒有 blocker。對照：Bevy `bevy_input/src/button_input.rs:125`、`:157`、`:188`、`:207`（只有 pressed／just_pressed／just_released，按住多久由使用方判）；Unity Netcode `Runtime/Command/IInputComponentData.cs:34-54`（`InputEvent` 由 Client 取樣、server 只收一次）；宣告引的 Doom 3 `Actor.cpp:685-688` 核對無誤。處置：
  - 已改（should 1）：開槍聲的 gain＝cue 的 gains × 武器的 gain，兩邊上限都 4，乘起來最大 16，超過 Engine 混音器的 `kMaxGain` 8，合法資料會 assert（`Mixer.cpp:250`）。加 `present::Scaled`（每邊上限 4，和 `SpatialGains` 同一個上限），新測試 `[sound-scaled]`、`[sound-scaled-at-most]`，新突變 `pvp-shot-gain-unbounded`。
  - 已改（should 2 的測試部分）：撿起時正在換（`!Changing()` 那一支）補測試 `[ws-pickup-changing]`、突變 `pvp-pickup-changing-replaced`。
  - 留給主會話（should 2 的語意）：收槍之後撿起武器會直接拿上手（`slot == 0` 現在也可能是「有槍、主動收了」），而且 `Holding(plan.slot)` 把拳頭還在拔的 `readyTick` 歸零。照宣告第 13.1 節 #9 做的，宣告沒討論這個語意。
  - 留給主會話（should 3）：`shoot` 沿用 `ParseEventSound`，`sync_seconds` 必填但沒人讀；宣告第 4.8 節寫「寫 0＝在開槍那一刻」。純粹的 Code Review 第 5 項同一件。
  - 已改（nit 2）：拿掉 `HeldChange::target`（正式程式只讀 `changing`）。突變 `pvp-k3-anim-target`、`pvp-k3-sound-target`（「讀 `target != 0`」）因此寫不出來，從突變表刪掉。
  - 記下不改：nit 1 別人同一 tick 出拳又撿槍，那一拳播成槍聲（Client 讀「當下」手上的武器；要修得讓開槍紀錄帶武器，動 codec 與 hash）；nit 3 門檻的浮點比較，`[pvp-holster-held]` 的 11.4−11.0 剛好往上捨入（IEEE 下是確定的，不會不穩；實際行為最多晚一幀）；nit 4 同一 step 數字鍵被收槍蓋掉（修訂 17 第 4 點已定）。
- 純粹的 Code Review（Fable／high，只給 git 範圍）：沒有擋合併的邏輯錯誤。處置：
  - 已改：第 3 項 `HeldChange::target`（同上）；第 4 項拾取的測試缺口（同上）；第 6 項 `ControlsFrame::holster` 改名 `holsterHeld`（同檔的按住狀態都叫 `xHeld`）；第 7 項 `ParseControlsSettings` 的版本改成具名的 `kControlsVersion`；第 9 項 `DefaultRules` 放回匿名 namespace。
  - 不改（已定的決定）：第 1 項把開槍的「怎麼被聽到」拆成另一個型別、從 `SoundCue` 拿掉兩個開槍 cue（修訂 18 主會話判 A：開槍 cue 只剩 volume 與距離）；第 2 項收槍改走 `select` 或 `PressKey`（宣告第 4.9.1 節：`PlayerInput` 不改、`select = 255`）；第 3 項 `ActiveItem` 改 `optional` 或階段 enum（使用者定 K3′）；第 7 項 `PlayerInput` 的 codec 沒跟著 255 的意思升版（宣告第 4.9 節：欄位與 codec 不改；改前沒有任何輸入送 255）。
  - 留給主會話：第 4 項的語意、第 5 項的 `sync_seconds`（同設計審查 should 2、3）；第 5 項「兩個聲音一個用空 clip、一個用 `optional`」（換彈聲是 G2，音效卡的範圍）。
  - 可考慮（結構）：第 6 項長按抽成 `HoldGesture` 值型別；第 7 項收槍鍵 `F` 寫死（其他鍵也寫死，既有）；第 8 項 `LoadPresentation` 的讀檔區塊重複、`ClientWorld.cpp` 的尺寸；第 9 項測試釘出貨值、`Changed()` 靠字串。
- 修訂 19（主會話判 A，HANDOFF `v8-arch-gyo2-sound-groups-absent`）：`LoadViewmodel` 在 sound settings 沒有任何群組時跳過 `magazine_in`、`shoot` 的聲音，每個記一次 Warning；群組有寫但沒有那個名字，照舊拒絕（`ParseEventSound` 不動）。本分支走不到這個狀態（`ParseSoundSettings` 要每個帶 clip 的 cue 都有群組），端到端的測試由後合併的一方補：本批後合併就在 merge #435 時用只寫版本的 `sfx.json` 補 `[pvp-sound-groups-absent]`。

## 判定的結果

- Linux（容器，`ci-linux`）：`ctest -R '^object_fps_pvp' -L cpu` 10/10 通過；`build.assembly` 等 2/2 通過。三平台 L1 還沒 dispatch（第 6 步）。
- 突變（D184，只跑相關的）：第 0～2 步 25/25 killed（新 11、find 在改動範圍或殺它的測試被改 14；`pvp-default-weapon-unused` 第一次 wrong_failure，斷言補 tag 後 killed）。修訂 13 16/16 killed（新 8、受影響 8；`pvp-viewmodel-arms-not-drawn` 的 replace 在拳頭沒有模型時越界，改成 `std::min(1, size)` 後 killed）。
- 補測試後的突變（新 2 個）：`pvp-shot-clip-one-end`（序號改雜湊一端自己才有的值）、`pvp-punch-pose-unjudged`（Match 擺 hitbox 時當作沒出拳）都 killed。試過的第 3 個 `pvp-punch-timing-no-rollback`（`WeaponTiming` 改不回滾）：Product 啟動就被 authority 拒絕（`AU-E6: System 'MovePlayers' runs in a resimulated schedule and writes decision data 'WeaponTiming', which neither rolls back nor is Derived`），不是能跑的程式，由 Engine 的檢查守；不放進突變表。
- 補測試後 `object_fps_pvp` cpu 10/10 通過。
- 第 6 步的修正後：`object_fps_pvp` cpu 10/10 通過；第一人稱相關的突變 11/11 killed（新 2：`pvp-vm-span-start-unread`、`pvp-vm-abandoned-first-only`；find 在改動範圍或殺它的測試被改 9）。
- 修訂 16：`object_fps_pvp`／asset／`build.assembly` 的 cpu 測試 20/20 通過（容器 `ci-linux`）。突變 17/17 killed（新 7：`pvp-vm-seconds-*`；殺它的測試被改或輸入的出貨資料變了 10：`pvp-viewmodel-{copy,arms-share-pose,arms-not-drawn,idle-clamped,unturned,anchor-ignored}`、`pvp-model-texture-ignored`、`pvp-ws-hide-not-stretched`、`pvp-vm-anchor-not-rest`、`pvp-vm-events-required`）。突變表 706 個。
- 第 3 步＋修訂 18：`object_fps_pvp`／asset／`build.assembly` 的 cpu 測試 20/20 通過（容器 `ci-linux`）。全量 `ctest` 另有失敗，都是容器環境：`build.ci`（容器裡沒有 `.git`、Go 測試）與 GPU 標籤的測試（沒有顯示裝置）；和本批無關，L1 會跑。
  - 突變（D184）48 個：新 23（`pvp-k3-*` 9、`pvp-holster-*` 10、`pvp-controls-hold-unread`、`pvp-shot-sound-first-weapon`、`pvp-shot-sound-unread`、`pvp-shot-cue-clip-accepted`），find 在改動範圍或殺它的測試被改 25。第一輪 45 killed、1 survived、2 stale。
  - survived `pvp-holster-uncaptured`：測試在拿到指標前呼叫了 `Take()`，`Take()` 會清掉 pending 的 press，突變留下的收槍 press 在 Tab 之前就被清掉。改測試：沒拿到指標時按住、Tab 拿指標、仍按住，中間不 `Take()`；之後的 `Take()` 不得有收槍。重跑 killed。
  - stale `pvp-ws-empty-slot-taken`、`pvp-ws-select-two-slots`：`SwitchWeapons` 改讀 `wanted` 後 find 對不上；改寫 find（突變的意思不變）後重跑都 killed。
  - 結果 48/48 killed；突變表 752 個（合併 `origin/gyo2` 後 729＋新 23）。
- 合併 `origin/gyo2` `21c89602b`（#415 I4-net，只改 engine/net；merge commit `c527bbddb`，沒有衝突）後：`object_fps_pvp`／asset／net／`build.assembly` 的 cpu 測試 42/42 通過。
- 第 6 步的修正＋修訂 19 後：cpu 測試 20/20 通過。突變（D184）12/12 killed：新 3（`pvp-shot-gain-unbounded`、`pvp-pickup-changing-replaced`、`pvp-cue-empty-clip-accepted`）；find 改了 2（`pvp-k3-held-change-never`；`pvp-interact-press-repeats`——第 3 步在 `ClearPresses` 加了 `holster`，它的 find 從那時起對不上、第一輪沒選到，這次全表掃 stale 才發現）；殺它的測試被改或 find 在改動附近 7。全表掃過：沒有其他 stale。刪 2（`pvp-k3-anim-target`、`pvp-k3-sound-target`，理由在第 6 步）。突變表 753 個。修訂 19 的跳過沒有突變（本分支走不到）。
- A/B（第 9.5 節）：改前＝`8c51177d9`（merge origin/gyo2 `f346f140f`），改後＝第 0～2 步＋修訂 13。`--team-rules survival` × `pvp_corners_v1`、`pvp_training_v1` × 一般／`--report`，四組都 `ab.py` exit 0：
  - `res`、`input`、`coverage` 行逐行相同（corners 31435 行、training 19735 行）。
  - 改後每個 `own` 行都是 `timing=0,0`（corners 6052 行、training 3712 行）：整場沒有人用到預設武器。
  - 不同的只有每步的權威 digest（`lone`／`fall`／`land`／`local`／`net` 的 `d=`）與 `rest` 行：玩家身上多了 `WeaponTiming`。corners 4962 行、training 3402 行。
  - `--report` 的 `report` 行（protocol hash、DatasetReport）**沒有不同**：`WeaponTiming` 早已登記，元件集合沒變。`rulesDigest`／`characterDigest` 不在 report 裡，由上面的測試守。
  - 證據：主 checkout `build/evidence/gyo2-unarmed-punch/ab/{before,step2}/`（含 `HEAD.txt`、`SHA256SUMS`）、比法 `ab/ab.py`。
  - 合併 `origin/gyo2`（`cd4a27886`）後重做一次：改前＝`cd4a27886`（`ab/before2/`），改後＝`68b68d204`（`ab/head2/`）。四組 `ab.py` 都 exit 0；結果同上（`res`／`input`／`coverage` 逐行相同，corners 31435 行、training 19735 行；`own` 全是 `timing=0,0`，corners 6052 行、training 3712 行；`report` 行沒有不同）。
  - 修訂 16 後（`ab/head3/`）：四個輸出和 `head2` 的 SHA-256 逐一相同（第一人稱的改動只在 Client 的呈現，catalog 多的四列不進 core script 的輸出）。
  - 第 3 步＋修訂 18：改前＝`088ae1e89`（merge `origin/gyo2` `44a696b4a`，第 3 步之前；`ab/before3/`，容器 `/work/base3` 另建），改後＝同一 HEAD＋本批未提交的改動（`ab/head4/`）。四組 `ab.py` 都 exit 0：`res`／`input`／`coverage` 逐行相同（corners 31435 行、training 19735 行）；`own` 全是 `timing=0,0`（corners 6052 行、training 3712 行）。
    - 不同的：每步的權威 digest 與 `rest` 行（corners 4962 行、training 3402 行）——核心 PvP 的場次 `ActiveItem` 從 `{1, 0, 0, 0}` 變成 `{1, 1, 0, 0}`（宣告第 13.2 節預期的）。`report` 行只有 `match`／`client` 的 `c ActiveItem v2 → v3` 與跟著變的 protocol hash（`883f05dd7fb10cda` → `7407a9eff20b8cb5`），各 4 行；第 9.5 節允許。
    - 和 `before2` 比也 exit 0；`report` 行另有 `PlayerCombat v3 → v4`，是合併 `origin/gyo2` 帶進來的，不是本批（所以另建 `before3`）。

## 和宣告不同的地方

1. **停止條件 7**：第 9.6 節以外改了既有測試的期望值——`[ws-empty-hand]`、`[tp-pickup-set]`、撿起測試的子彈守恆、`[pvp-weapon-table-read]`、`[tp-pool-shared]`、`[pvp-character-version]`。都是 A4（空手＝拳頭、武器表多一把）的直接後果。停下回報後**主會話確認繼續**（2026-12-04），條件是逐條寫改判定的檢證（上面的表）。
2. 玩家身上的 `WeaponTiming` **公開複製**（宣告原寫私人；主會話判 A，HANDOFF `v8-arch-gyo2-unarmed-weapon-timing-public`，宣告修訂 14）。
   - 查證：Engine 的 `privateComponent` 是整個型別的開關（`engine/net/Replication.hpp` `ComponentEntry::privateComponent`；看得到的由 `PeerVisibility::ShowPrivate<T>(entity)` 逐實體開）。物品上的 `WeaponTiming` 本來就公開（第三人稱的換彈動畫、Match 擺 hitbox 讀 `ReloadOf`；既有的 `[pvp-item-timing-public]`）。沒有呈現或判定要讀別人預設武器的時序：`ReloadOf` 對沒有彈匣的武器回空，第三人稱出拳讀 `lastShotTick`。公開也不多洩漏：預設武器一定沒有彈匣（`reloadEndTick` 恆 0），`nextShotTick`＝公開的 `lastShotTick`＋規則的冷卻。頻寬：每一拳每個 Peer 多一筆 16 B 差分。rollback digest：不變（`authority.Component<WeaponTiming>` 本來就在；私人只影響 Client 收不收得到）。
   - 比過的：B 型別改私人、`ShowPlayers` 對每個 Peer 開全部物品的時序（約 10 行，每幀 O(Peer×物品)；物品那份變成「私人但人人看得到」，動到 I1 已合併的物品複製）。C 另立玩家專用的私人型別（`Wielded.state` 統一讀 `WeaponTiming` 的路拆成兩條，`UseWeapons`、`Die`、重生、`AnimatePlayers`、`JudgeShots` 都要分）。
   - 選 A 的理由：私人藏不住任何東西；B、C 只是為了對應宣告字面加結構。
3. 聲音看武器（第 4.8 節）延到 #427 合併後；合併後照主會話判的 A 做（修訂 18）。開槍 cue 也不帶 `group`（卡片自判：武器的 `shoot` 已有 group，兩邊都有就有一邊沒人讀）。
4. 角色資料是 version 5（宣告寫 4：I1 合併時已經是 4）；`characterDigest` tag `character/6`。
5. `default_weapon` 在 `LoadGameContent` 解析成索引（宣告沒寫在哪一層）。
6. 第一人稱定義的模型、`anchor_node`、事件檔、聲音檔都改成選填（拳頭沒有模型，決定 D）；`[pvp-weapon-viewmodel-required]` 不變。
7. client 的握持等迴圈只走有模型／有 `world` 檔的武器。
8. `viewmodel.animset.json` version 1 → 2；不認得的事件名照收（作者自己加的事件，Bevy 的 node 名一樣不限定；主會話同意）。這種列沒有系統送出，不會被查、不記 log；記 log 的是「送出了、表裡沒有那一列」的事件，每個（武器, 事件）一次。
9. 武器表的順序：Nailer（0）、AK（1）、拳頭（2）；`HoldingOf(拳頭)`＝3。
10. 修訂 16 的錨點用 `Armature`（宣告第 4.7 節原寫 `main_j` 或 `RightHand1`）：交付的片段的根骨頭帶補償，用 `main_j` 會抵消它（宣告第 14.8 節）。
11. 修訂 16 的檔名、動作名照交付的（第 4.7.1 節的規格寫 `Fists_FPS_*`、`Armature|*`）；手臂模型 `Punch_Arms_FPS.fbx` 是規格沒有的，放 `characters/player/arms/models/`（共用現有貼圖）。
12. 主會話的指示寫「修訂 14」：14、15 已用掉，寫成修訂 16。
13. 第 3 步的實作細節（宣告修訂 17 第 1～6 點）：`ActiveItem::Changing()` 一個讀法；撿起時整個換成 `Holding(plan.slot)`（`readyTick` 歸零）；目標格空了 `target = slot`、補 `[ws-target-gone]`；長按 F 經 `StepInput::holster` 交給 Sim World 才寫成 255，同一 step 收槍優先；`Controls` 沒有預設建構；#384 的 `[ws-one-weapon]`、`[ws-ignore]` 拿掉 `255`。
14. 宣告第 9.7 節「收槍的 `select 255` 在 Client 預測、被修正時 `ActiveItem` 回到 Match 的值」沒有另寫測試（理由在「測試」一節末）。
15. 修訂 19（sfx 沒有 groups）沒有端到端測試：本分支走不到「沒有群組」的狀態，要等 #435；本批後合併就在 merge #435 時補 `[pvp-sound-groups-absent]`。

## 寫死必填審查的通知（主會話 2026-12-04，報告：主 checkout `build/evidence/gyo2-required-assets-review/report-2026-12-04.zh-Hant.md`）

審查的基準是 `origin/gyo2` `71fe5b46d`，不含本 PR。落在本 PR 範圍的四處：

- G1（每把武器都要 anim_events、Reload 要有 `magazine_in`）、G2（event_sounds 要有 `magazine_in`）：**修訂 13 已改**。沒有 `Reload` 列、沒有 `animation_events_asset_id`、片段上沒有 `magazine_in`、沒有 `event_sounds_asset_id`、聲音檔沒有 `magazine_in`，都是不播換彈聲（`LoadViewmodel`）。守的判定：`[pvp-viewmodel-no-reload-sound]`（出貨的拳頭、沒有 `Reload` 列的 Nailer）；突變 `pvp-vm-events-required`。「有事件檔但片段上沒有 `magazine_in`」「聲音檔沒有 `magazine_in`」這兩條路沒有直接的判定。檔有寫卻寫錯（版本、欄位型別）仍是錯誤。
- G11（anchor 取 `Idle` 第 0 幀）：**修訂 13 已改**。沒有 `Idle` 列時取第一個模型的 rest pose（`[pvp-viewmodel-anchor-rest]`、突變 `pvp-vm-anchor-not-rest`）。
- G3（`weapon.json` 的 `viewmodel` 必填，Match 也讀）：**沒有改**。修訂 13 明定它不變（第 14.3 節「不變」）；本 PR 的拳頭也有 viewmodel。改成選填要動 `ParseWeapon`、`LoadPresentation`（沒有 viewmodel 的武器＝不畫第一人稱），並改 `[pvp-weapon-viewmodel-required]`（改判定）。這是範圍的擴大，本 PR 不併入，交主會話決定放哪裡。
