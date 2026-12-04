# 2026-12-04 空手揮拳 第 0～2 步與第一人稱事件表（`v8-arch-gyo2-unarmed-punch`）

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

## 測試

新增（TEST_CASE 名）：

- `PvP weapons: the shipped fists read…`：出貨的拳頭沒有彈匣、15／30 點、1.5 m、0.5 s、非自動、第三人稱 `shoot` 兩段、沒有 `world`。
- `world: a character's default weapon is read from its file…`：少 `default_weapon`、不在表裡、有彈匣都不讀；換成另一把（臨時 content 的 knife）就用那一把的射程；`characterDigest` 跟著變。
- `world: an empty-handed player fires its default weapon…`：`WieldedOf` 回拳頭（`item` 0、`state`＝玩家）；開一拳、冷卻內不出、冷卻後再出；按 R 不換彈；1.5 m 內打到 15 點、外面打不到。
- `world: the shot's clip is a hash of the user and its shots…`、`…picks an animation only…`：序號只由 `userId`、`shots` 決定；兩段都會出現；不同人不一定同段；兩段的 `ShotRecord`、下一拳、傷害相同。
- 重生：預設武器的 `WeaponTiming` 歸零（`[pvp-respawn-timing]`）。
- `client: the first person plays an event's clip; an event without one is abandoned…`、`…an abandoned event is told once…`、`…a weapon's first-person table reads any of its rows…`、`…the fists have no first-person clip yet…`（第 14.5 節，含決定 D 的端到端）。
- `CorePvpScript` 多印每個玩家的 `own … timing=`（A/B 用）。

**第 9.7 節列了、本次還沒寫的**（第 1、2 步的範圍）：判定的邊界（中間有牆、打頭照被打的人的倍率與 30 點封頂、打死走 `Die`、打到 `Shootable` 寫 `World`）；拳頭各欄改一個時 `rulesDigest` 跟著變；第三人稱的 Match 與 Client 同一拳同一段、回滾重播後不變、揮拳中 hitbox 照出拳姿勢；`network` 標籤的複製與回滾（Client 預測揮拳被修正時 `WeaponTiming` 回到 Match 的值）。聲音的兩條跟第 4.8 節一起延後。

## 改判定的檢證

宣告第 9.6 節、第 14.5 節列的，加上動工時才看到的（標「自判」）。檢證者（Opus／high）照實際資料確認在第 5 步。

| 判定（tag） | 守的性質 | 緩的面 | 締的面 | 緩的部分誰繼續守 | 證據 |
|---|---|---|---|---|---|
| `world: an empty-handed player fires nothing`（`[pvp-empty-handed-no-shot]`）→ 同檔改寫成 `world: an empty-handed player fires its default weapon…`（`[pvp-default-weapon]`、`[pvp-empty-handed-punch]`） | 沒有槍就不會用槍：不扣任何物品的子彈 | 「空手按開火沒有 `ShotRecord`」不再成立（A4：空手＝拿拳頭） | 空手開火走預設武器的射程、傷害、冷卻；物品的彈匣與子彈不變 | `[pvp-default-weapon]`、`[pvp-empty-handed-punch]`（`ActiveItem{0}` 開一槍、沒有物品被扣彈）；突變 `pvp-default-weapon-unused`、`-final-first`、`-magazine-accepted` | `tests/object_fps_pvp/world/InventoryTests.cpp` |
| `[ws-empty-hand]`（自判，和上一列同一個改法） | 空手的人不換彈、不扣子彈 | `shots == 0` → `shots == 1`（拳頭出一拳） | 加 `ActiveItem{0,0,0,0}`、背包的 60 發不變 | 同一條斷言的新寫法 | `tests/object_fps_pvp/world/SwitchTests.cpp` |
| `[tp-pickup-set]`（自判） | 撿起後兩端的身體換成 Nailer 的片段組、不回頭 | 空手時的組從「角色自己的（0）」變成「拳頭的（`HoldingOf(defaultWeapon)`）」 | 加 `fists != 0`、`fists != nailer` | 同一測試 | `tests/object_fps_pvp/world/PickupTests.cpp` |
| 撿起測試的子彈守恆（自判） | 場上的子彈＝放的－打的 | 「打的」從全部 `shots` 改成只算手上的武器有彈匣時的 `shots`（拳頭不耗子彈） | 每一幀按手上的武器分開算 | 同一測試 | `tests/object_fps_pvp/world/PickupTests.cpp` |
| `[pvp-weapon-table-read]`、`[tp-pool-shared]`（自判，武器表多一把） | 武器表照檔案讀、片段池不重複 | 表從 2 把變 3 把、池從 21 段變 23 段 | 加 `[tp-fists-set]`（拳頭的組只給 `shoot`、兩段不同）、`[tp-shot-seconds]` | 同一測試 | `InventoryRulesTests.cpp`、`HoldingTests.cpp` |
| `[pvp-character-version]`（自判，character 4 → 5） | 不認得的版本被拒 | 版本 5 才讀 | 版本 4 被拒（沒有 `default_weapon`） | 同一測試 | `ContentTests.cpp` |
| 第一人稱的四個 client 測試（`[ws-clip-*]`、`[ws-rigid-moves]`、`[ws-grip]`；第 14.5 節） | 有模型的武器照定義擺、片段綁得上、換槍播 `Hide` 再 `Draw` | 「每把武器都有五個片段、都有 `world`」不再成立（使用者拿掉的規定）；迴圈只走有模型／有 `world` 的武器 | 固定欄改成查表；`[ws-grip]` 加「有 `world` 檔＝第三人稱拿著，沒有＝不拿」 | 新的事件表測試（遺棄、往下找、log 一次）；突變 `pvp-vm-*` | `tests/object_fps_pvp/client/ClientTests.cpp` |
| I1 的「空手時第一人稱不畫槍」 | 空手不畫槍 | — | 拳頭沒有模型＝不畫（決定 D）；片段交付後才畫手臂 | 拳頭的端到端 client 測試（沒有第一人稱模型上層） | 同上 |
| 刪除或合併的測試 | 沒有（第一列是同一個 TEST_CASE 改寫） | | | | |

`[pvp-weapon-viewmodel-required]` 沒有改（viewmodel 這一欄仍必填；拳頭也有自己的 presentation，只是表是空的）。

## 判定的結果

- Linux（容器，`ci-linux`）：`ctest -R '^object_fps_pvp' -L cpu` 10/10 通過；`build.assembly` 等 2/2 通過。三平台 L1 還沒 dispatch（第 6 步）。
- 突變（D184，只跑相關的）：第 0～2 步 25/25 killed（新 11、find 在改動範圍或殺它的測試被改 14；`pvp-default-weapon-unused` 第一次 wrong_failure，斷言補 tag 後 killed）。修訂 13 16/16 killed（新 8、受影響 8；`pvp-viewmodel-arms-not-drawn` 的 replace 在拳頭沒有模型時越界，改成 `std::min(1, size)` 後 killed）。
- A/B（第 9.5 節）：改前＝`8c51177d9`（merge origin/gyo2 `f346f140f`），改後＝第 0～2 步＋修訂 13。`--team-rules survival` × `pvp_corners_v1`、`pvp_training_v1` × 一般／`--report`，四組都 `ab.py` exit 0：
  - `res`、`input`、`coverage` 行逐行相同（corners 31435 行、training 19735 行）。
  - 改後每個 `own` 行都是 `timing=0,0`（corners 6052 行、training 3712 行）：整場沒有人用到預設武器。
  - 不同的只有每步的權威 digest（`lone`／`fall`／`land`／`local`／`net` 的 `d=`）與 `rest` 行：玩家身上多了 `WeaponTiming`。corners 4962 行、training 3402 行。
  - `--report` 的 `report` 行（protocol hash、DatasetReport）**沒有不同**：`WeaponTiming` 早已登記，元件集合沒變。`rulesDigest`／`characterDigest` 不在 report 裡，由上面的測試守。
  - 證據：主 checkout `build/evidence/gyo2-unarmed-punch/ab/{before,step2}/`（含 `HEAD.txt`、`SHA256SUMS`）、比法 `ab/ab.py`。

## 和宣告不同的地方

1. **停止條件 7**：第 9.6 節以外改了既有測試的期望值——`[ws-empty-hand]`、`[tp-pickup-set]`、撿起測試的子彈守恆、`[pvp-weapon-table-read]`、`[tp-pool-shared]`、`[pvp-character-version]`（上面「改判定的檢證」標自判的列）。都是 A4（空手＝拳頭、武器表多一把）的直接後果，意思和第 9.6 節第 2 列相同；停下回報、等主會話確認。
2. 玩家身上的 `WeaponTiming` **公開複製**（宣告寫私人）：既有測試 `each Client sees the other player's … WeaponTiming` 守的是物品的 `WeaponTiming` 公開；同一元件放在玩家身上，私人要另立一條複製規則。
3. 聲音看武器（第 4.8 節）延到 #427 合併後。
4. 角色資料是 version 5（宣告寫 4：I1 合併時已經是 4）；`characterDigest` tag `character/6`。
5. `default_weapon` 在 `LoadGameContent` 解析成索引（宣告沒寫在哪一層）。
6. 第一人稱定義的模型、`anchor_node`、事件檔、聲音檔都改成選填（拳頭沒有模型，決定 D）；`[pvp-weapon-viewmodel-required]` 不變。
7. client 的握持等迴圈只走有模型／有 `world` 檔的武器。
8. `viewmodel.animset.json` version 1 → 2；不認得的事件名照收（作者自己加的事件，Bevy 的 node 名一樣不限定）。
9. 武器表的順序：Nailer（0）、AK（1）、拳頭（2）；`HoldingOf(拳頭)`＝3。
