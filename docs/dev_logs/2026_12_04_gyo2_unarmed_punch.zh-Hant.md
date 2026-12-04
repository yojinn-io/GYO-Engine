# 2026-12-04 空手揮拳 第 0～2 步、第一人稱事件表與拳頭的第一人稱片段（`v8-arch-gyo2-unarmed-punch`）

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
- 聲音看武器（宣告第 4.8 節）**延到 #427 合併後**：#427 改寫 `PlaySounds`，先做會整段衝突。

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
- 沒寫的：聲音的兩條（跟第 4.8 節一起延後）；對手看不到你身上的 `WeaponTiming`（等主會話判公開／私人）。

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
| 宣告第 9.6 節「`select == 255` 換到預設武器」（檢證者補列） | — | 本範圍沒有做：屬第 3 步（K3′，等 #427），`SwitchTests.cpp:390-397` 仍是 255 不理 | — | — | — |
| `[pvp-viewmodel-abandoned]` 的寫法（本批新的測試，第 6 步後改） | 跳過的事件被記下 | `pick.abandoned == X` → `Abandons(pick, X)`（一幀裡跳過的事件改成全部記下，修訂 15） | 加 `[pvp-viewmodel-abandoned-every]`（沒有任何列時 `Shoot`、`Draw`、`Idle` 都在；拳頭的端到端多驗 `Idle` 記一次）、`[pvp-viewmodel-span-ahead]` | 同一 TEST_CASE | `ClientTests.cpp` |
| 拳頭的端到端（`ClientTests.cpp`，`…the fists have no first-person clip yet…` 改名 `…the fists' first person: their arms drawn, Idle and the punches played…`；修訂 16，宣告第 14.5 節） | 沒有列的事件被遺棄、每個（武器, 事件）只記一次；揮拳的時序照規則 | 「`Shoot`、`Idle` 各記一次」「沒有第一人稱模型上鏡頭的層」（`[pvp-viewmodel-no-model]`）不再成立：片段交了，決定 D 的過渡結束 | `Shoot`、`Idle` 一行都不記（`[pvp-fists-fp-rows]`）；拳頭手臂的每個零件上層（`[pvp-fists-fp-arms-drawn]`）；槍與槍的手臂的零件都不在（`[ws-viewmodel-hidden]`） | 遺棄與記一次：同一測試的 `Draw`（`[pvp-viewmodel-abandoned-once]`）與合成的事件表測試；「排在後面的 `Idle` 沒有列也記」原本兩處守，現在只剩合成測試（沒有任何列的定義，`[pvp-viewmodel-abandoned-every]`；突變 `pvp-vm-abandoned-first-only` 本來就由它殺） | `tests/object_fps_pvp/client/ClientTests.cpp` |
| 讀表（`…a weapon's first-person table reads any of its rows…`，標題加 `seconds`；修訂 16） | 每一列、模型、`anchor_node` 都選填；出貨的拳頭照資料讀 | 「出貨的拳頭沒有模型、空表」（`[pvp-viewmodel-no-model]`、`[pvp-viewmodel-empty-table]` 掛在出貨的拳頭上）不再成立 | 出貨的拳頭逐列查：一個模型、`Idle` 沒有秒數、兩拳各 0.5 s、沒有 `Reload`／`Draw`／`Hide`（`[pvp-fists-fp-rows]`、`[pvp-viewmodel-seconds-*]`） | 「沒有模型、空表的定義讀得進來」改由同一 TEST_CASE 在複製的內容寫一份沒有模型、空表的拳頭來守（同兩個 tag） | 同上 |
| 「每把有模型的武器」的測試（`drawn from their own models`、`arms follow the weapon's clip files`、`a change of weapons plays Hide, then Draw`；修訂 16） | 有模型的武器每個模型都照片段綁好、會動、畫出來；換槍播 `Hide` 再 `Draw` | 「有模型的武器剛好兩個模型（槍＋手臂）」→ 一或兩個（拳頭只有手臂）；手臂從「每把武器同一個」變成集合；換槍測試跳過沒有 `Hide`／`Draw` 列的武器（原本跳過沒有模型的） | 換槍測試要求至少兩把槍被測到（`played >= 2`）；兩個以上的手臂模型各自的零件數都要對 | 綁定與會動：`[pvp-viewmodel-as-clip]`、`[pvp-viewmodel-clip-moves]` 現在也走拳頭的三段（只有一個模型時逐個模型查）；槍與手臂共用節點同位置（`[pvp-viewmodel-arms]`）只在兩個模型時有意義，照舊對兩把槍查；拳頭沒有 `Hide`／`Draw` 時換槍的畫面由合成測試 `[pvp-viewmodel-abandoned-next]`、`[pvp-viewmodel-span-ahead]` 守 | 同上 |
| 刪除或合併的測試 | 沒有（第一列是同一個 TEST_CASE 改寫；`PickupTests` 一個改名、`InventoryRulesTests` 的拳頭測試名「alternating」改成「one of two」） | | | | |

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

## 判定的結果

- Linux（容器，`ci-linux`）：`ctest -R '^object_fps_pvp' -L cpu` 10/10 通過；`build.assembly` 等 2/2 通過。三平台 L1 還沒 dispatch（第 6 步）。
- 突變（D184，只跑相關的）：第 0～2 步 25/25 killed（新 11、find 在改動範圍或殺它的測試被改 14；`pvp-default-weapon-unused` 第一次 wrong_failure，斷言補 tag 後 killed）。修訂 13 16/16 killed（新 8、受影響 8；`pvp-viewmodel-arms-not-drawn` 的 replace 在拳頭沒有模型時越界，改成 `std::min(1, size)` 後 killed）。
- 補測試後的突變（新 2 個）：`pvp-shot-clip-one-end`（序號改雜湊一端自己才有的值）、`pvp-punch-pose-unjudged`（Match 擺 hitbox 時當作沒出拳）都 killed。試過的第 3 個 `pvp-punch-timing-no-rollback`（`WeaponTiming` 改不回滾）：Product 啟動就被 authority 拒絕（`AU-E6: System 'MovePlayers' runs in a resimulated schedule and writes decision data 'WeaponTiming', which neither rolls back nor is Derived`），不是能跑的程式，由 Engine 的檢查守；不放進突變表。
- 補測試後 `object_fps_pvp` cpu 10/10 通過。
- 第 6 步的修正後：`object_fps_pvp` cpu 10/10 通過；第一人稱相關的突變 11/11 killed（新 2：`pvp-vm-span-start-unread`、`pvp-vm-abandoned-first-only`；find 在改動範圍或殺它的測試被改 9）。
- 修訂 16：`object_fps_pvp`／asset／`build.assembly` 的 cpu 測試 20/20 通過（容器 `ci-linux`）。突變 17/17 killed（新 7：`pvp-vm-seconds-*`；殺它的測試被改或輸入的出貨資料變了 10：`pvp-viewmodel-{copy,arms-share-pose,arms-not-drawn,idle-clamped,unturned,anchor-ignored}`、`pvp-model-texture-ignored`、`pvp-ws-hide-not-stretched`、`pvp-vm-anchor-not-rest`、`pvp-vm-events-required`）。突變表 706 個。
- A/B（第 9.5 節）：改前＝`8c51177d9`（merge origin/gyo2 `f346f140f`），改後＝第 0～2 步＋修訂 13。`--team-rules survival` × `pvp_corners_v1`、`pvp_training_v1` × 一般／`--report`，四組都 `ab.py` exit 0：
  - `res`、`input`、`coverage` 行逐行相同（corners 31435 行、training 19735 行）。
  - 改後每個 `own` 行都是 `timing=0,0`（corners 6052 行、training 3712 行）：整場沒有人用到預設武器。
  - 不同的只有每步的權威 digest（`lone`／`fall`／`land`／`local`／`net` 的 `d=`）與 `rest` 行：玩家身上多了 `WeaponTiming`。corners 4962 行、training 3402 行。
  - `--report` 的 `report` 行（protocol hash、DatasetReport）**沒有不同**：`WeaponTiming` 早已登記，元件集合沒變。`rulesDigest`／`characterDigest` 不在 report 裡，由上面的測試守。
  - 證據：主 checkout `build/evidence/gyo2-unarmed-punch/ab/{before,step2}/`（含 `HEAD.txt`、`SHA256SUMS`）、比法 `ab/ab.py`。
  - 合併 `origin/gyo2`（`cd4a27886`）後重做一次：改前＝`cd4a27886`（`ab/before2/`），改後＝`68b68d204`（`ab/head2/`）。四組 `ab.py` 都 exit 0；結果同上（`res`／`input`／`coverage` 逐行相同，corners 31435 行、training 19735 行；`own` 全是 `timing=0,0`，corners 6052 行、training 3712 行；`report` 行沒有不同）。
  - 修訂 16 後（`ab/head3/`）：四個輸出和 `head2` 的 SHA-256 逐一相同（第一人稱的改動只在 Client 的呈現，catalog 多的四列不進 core script 的輸出）。

## 和宣告不同的地方

1. **停止條件 7**：第 9.6 節以外改了既有測試的期望值——`[ws-empty-hand]`、`[tp-pickup-set]`、撿起測試的子彈守恆、`[pvp-weapon-table-read]`、`[tp-pool-shared]`、`[pvp-character-version]`。都是 A4（空手＝拳頭、武器表多一把）的直接後果。停下回報後**主會話確認繼續**（2026-12-04），條件是逐條寫改判定的檢證（上面的表）。
2. 玩家身上的 `WeaponTiming` **公開複製**（宣告原寫私人；主會話判 A，HANDOFF `v8-arch-gyo2-unarmed-weapon-timing-public`，宣告修訂 14）。
   - 查證：Engine 的 `privateComponent` 是整個型別的開關（`engine/net/Replication.hpp` `ComponentEntry::privateComponent`；看得到的由 `PeerVisibility::ShowPrivate<T>(entity)` 逐實體開）。物品上的 `WeaponTiming` 本來就公開（第三人稱的換彈動畫、Match 擺 hitbox 讀 `ReloadOf`；既有的 `[pvp-item-timing-public]`）。沒有呈現或判定要讀別人預設武器的時序：`ReloadOf` 對沒有彈匣的武器回空，第三人稱出拳讀 `lastShotTick`。公開也不多洩漏：預設武器一定沒有彈匣（`reloadEndTick` 恆 0），`nextShotTick`＝公開的 `lastShotTick`＋規則的冷卻。頻寬：每一拳每個 Peer 多一筆 16 B 差分。rollback digest：不變（`authority.Component<WeaponTiming>` 本來就在；私人只影響 Client 收不收得到）。
   - 比過的：B 型別改私人、`ShowPlayers` 對每個 Peer 開全部物品的時序（約 10 行，每幀 O(Peer×物品)；物品那份變成「私人但人人看得到」，動到 I1 已合併的物品複製）。C 另立玩家專用的私人型別（`Wielded.state` 統一讀 `WeaponTiming` 的路拆成兩條，`UseWeapons`、`Die`、重生、`AnimatePlayers`、`JudgeShots` 都要分）。
   - 選 A 的理由：私人藏不住任何東西；B、C 只是為了對應宣告字面加結構。
3. 聲音看武器（第 4.8 節）延到 #427 合併後。
4. 角色資料是 version 5（宣告寫 4：I1 合併時已經是 4）；`characterDigest` tag `character/6`。
5. `default_weapon` 在 `LoadGameContent` 解析成索引（宣告沒寫在哪一層）。
6. 第一人稱定義的模型、`anchor_node`、事件檔、聲音檔都改成選填（拳頭沒有模型，決定 D）；`[pvp-weapon-viewmodel-required]` 不變。
7. client 的握持等迴圈只走有模型／有 `world` 檔的武器。
8. `viewmodel.animset.json` version 1 → 2；不認得的事件名照收（作者自己加的事件，Bevy 的 node 名一樣不限定；主會話同意）。這種列沒有系統送出，不會被查、不記 log；記 log 的是「送出了、表裡沒有那一列」的事件，每個（武器, 事件）一次。
9. 武器表的順序：Nailer（0）、AK（1）、拳頭（2）；`HoldingOf(拳頭)`＝3。
10. 修訂 16 的錨點用 `Armature`（宣告第 4.7 節原寫 `main_j` 或 `RightHand1`）：交付的片段的根骨頭帶補償，用 `main_j` 會抵消它（宣告第 14.8 節）。
11. 修訂 16 的檔名、動作名照交付的（第 4.7.1 節的規格寫 `Fists_FPS_*`、`Armature|*`）；手臂模型 `Punch_Arms_FPS.fbx` 是規格沒有的，放 `characters/player/arms/models/`（共用現有貼圖）。
12. 主會話的指示寫「修訂 14」：14、15 已用掉，寫成修訂 16。

## 寫死必填審查的通知（主會話 2026-12-04，報告：主 checkout `build/evidence/gyo2-required-assets-review/report-2026-12-04.zh-Hant.md`）

審查的基準是 `origin/gyo2` `71fe5b46d`，不含本 PR。落在本 PR 範圍的四處：

- G1（每把武器都要 anim_events、Reload 要有 `magazine_in`）、G2（event_sounds 要有 `magazine_in`）：**修訂 13 已改**。沒有 `Reload` 列、沒有 `animation_events_asset_id`、片段上沒有 `magazine_in`、沒有 `event_sounds_asset_id`、聲音檔沒有 `magazine_in`，都是不播換彈聲（`LoadViewmodel`）。守的判定：`[pvp-viewmodel-no-reload-sound]`（出貨的拳頭、沒有 `Reload` 列的 Nailer）；突變 `pvp-vm-events-required`。「有事件檔但片段上沒有 `magazine_in`」「聲音檔沒有 `magazine_in`」這兩條路沒有直接的判定。檔有寫卻寫錯（版本、欄位型別）仍是錯誤。
- G11（anchor 取 `Idle` 第 0 幀）：**修訂 13 已改**。沒有 `Idle` 列時取第一個模型的 rest pose（`[pvp-viewmodel-anchor-rest]`、突變 `pvp-vm-anchor-not-rest`）。
- G3（`weapon.json` 的 `viewmodel` 必填，Match 也讀）：**沒有改**。修訂 13 明定它不變（第 14.3 節「不變」）；本 PR 的拳頭也有 viewmodel。改成選填要動 `ParseWeapon`、`LoadPresentation`（沒有 viewmodel 的武器＝不畫第一人稱），並改 `[pvp-weapon-viewmodel-required]`（改判定）。這是範圍的擴大，本 PR 不併入，交主會話決定放哪裡。
