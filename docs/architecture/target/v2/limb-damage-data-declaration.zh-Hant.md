<!-- batch: v8-product-pvp-limb-damage-data -->
# 部位傷害資料化（G6 的資料與判定）：事前宣告

任務卡，2026-12-22。基底 master `82006ad85`。**動工前核准已下**（2026-12-22，使用者原話「照建議」，由主會話轉述；依據 commit `2e01251f5`）：Q1 選 A、Q2 選 A。實作時補定的在第 14 節。行號都以基底為準；路徑省略 `games/object_fps_pvp/`（`include/object_fps_pvp/` 再縮成 `include/…/`）。

- **使用者的核心**：「怪物形狀，弱點都不一樣」（2026-12-02）。部位與弱點由每個種類的資料決定，程式不寫死人形的頭、身、腿。
- **種類**：功能（遊戲層）。Engine 不改。
- **前提**：部位、倍率、血池、擋不擋都是**作者能處理的**；Engine 已經有任意姿勢的膠囊與盒子射線（`engine/modules/physics_3d/include/engine/physics_3d/Queries.hpp:94`），所以沒有 Engine 的批次。
- **上段**：改資料格式、交換內容、判定。

## 1. 結論

```text
開一槍（或揮一拳）
├─ 打到誰        射線最先碰到的身體（現在的規則，不變）
├─ 打到哪個部位  那個種類的形狀 → 形狀寫的部位名 → 種類部位表的第 N 個
│                 先取最近的「擋」形狀；沒有才取最近的「不擋」形狀
├─ 扣多少        （部位 N, 武器數值）→ 部位表那一列 → 部位血池（有的話）與總血量
└─ 傳出去        N（u8）；Client 用同一份種類資料解讀
```

- 玩家的表＝現在的數字。表的順序取 `body`、`head`、`leg`，編號正好是 1、2、3，和現在 enum 的值相同（`include/…/sim/CombatRules.hpp:18`），所以**交換的 bytes 與權威 digest 都不變**。
- M1 仍要動程式的地方只有「種類從哪裡來」與「怪物實體怎麼進候選」；部位表、形狀、判定、扣血、編碼、Client 的解讀不用再改（第 5 節）。
- 要使用者定的有兩題（第 9 節）：Q1 欄位模型這批做到哪裡，Q2 要不要對玩家開部位血池。

## 2. 資料

### 2.1 部位表：`character.json`（版本 6 → 7）

```json
"health": {
  "maximum_hp": 100,
  "parts": [
    { "name": "body", "permille": 1000, "rank": 2 },
    { "name": "head", "permille": 2000, "rank": 3, "critical": true },
    { "name": "leg",  "permille": 750,  "rank": 1 }
  ]
}
```

| 欄位 | 意思 | 沒寫時 |
|---|---|---|
| `name` | 部位名，種類裡不重複，1～32 bytes | 必填 |
| `permille` | 武器數值乘幾千分之一 | 必填 |
| `rank` | 兩個形狀**等距**時大的算數（取代 `PartRank`） | 0；相同時取檔案裡先寫的形狀 |
| `blocks` | 擋不擋同一個身體後面的部位（L5 (d)） | `true` |
| `critical` | 命中標記用重點色（現在的「頭」） | `false` |
| `maximum_hp` | 這個部位自己的血池（點數） | 沒有血池 |
| `lethal` | 血池歸零就死；沒有血池卻寫了 → 讀檔報錯 | `false` |

- 部位 1～255 個；編號從 1 起，0 是「沒打到部位」。**新部位加在最後**，舊編號不變。
- 認不得的欄位報錯，不靜默當預設（〈後續小事〉`:235` 的缺口，見第 8 節）。

### 2.2 形狀：`hitbox.json`（版本 1 → 2）

- `part` 是任意部位名，必須在部位表裡，否則報錯並指名。部位表已經在種類裡，所以 U1 的「形狀標籤 → 部位」就是名字相同，不另設對照層。
- 每個部位至少要有一個形狀，否則報錯（寫了表卻打不到）。
- `label_part`（可省）：頭上名字掛在哪個部位的第一個形狀上；玩家寫 `head`。沒寫就沒有名字。
- 形狀的掛點與種類多兩樣，供沒有骨架的種類用：
  - 不寫 `bone`／`from`／`to`＝掛在**實體本身**（位置＋朝向，單位是世界的公尺，不乘模型的縮放）；
  - `kind: "box"`：中心 `offset`、半邊長 `half`。
- 現在 `hitbox.json` 的 `version` 沒有人讀；改成會檢查。

### 2.3 受擊片段

照 M1 已定的方向（`hit_<部位名>`，缺了退回 `hit`；怪物研究第 2.2.7 節）：動畫 Profile 的 `hit` 維度裡有和部位同名的值就用它，沒有就用 `any`。玩家的 `animation_profile.json` 把值 `body` 改名成 `any`（`:8`、`:102`），`head` 不動；`body`、`leg` 都落到 `any`，播的片段和現在相同。沒有 Profile 的種類不播。

### 2.4 內容比對

`CharacterDigest`（`src/world/ContentHash.cpp:233-265`）已含 `stats` 與 `hitShapes`：改成雜湊整張部位表、形狀的新欄位與 `label_part`，tag `/8` → `/9`。名字也進去，因為 Client 靠名字選片段。

## 3. 寫死的位置，逐處怎麼改

### 3.1 程式

| 位置 | 現在 | 改成 |
|---|---|---|
| `include/…/sim/CombatRules.hpp:18` `HitPart` | `None／Body／Head／Leg` | 型別留著（底層 u8、不會和別的數字混用），只剩 `None = 0`；其他值＝部位表的編號 |
| 同檔 `:28`、`src/sim/CombatRules.cpp:13-24` `ShotDamage` | `switch` 三個倍率 | 收 `sim::BodyPart`（那一列）；換算、上限、「不超過剩下的血」的順序照舊 |
| 同檔 `:42`、`CombatRules.cpp:43-51` `PartRank` | 頭＞軀幹＞腿 | 刪除，讀 `rank` |
| `include/…/sim/CharacterStats.hpp:10-16` | 三個 `*Permille` | 只留 `maximumHp`；部位表是新型別 `sim::BodyParts`，放在 `CharacterRig` |
| `src/character/CharacterRig.cpp:331-339` `ReadHealth` | 讀三欄 | 讀清單；抽成不需要模型的函式 |
| `CharacterRig.cpp:472-498` | 只認三個名字，骨頭必填 | 抽成 `ParseHitShapes(文字, 部位表, 骨頭查找)`；沒有骨架的種類傳空的查找 |
| `include/…/character/CharacterRig.hpp:49-64` | 形狀＝球或膠囊，預設 `Body` | 加「掛在實體」與盒子；`part` 沒有預設值 |
| `CharacterRig.cpp:582-603` `PlaceHitShapes` | 必須有 rig 與姿勢 | 收形狀清單與「擺好的骨頭（可以沒有）」；玩家走同一條算式 |
| `CharacterRig.cpp:182-191`、`include/…/sim/PlayerAnimation.hpp:145`、`src/sim/PlayerAnimation.cpp:271` | `ActionHit` 只分 `Body／Head` | 刪 `ActionHit`；載入時算好「部位編號 → `hit` 的值」（和現在 `equipment` 依持握查值同一種做法） |
| `src/world/PvpWorld.cpp:783-792` | 迴圈裡直接取最近＋`PartRank` | 呼叫 `StruckPart`（第 4.1 節） |
| `PvpWorld.cpp:803-814` | 直接減 `hp` | 呼叫 `Hurt`（第 4.2 節） |
| `PvpWorld.cpp:569` 墜落 | 直接減 `hp` | 同一個 `Hurt`，部位 0（只扣總血量） |
| `include/…/world/Components.hpp:98-115`、`PvpWorld.cpp:262-277` | 三值 enum | 註解與版本號改；bytes 不變 |
| `src/world/ContentHash.cpp:122-127`、`:163-170` | 三欄、固定形狀 | 部位表、新欄位 |
| `src/world/Corpses.cpp:64-69` | 只算膠囊的包圍盒 | 也算盒子 |
| `src/client/ClientWorld.cpp:1021` | 頭的形狀＝名字的位置 | `label_part` |
| `ClientWorld.cpp:1022`、`include/…/client/Overhead.hpp:65`、`src/client/Overhead.cpp:63` | 準星只認膠囊 | 直接收擺好的形狀 |
| `ClientWorld.cpp:1319` | `== HitPart::Head` | 查**被打的實體**的部位表的 `critical`；編號超出表 → 一般色 |

靶子（`src/world/Targets.cpp:80`）用「沒有部位」的 `ShotDamage`，不動。

### 3.2 種類的查找只留一個出口

新增 `KindOf(rules, entity)`，回傳種類的部位表、形狀與 rig；`JudgeShots`、扣血、Client 的標記都從它拿。這批的實作只回 `rules.character`（屍體的 `CharacterOf` 已經是這個樣子，`src/world/ItemTree.cpp:10`）。M1 有了種類表，改這個函式的內容，並讓它收得到實體的種類（簽名與呼叫處會動，見第 14 節）。最終值照 S10 的慣例，由 `FinalBodyPart(view, entity, part)` 給，之後護甲（I6）的修正也掛在那裡。

### 3.3 測試與突變清單

- **測試**（用到 `HitPart::Body／Head／Leg` 或 `part_permille`）：`AnimationTests`、`RulesTests`、`client/ClientTests`、`client/HitMarkTests`、`script/CorePvpScript`、`world/` 的 `AnimationBaselineTests`、`AnimationProfileTests`、`HoldingTests`、`InventoryTests`、`LocalTests`、`SwitchTests`、`WorldTests`、`WorldTestSupport.hpp`。`TargetTests` 只用 `None`，不改。測試端用一個 helper 依名字查出玩家的編號；**期望的傷害值、部位、形狀一個都不改**。
- `InventoryTests.cpp:317-350`（讀檔的拒絕表）跟著新格式改寫，逐列對應。
- **突變清單**（`docs/mutations.json`），`find` 會過期、要改寫的：`pvp-head-multiplier-ignored`、`pvp-bone-part-ignored`、`pvp-marker-no-head`、`pvp-character-digest-no-leg-permille`、`pvp-target-share-fixed`、`pvp-kill-marked-follows-newest`、`pvp-shot-clip-damage`、`pvp-profile-hit-part-swapped`；`pvp-judge-direct-write`、`pvp-target-outcome-unnamed`、`pvp-profile-hit-under-reload` 動工時核對。全部是跟著程式改寫，不刪條目、不拿掉 `guards`。

## 4. 判定與扣血

### 4.1 打到哪個部位

`StruckPart(形狀, 部位表, 射線, 上限)`，純函式：

1. 上限是射程與世界最近命中的較小者：牆後面的部位不算。
2. 有打中「擋」的形狀 → 取其中最近的；等距比 `rank`。
3. 沒有 → 取最近的「不擋」形狀，同樣比 `rank`。
4. 另外回報**第一次碰到這個身體的距離**。身體之間、身體和牆之間照這個距離比（`ChooseShotOutcome` 不變）。

第 1、4 點是 #365 沒寫到的邊界，這裡補上：手臂（不擋）在前、牆在中間、胸在牆後時，算打到手臂，不是打到牆；甲的手臂在前、乙在中間、甲的胸在後時，算打到甲。

玩家的部位全部是「擋」，第 2 點就等於現在的「取最近」，結果相同。

### 4.2 扣血

`Hurt(生命, 部位血池, 部位表, (部位, 數值))`，純函式；槍、揮拳（同樣走 `JudgeShots`）、墜落都用它：

```text
份量 ＝ 數值 × permille ÷ 1000，不超過武器的上限        （部位 0：份量＝數值）
有血池：血池 －＝ min(份量, 血池)；歸零且 lethal → 總血量＝0
總血量 －＝ min(份量, 總血量)；歸零 → 死
紀錄的傷害 ＝ 總血量因份量少掉的（和現在相同；致死部位的補零不算進去）
```

以上是 Q1-A 的語意。掉出地圖（`fellOut`）是規則直接判死，不是傷害，照舊。

### 4.3 部位血池放在哪

- 新元件 `PartHealth`：依部位編號的剩餘值。**登記固定，只有部位表裡有血池的種類才掛**，在生成玩家的同一個 System 裡放上去，重生時補滿。
- 登記在其他權威元件之後。權威 digest 是每個元件各自的和相加，沒有實體持有就加 0（`engine/modules/authority/include/engine/authority/Registrations.hpp:253-262`），所以核心 PvP 的 digest 不變。
- 只有 Match 寫（`JudgeShots`、`RespawnPlayers`），回滾的登記和 `ShotRecord`、`HitLog` 相同（原寫 `NoRollback`，更正見第 14 節）。
- `JudgeShots` 的參數從 14 個變 15 個，在 16 個的上限內。

### 4.4 參考的實作

- **DOOM 3**（主參考）：部位名、數量、倍率是每隻怪物的資料，程式只查表（`~/Code/GitHome/doom3-files/neo/game/Actor.cpp:2316-2358`、`:2365-2371`）；受擊動作依區域名找，缺了退回（`:2257-2289`）。照它的分工；不照的是 `damage_scale` 掛在關節上，GYO 掛在部位，因為方塊沒有關節。
- **Source SDK 2013**（反例）：部位是人形列舉（`~/Code/GitHome/source-sdk-2013-files/src/game/server/ai_basenpc.cpp:1093-1121`），Strider 只好借 `HEAD` 當弱點、用程式覆寫（`src/game/server/hl2/npc_strider.cpp:3040-3046`）。
- **Bevy 生態**：avian 一個身體掛多個子 collider entity（`avian/src/collision/collider/collider_hierarchy/mod.rs:51-55`），lightyear 的回溯以 collider entity 為單位（`crates/integration/avian/src/lag_compensation/query.rs:69-83`），部位都留給作者。**偏離**：GYO 不把每個形狀做成 entity，沿用現在「判定時才擺」的做法；做成 entity 要每步更新 7 個形狀乘人數，而且會進查詢與複製，這批沒有東西需要它。PV3 要存歷史時再看。

## 5. 方塊怪物走一遍

測試裡的第二個種類（只在測試，不出貨）：

```text
部位表   1 body   1000‰  擋
         2 core   3000‰  擋  critical        ← 弱點：背上的球
         3 shell   200‰  擋                  ← 正面擋子彈的殼
形狀     box    掛實體  中心 (0, 0.6, 0)    半邊 (0.4, 0.6, 0.4)    → body
         sphere 掛實體  中心 (0, 0.9, -0.45) 半徑 0.2                → core
         box    掛實體  中心 (0, 0.6, 0.5)  半邊 (0.5, 0.6, 0.05)   → shell
沒有模型、骨架、片段
```

| 步驟 | 從正面開槍（25 點） | 從背後打球 |
|---|---|---|
| 讀檔 | `ParseParts`、`ParseHitShapes`，不需要模型 | 同左 |
| 擺形狀 | 只用位置與朝向 | 同左；怪物轉身，球跟著轉 |
| `StruckPart` | 殼最近 → 3 | 球最近 → 2 |
| `Hurt` | 25 × 0.2 ＝ 5 點 | 25 × 3 ＝ 75，取 Nailer 的上限 50 點 |
| 編碼 | 寫 3、讀回 3 | 寫 2、讀回 2 |
| Client | 一般色；沒有片段；沒有 `label_part` 就沒有名字 | 重點色 |

同一組測試再加兩個變體：`blocks: false` 的殼（穿過去算 `body`）、帶血池的尾巴（歸零不死）與 `lethal` 的核心（歸零就死）。

**M1 還要動的程式**（照怪物研究第 9.1 節的 M1，不是這張卡漏掉的）：

- `KindOf` 改成查種類表，並加上「實體是哪個種類」的來源；`StatView` 與呼叫處跟著改。`GameRules` 從一個角色改成角色表。
- Client 的 `PoseCharacters` 只收玩家與屍體：沒有骨架的實體要另一個來源；收進來之後的名字位置與準星形狀不改。
- `JudgeShots` 收集候選的迴圈：現在只走玩家，而且要 `Owner`、`PlayerMotion`。怪物要多一個來源；收集之後的判定、扣血、紀錄不改。
- `ShotHitKind::Player` 的意思要擴到怪物。
- `LoadCharacterRig` 必須有模型與 Profile（`CharacterRig.cpp:347` 起），沒有模型的種類要另一個入口；它會用這批抽出來的兩個讀檔函式。

所以「M1 不用再改」的範圍是：部位表、形狀格式、擺形狀、`StruckPart`、`Hurt`、`FinalBodyPart`、三個 Codec、digest 的部位欄位、Client 對部位的三處解讀。M1 的 diff 動到這些，就是這張卡沒做到。

## 6. 核心 PvP 不變，怎麼證明

| 守什麼 | 現有的 | 夠不夠 |
|---|---|---|
| 整局逐步結果 | `CorePvpScript`：頭、身、腿、擊殺、重生、換彈、墜落；印每步的 digest、位置、血量、命中的部位與傷害 | CTest 只跑 `--check`（有沒有走到），**不比值**；要做 A/B |
| 每個部位的傷害 | `WorldTests.cpp:603-636`（50／25／18.75 點）、`RulesTests.cpp:265-277` | 夠；值不改 |
| 揮拳 | `InventoryTests.cpp:561-615` | 夠；`CorePvpScript` 不揮拳，靠這裡 |
| 形狀的位置 | `AnimationBaselineTests` | 容差 0.05 mm，不是逐位元；A/B 補上 |
| 受擊片段 | `AnimationBaselineTests`、`AnimationTests.cpp:170-180` | 夠；基準檔不重寫 |
| 命中標記的顏色 | `ClientTests.cpp:1018-1060` | 夠 |
| 等距時頭優先 | 只有 `PartRank` 的單元測試 | **缺**：在 `StruckPart` 上補 |
| 名字掛在頭上 | `client/ClientTests.cpp:5901-5923`（高於腳 1.6 m、畫面位置）、`:6093-6112`（蹲下時跟著頭降） | 有；沒有直接寫「是頭的形狀」。動工第 1 步把它改掛別的形狀試一次，抓不到才補測試 |

**A/B**：同一台 Mac，改前、改後各跑一次 `gyo_object_fps_pvp_core_script --report`（含 `--carry-ak` 一組）。

- 一般輸出**逐位元組相同**，包含 digest 與部位編號。
- `report` 行只允許這些不同：protocol 雜湊、`ShotRecord` 的版本、`HitLog` 的雜湊或版本、多一行 `PartHealth`、`JudgeShots` 與生成、重生 System 的存取。多一行別的就停。
- 一次數分鐘，不吃 GPU；放主 checkout 的 `build/evidence/v8-product-pvp-limb-damage-data/ab/`。
- 為什麼不靠 CI：digest 含浮點，不能跨機器比，也不存 golden（模式配置宣告第 5 節的決定）。

## 7. 格式與版本

| 對象 | bytes | 版本 |
|---|---|---|
| `ShotRecord` | 不變 | Codec 2 → 3：意思變了 |
| `HitLog`／`Hit` | 不變 | `kNetVersion` 1 → 2：同上 |
| `PartHealth` | 新 | Codec 1 |
| protocol 雜湊 | — | 跟著變；新舊兩端連不上，這是要的 |
| `MatchInfo` | 不變 | 不升；`characterDigest` 的值變 |
| `character.json` | 改 | 6 → 7，只收新版 |
| `hitbox.json` | 改 | 1 → 2，只收新版 |
| 存檔 | 不變 | 不升；存檔不含部位 |

編號超出表的處理：Client 當「一般」（一般色、`any` 片段），不斷言；Match 的編號都從自己的表來，超出就是程式錯誤。

## 8. 範圍、手臂、後續小事

### 8.1 主會話審的範圍調整

- **盒子形狀與「掛在實體」拉進這批**。怪物研究第 2.2.7 節把它排在 M1；但沒有它，方塊的例子走不通，也就證明不了 M1 不用再改。
- `GameRules` 的角色表、沒有模型的角色載入、怪物實體：**不做**，留 M1。
- 沒有加模式規則 `health`。血池有沒有，由種類的資料決定；玩家的資料沒寫就沒有。U1 的「模式只帶整體規則」保留，等 Q2 的第一個模式要用時加（規則種類是「一個成員加一列」，`include/…/world/Rules.hpp:98-99`）。

### 8.2 之後加手臂

| 要做的 | 資料還是程式 |
|---|---|
| 四個膠囊、部位 `arm`（加在表的最後，編號 4） | 只改資料 |
| 倍率、血池、擋不擋 | 只改資料 |
| 手臂的位置要準（左手扶護木） | **程式**：G3，Match 也跑 IK |
| 核心 PvP 不判手臂、別的模式判 | **程式，而且要先決定**：見下 |

**新發現的衝突**：#365 原本靠「核心模式的表不列手臂」讓核心 PvP 不判手臂。U1-A 把表移到種類之後，玩家只有一份表，加了手臂，核心 PvP 也會判。出路是核心 PvP 用另一份玩家種類（只是資料，但要 M1 的種類表），或加 U1 當時沒選的模式覆寫。這批不受影響，不用現在定；登記到〈後續小事〉，觸發「加手臂形狀的批開卡前」。

### 8.3 〈後續小事〉逐列

`rebuild-batch-plan.zh-Hant.md` 的列號。

| 列 | 判定 | 理由 |
|---|---|---|
| `:261` 肢體傷害 (3) | **做**資料、判定、後果的部分 | 敘述照 U1 更正；手臂與 (Z4) 留在該列，觸發改成「G3 合併後」 |
| `:236` 角色複本改成每實體 | **不做**；M1 前也不必先做 | 種類表是 M1 的內容，沒有第二個種類就沒有東西可以依實體查。這批的 `KindOf` 只擋住部位這一塊；`body`、`movementAbility`、`slots` 由 M1 第一步改。觸發改寫成「M1」 |
| `:395` G10 片段缺了怎麼辦 | **不做** | 這批不增減片段；`any` 的退回是「部位沒有專用值」，不是「片段檔不在」。觸發改成「M1（片段集由種類宣告）」 |
| `:262` PV3 | **不做** | 觸發是「用手臂判定的模式試玩前」。`HitShape` 仍是擺好的形狀，可以直接存歷史 |
| `:235` 角色屬性欄位表收成一處 | **做一半** | 觸發是「下一個動角色資料的批」。`health` 與部位：認不得的成員報錯，並用「每個欄位改一下 digest 就變」的測試守住。`body`、`movement` 與頂層成員不動，留原列 |
| `:151` `pvp-character-not-shown` 縮 `cases` | **已做過** | 清單裡已是 `client: it connects*`（`docs/mutations.json:381`）；該列改成已完成 |
| `:412` `Combat` 複本 | **做** | 會動 `SwitchTests.cpp`；連 `DryFireTests.cpp:53` 刪兩行 |
| `:221`、`:243` client 測試的時間 | **不做** | 已拆成多個 ctest；這批只改既有案例的寫法 |
| `:231` 整理候補（拆 `LoadCharacterRig` 等） | **只做**抽出兩個讀檔函式 | 其餘和部位無關 |
| `:153` (3)、`:184`、`:401` | **不做** | 觸發是怪物線 M1 |
| `:183`、`:411`、`:413`、`:152` | **沒觸發** | 不動它們點名的結構 |

### 8.4 怪物研究第 2.2.2、2.2.6 節逐項

- **第 2.2.2 節**：前五列（形狀的部位名、`HitPart`／`PartRank`、`part_permille`、交換內容、Client 的片段與標記）這批做完，對應第 2、3 節。後兩列（片段集、移動方式）是 M1。
- **第 2.2.6 節程式表**：12 列全部在第 3 節。表裡沒有、這次查到的：`ActionHit` 與 `StateDimensions`、`Corpses.cpp` 的包圍盒、準星的 `AimShape`、墜落的扣血、`PvpWorld.cpp` 三處 `FreshCombat`（不必改，只讀 `maximumHp`）。
- **第 2.2.6 節文件表**：

| 文件 | 處理 |
|---|---|
| `limb-damage-research` `:102`、`:120-123`、`:127-133`、`:415`、`:429`、`:449` | 研究是當時的紀錄：檔頭加一段「L1 後半被 `-monster-u1-a` 推翻，現況看這份宣告」，正文不改 |
| `mode-config-declaration` `:20`、`:202`、`:271`（原列 `:18`、`:198`、`:267`） | `:271` 改寫；`:20` 加註；`:202` 方向不變，不改 |
| `rebuild-batch-plan`（原列 `:153`，現在 `:261`） | 改寫，見第 8.3 節 |
| `inventory-equipment-research` 兩處、`inventory-integration-declaration` 一處 | 已在冷庫，不改 |
| `inventory-i1-declaration` `:196`、`:201`、`:315` | `:196` 旁加註「版本 7 起是部位清單」 |
| `monster-ai-research` 第 2.2.2、2.2.6 節 | 標「#PR 做完」 |

（brief 寫 #365 的研究在冷庫；實際還在工作樹，`docs/cold-index.tsv` 沒有它。）

### 8.5 和 `extraction-loop` 的交界

兩張卡都改 `PvpWorld.cpp`：那張動結算，這張動 `JudgeShots`、`MovePlayers` 的扣血一行、生成與重生、`BuildWorld` 的登記。共同的風險是登記的順序與 protocol 雜湊，兩邊各自加在最後就不會衝突。後合併的一方重跑自己的 A/B。寫宣告時那張卡還沒有 commit，沒能對照它的實際改動。

## 9. 要使用者決定的

### Q1 欄位模型 (H3) 這批做到哪裡

**遊戲的例子**：怪物的尾巴打斷了（血池歸零），但怪物沒死；核心打爆，怪物直接死。這兩件事 A 就做得到。再往下一步是「斷掉的手臂再挨打，傷害轉到胸口」，那是 (Z2)。

2026-11-27 定的是 (Z1)～(Z3) 都先做。偵察後發現 (Z2) 缺一條規則：轉移的傷害**怎麼分**給其他部位（平均、按最大血量、只分給還沒歸零的），研究只查到社群的推測。**選 A 等於把 (Z2) 往後移，改了那天的決定，所以要問。**

- **A（建議）**：倍率、擋不擋、優先順序、部位血池、致死。總血量一定有，打到有血池的部位兩邊都扣。(Z2) 轉移與「沒有總血量」等第一個要用的模式再做。
  - 好處：每個欄位都有方塊怪物的測試在用。代價：之後加 (Z2) 要再改一次 `Hurt` 與 `character.json`；交換內容不用改。
- **B**：連 (Z2) 與「沒有總血量」一起做。
  - 好處：照原決定，`Hurt` 一次寫完。代價：要現在定分法；沒有任何模式或怪物在用，定錯了也看不出來。
- **C**：這批只做倍率、擋不擋、優先順序；血池留給 M1。
  - 好處：最小，不加新元件。代價：M1 要回頭改 `Hurt`、登記與交換內容，違反這張卡「M1 不用再改」的目的。

### Q2 部位血池要不要這批就對玩家開（L4）

- **A（建議）**：不開。玩家的資料不寫血池，所有模式的手感不變。第一個模式的設定與 (Z4) 狀態效果，等手臂那批一起定。
  - 理由：現在只有頭、身、腿，沒有手臂；沒有 (Z4)，腿的血池歸零也不會跛，只是一個數字，而且目前沒有顯示它的 UI。
- **B**：撤離的模式先開腿的血池，總血量照舊。要多做模式規則 `health` 與 UI，而且玩起來和 A 沒有差別。
- **C**：撤離的模式改成塔科夫型（只有部位血量，頭胸致死）。需要 Q1-B，撤離與回程的卡也要跟著調平衡。

## 10. 步驟、模型／檔位

全部上段（資料格式、交換內容、判定）。不用 ultracode。

| 步 | 內容 | 模型／檔位 |
|---|---|---|
| 第 1 步 | 不改產品程式：確認「名字掛在頭上」的測試抓得到掛錯（第 6 節），抓不到才補；存 A/B 的改前輸出 | Opus／high |
| 第 2 步 | 部位表與形狀的資料、讀檔、digest；`KindOf`、`FinalBodyPart` | Opus／high |
| 第 3 步 | `StruckPart`、`Hurt`，接上槍、揮拳、墜落 | Opus／high |
| 第 4 步 | `PartHealth`、Codec 版本；Client 的三處解讀、受擊片段 | Opus／high |
| 第 5 步 | 方塊怪物的測試、條款突變、文件（第 8.4 節） | Opus／high；純文件 Opus／medium |
| 第 6 步 | A/B、本機檢查 | Opus／high |
| 設計審查 | 對照這份宣告，唯讀 | Opus／high |
| 純淨 Code Review | 只給程式範圍 | Fable／high：命中判定與網路複製，屬於準機構的複雜功能 |
| 檢證者 | 測試改寫：守的性質、放寬、收緊、由誰繼續守、證據 | Opus／high |

**條款突變**（全部跑，不計上限）：`lt-part-by-name`（形狀對錯部位）、`lt-blocks-ignored`、`lt-through-only-before-wall`（牆後的部位也算）、`lt-first-contact`（身體之間改用部位的距離比）、`lt-rank-ignored`、`lt-pool-not-taken`、`lt-lethal-ignored`、`lt-pool-hurts-total`（只扣血池）、`lt-respawn-pool-kept`、`lt-digest-part`（部位欄位漏雜湊）、`lt-wire-part-range`（Client 對超出表的編號）、`lt-entity-mount-yaw`（掛實體的形狀不跟著轉）。

**改判定的檢證**：預期沒有放寬。`PartRank` 的單元測試刪除，性質由 `StruckPart` 的等距測試接手；「部位名只能是三個」的拒絕改成「必須在部位表裡」。

**PR 大小**：估 1,800～2,500 行，可能超過 2,000。不拆：資料、判定、版本號拆開的話，中間狀態會讓交換內容升兩次版本，核心 PvP 的 A/B 也要做兩次。

**時間盒**：不適用（實作）。

## 11. 停止條件

- A/B 的一般輸出有任何一行不同，或 `report` 行出現第 6 節沒列的不同 → 停，回報哪一步、哪個元件。
- 任何既有測試要改**期望值**（不是寫法）才會過 → 停。
- 要改 Engine 才做得到 → 停。
- `JudgeShots` 的參數超過 16 個 → 停，先問要不要用 Kernel 的 SystemParam 打包。
- `extraction-loop` 先合併，而且改了 `JudgeShots`、`Die` 或 `PlayerBundle` → 停，對照後再繼續。
- 改動超過 3,000 行 → 停，回報拆法。

## 12. 待開卡與登記

- **加手臂形狀**（四個膠囊、倍率、第一個模式的設定、(Z4)）：觸發「G3 左手 IK 合併後」。開卡前先定第 8.2 節的衝突。
- **(Z2) 轉移、沒有總血量、模式規則 `health`**（選 Q1-A、Q2-A 時）：觸發「第一個對玩家開部位血池的模式開卡前」。
- **PV3**：觸發不變（`:262`）。

## 13. 沒有跑、沒有確認的

以下是寫宣告當時（2026-12-22 動工前）的狀態；後來的結果在 PR 說明。

- 這一回合只讀程式與文件，**沒有編譯、沒有跑測試、沒有跑 A/B**。第 4.3 節原寫的 `NoRollback` 就是因此沒發現不成立，更正見第 14 節。
- 「bytes 與 digest 不變」是讀程式的推論，由第 6 步的 A/B 證明。
- `HitLog` 的 Codec 版本是「欄位形狀的文字＋`kNetVersion`」的雜湊（`engine/modules/net/include/engine/net/FieldCodec.hpp:597-606`），所以升版後 `report` 裡它的版本數字會變；這是讀程式得到的，實際輸出在第 6 步對照。
- DOOM 3 把命中點換成關節號的程式（`Projectile.cpp`）本機沒有，未確認。

## 14. 實作時補定的

- **`PartHealth` 不能登記成 `NoRollback`**：權威單元的檢查 AU-E6 不准會重算的 System 寫不回滾的決策資料，Product 起不來（改後第一次跑 A/B 時出現）。改成預設的回滾登記，和同樣由 `JudgeShots` 寫的 `ShotRecord`、`HitLog` 一致。不用改 Engine，核心 PvP 的 digest 不變。
- **名稱**：第 4.1 節的 `StruckPart` 實作叫 `StrikeBody`（`include/…/world/BodyHits.hpp`），因為它也回報第一次碰到身體的距離。
- **`ShotDamage` 與 `Hurt` 的分工**：`ShotDamage(武器, 部位)` 只算份量（含武器的上限）；不超過剩下的血由 `Hurt` 限制。結果和現在相同。
- **掛在實體的形狀**：膠囊寫 `offset` 與 `offset_to` 兩端；`box` 只能掛在實體，不能掛骨頭（沒有種類需要）。
- **受擊片段**：編號超出部位表時落到 `any`；部位不能叫 `none`；Profile 的 `hit` 有不是部位名的值就不載入（審查後加，防拼錯時靜默播錯片段）。
- **`KindOf` 的簽名在 M1 會動**（設計審查 S1）：它現在只收規則和實體編號，而「實體是哪個種類」會是實體上的元件，M1 才定。現在先加只會是沒人用的參數，所以不加；第 3.2、5 節已改。部位表、形狀、`StrikeBody`、`Hurt`、Codec 不受影響。
- **Client 的名字與準星也走 `KindOf`**（設計審查 S2）：原本仍直接讀 `rules.character`，已改。
