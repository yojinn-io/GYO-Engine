<!-- batch: old-architecture-target-v2-research -->
# 怪物、AI 與怪物掉落：研究（`v8-research-monster-ai`）

2026-12-02 新建。Owner：研究卡（GYO2 重建主會話開出；使用者原話「對了，開一個研究卡，處理怪物和AI，還有怪物的掉落」）。作者 Opus 5.5／high。**只研究、不實作**；之後怎麼排實作批由使用者決定。

**修訂 1（2026-12-02）**：使用者打回第一版的 U1（「怪物形狀，弱點都不一樣，你怎麼可能同一套。有寫怪物都沒腳」，side chat 轉主會話）。改寫第 2.2 節（共用的只到判定流程與網路，部位、弱點、骨架、片段集、移動方式是每個種類的資料；寫出現在寫死的地方與對 #365 L1 的牽動）、U1 改問並加 U1′、撤回 lightyear fps bot 當 U1 的證據、第 11.2.1 節列要取得的源碼。**第 2.2 節與 U1、U1′ 的建議待證據**；其他各節不變（只改了引用第一版 U1 的句子）。

**修訂 2（2026-12-03）**：使用者同意下載第 11.2.1 節的兩組源碼（「#412 下載照建議（放在 GitHome 裡就可以），U2–U6 照建議」，side chat 轉主會話，HANDOFF `v8-arch-gyo2-monster-ai-download-u2-u6`）。取得 Source SDK 2013 的 6 個檔、DOOM 3 GPL 版的 5 個檔（第 11.2.1 節），第 2.2.4、2.2.5 節補遊戲層的證據，**U1 推薦 (A)、U1′ 推薦 (A)**；U2～U6 標為已定；屍體照 I4 統合宣告改成「生成新的屍體實體，死者的東西搬過去，格號不變」（第 6.2 節，主會話 2026-12-02 判照 I4）；U6 照使用者定的先後（HANDOFF `v8-arch-gyo2-core-first-training-safehouse`）改寫。

**修訂 3（2026-12-03）**：使用者本人在主會話定 U1、U1′（「U1 選 A，U1′ 選 A」，HANDOFF `v8-arch-gyo2-monster-u1-a`）。U1、U1′ 移到已定；第 2.2.3 節 L1 後半標「已推翻」；新增第 2.2.6 節，列出 #365 被推翻後要跟著改的文件與程式位置（**只列、不改**，等怪物線開實作卡時由那張卡同批改）。

**修訂 4（2026-12-03）**：使用者定第一隻怪物的外觀（#423 骨骼動畫盤點 Q5，HANDOFF `v8-research-anim-inventory-q1-q5`）：「先用方塊站位置。後續我會給你替換用的模型和動畫。」新增第 2.2.7 節（沒有骨架時部位、移動、受擊怎麼成立，U1 (A) 在方塊上怎麼表達，現在寫死要骨架的地方）；第 0 節的例子、第 9.2 節 M1 照它改。同日使用者補充：「補充：雖然怪物是方塊，但是要有的機能也要有，只不過沒有動畫和模型。」新增第 2.2.8 節（攻擊、受擊沒有動畫可掛時間點，改由規則表的時間驅動）與卡片自判 S8；第 2.2.7 節補方塊部位的資料例子。

查證等級：**源碼**（本機 `~/Code/GitHome`，附檔名與行號；參考庫的路徑從各 repo 的根算起；修訂 2 取得的檔放在 `~/Code/GitHome/source-sdk-2013-files/`、`~/Code/GitHome/doom3-files/`，路徑從這兩個目錄算起，各有 `SOURCE.txt`）、**GYO 源碼**（本 worktree，head `d100cdfff`）、**未確認**（憑記憶，第 11 節列要下載才能確認的源碼）。源碼偵察由三個子代理（Explore，Opus／high）做，主要行號由本卡逐一抽查。

---

## 0. 用遊戲的例子開頭

撤離圖的倉庫裡有一隻「爬行者」（`crawler`）在兩個點之間來回巡邏。（這是說明用的例子。第一期實際做的第一隻怪物先用**方塊**佔位，沒有骨架；日後換上使用者給的模型與動畫，就成了這裡的爬行者。見第 2.2.7 節。）

1. 玩家 A 在隔壁開了一槍。爬行者**聽到**，記下槍聲的位置，轉過去查看。
2. 走到門口時**看到**玩家 A，改成追擊。路上要繞過貨架、穿過一扇開著的門（**尋路**）；門被 B 關上了，就改走另一條路。
3. 追到 1.5 m 內就撲咬：攻擊資料寫「咬腿」，扣 A 的腿部血量（部位傷害 (1c) 的「(部位, 數值)」）。
4. A 回頭朝它的頭開槍。Match 用爬行者**這一刻的姿勢**擺好它**自己的** hitbox（判定流程和玩家同一條，形狀、部位是爬行者自己的資料），打中頭，倍率照爬行者**這個種類自己的部位表**算（U1 (A)；模式只帶整體規則）。方塊佔位時，「頭」是方塊上的一塊形狀，不需要骨頭（第 2.2.7 節）。頭上的血條照 Overwatch 的規則顯示（`v8-arch-gyo2-overhead-ui-o1`）。
5. 爬行者倒下，**變成可以搜的屍體**。B 走過去按 E，裡面的東西一件一件「翻出來」（I4 的翻找）：一塊爪子素材、一盒子彈。裡面有什麼，是 Match 在它死的那一刻照**掉落表**擲骰決定的，Client 事先不知道。
6. 在 A 的 Client 上，爬行者一直是 Match 送來的位置與動作，**內插**著畫，Client 不跑它的 AI、不預測它。

另一種敵人「掠奪者」（`raider`）拿 AK：它身上的 AK 是一般的物品實體（`ItemIn{raider, primary}`）；死的時候和玩家一樣生成一具新的屍體實體，AK 搬到屍體上、格號不變，可以搜。這一隻和爬行者共用同一套大腦、感知、尋路，只是行為資料不同。

這份研究回答：上面每一步用什麼機制、哪些 Engine 已經有、哪些要補、哪些是遊戲規則。

---

## 1. 前提表

| # | 前提 | 誰定的／出處 | 掛在它上面的結論 |
|---|---|---|---|
| P1 | 最終產品是有怪物的撤離射擊，塔科夫只是參考之一；Object_PvP 只驗核心 PvP 的交互和地圖；新系統直接加在 Object_PvP、由模式資料開關 | 使用者；HANDOFF `v8-arch-gyo2-object-pvp-route-a`、`-tarkov-is-reference` | 怪物是一個玩法組（第 2.4 節） |
| P2 | Engine 只提供機制；Kernel 的職責是 ECS；ECS 以 Bevy 為主參考，偏離要寫衝突點與膠水量 | AGENTS §1；`bevy-primary-reference` | 第 8 節的歸屬 |
| P3 | 外部 Component 的型別與呼叫只出現在 adapter 裡；Module＝自己維護、介面是我們的；Plugin＝第三方 | AGENTS §1.4；`module-vs-plugin` | 尋路的層次（第 4.4 節） |
| P4 | 各系統由模式配置決定開不開：玩法組固定登記、System 進帶模式條件的 set、component 只在組開著時放（R1） | `v8-arch-gyo2-mode-config-m1`、`mode-config-declaration.zh-Hant.md` 第 2.3、2.4 節 | 怪物組 `monsters` 的掛法 |
| P5 | 遊戲規則不綁定地圖；地圖適應規則 | `v8-arch-gyo2-mode-config-u3` | 生成點放 scene、規則放模式 |
| P6 | 敵人放 `characters/<name>/`、不開 `enemies/`；名字照「它是什麼」；是不是敵人由模式配置定；怪物的爪子算怪物模型的一部分 | `v8-arch-gyo2-weapon-model-u1-folders` | 第 2.3 節的資料位置 |
| P7 | 部位全部資料化 (1c)：角色的 `hitbox.json` 宣告形狀標籤，模式的規則表對到規則部位；欄位模型 (H3)；傷害來源統一成「(部位, 數值)」；PV3 在 G6 之後、由模式資料帶 | `v8-arch-gyo2-limb-damage-decisions`；`limb-damage-research.zh-Hant.md` 1.5、3.6 | 怪物的部位、近戰傷害、命中 |
| P8 | 怪物顯示血條（參考 Overwatch），玩家不顯示；怪物的來源 System 是 `TagMonsterOverheads` | `v8-arch-gyo2-overhead-ui-o1`；`overhead-ui-declaration.zh-Hant.md:138` | M1 的顯示 |
| P9 | `JudgeShots` 把 `Shootable` 的 collider 當候選、只記打到的實體；之後的怪物也是，`ShotHitKind` 不加值（O8 (a′)） | `overhead-ui-declaration.zh-Hant.md:424` | 第 2.2 節：怪物不走 `Shootable` 這條，而走 hitbox |
| P10 | Match 是權威伺服器；Client 預測自己的玩家並回滾，其他的照收到的寫 | `Components.hpp:3-6`；rollback 頁 | 第 5 節 |
| P11 | 相關性由作者決定，不用視線判斷；目前不考慮防作弊；物品的可見性跟著持有者 | `v8-arch-gyo2-net-relevance-not-line-of-sight`、`-net-relationship-approved` | 第 5.4 節 |
| P12 | 物品是實體；`ItemIn{holder, slot}`（`Detach`、`Many`）；撿／丟／搬只在 Match 改、Client 不預測；防複製六條；翻找逐件、預算由 Engine 給機制 | `-inventory-u2-kernel-relationship`、`-inventory-u4`、`-u4-search-budget`；統合宣告 S3、S4、S8 | 第 6 節的掉落 |
| P13 | scene 放戰利品點（位置＋戰利品表名），Match 開局擲骰生成；地上的物品＝`OnGround`、Match 生成、不是 `Placed` | `-inventory-u6`、`-inventory-i2-q1`；統合宣告 S8 | 怪物生成點與掉落同一條路 |
| P14 | 物品的共用形狀以 I4 與統合宣告為準，本卡不另定 | 開卡 brief | 第 6 節只引用、不定形狀 |
| P15 | 隨機的先例：揮拳的片段序號＝`hash(Owner.userId, PlayerCombat.shots)`，隨機只選動畫 | `v8-arch-gyo2-unarmed-punch-random-anim-only`；#397 宣告修訂 9 | 第 6.3 節的種子 |
| P16 | Engine 不承擔工具職能；工具經資料契約交接、自己持有知識＋對齊測試 | `engine-not-tool-duties` | 尋路資料的烘焙放工具 |
| P17 | Linux 主機暫停使用 | `v8-arch-gyo2-linux-hold-1202` | 量測全部寫成實作段才做 |

---

## 2. 第 1 題：怪物是什麼

### 2.1 現況：GYO 只有一種角色，而且判定迴圈只看玩家

| 什麼 | 現況 | 位置 |
|---|---|---|
| 規則裡的角色 | `GameRules` 只有**一個** `character`（「The character whose bones carry the hit shapes」）、一份 `body`、`stats`、`slots` | `games/object_fps_pvp/include/object_fps_pvp/world/Components.hpp:253-276` |
| 判定 | `JudgeShots` 逐一走 `players` 查詢的實體，用 `*rules->character` 擺姿勢（`ComposeBody`）再打膠囊 | `games/object_fps_pvp/src/world/PvpWorld.cpp:606-636`（`:615`、`:622`） |
| 會被打的非玩家 | 只有 `Shootable` 的 collider（靶子），只記實體、核心不扣血 | `Components.hpp:80`；`PvpWorld.cpp:603`；`world/Targets.cpp:143` |
| 部位名 | `hitbox.json` 只認 `head`／`body`／`leg` | `games/object_fps_pvp/src/character/CharacterRig.cpp:266-267` |
| 部位倍率 | `character.json` 的 `health.part_permille` 只讀三個固定欄 | `CharacterRig.cpp:171-173` |
| 移動 | `MovePlayers` 走有 `PlayerInput` 的實體；Client 上只有自己的玩家有輸入，所以 Client 只預測自己 | `PvpWorld.cpp:471-500` |
| 角色的資料 | `characters/player/`：`character.json`（身體、裝備欄、血量）、`hitbox.json`、`animations.animset.json`、`models/` | `assets/object_fps_pvp/characters/player/` |
| 動畫片段 | 角色的片段集是固定的 16 個（`idle`、`walk`、`jog`、`shoot`、`reload`、跳三段、`death`、瞄準三段、受擊兩段、蹲兩段），讀檔時每個都必填 | `games/object_fps_pvp/include/object_fps_pvp/character/CharacterRig.hpp:36-39`；`CharacterRig.cpp:29-31`、`:212-213` |

所以「加怪物」在遊戲層要先解的不只是「角色要能有很多種」（角色表）與「判定迴圈要能走非玩家」：**部位、弱點、骨架、片段集、移動方式現在都是照「人形玩家」寫死的**（見第 2.2 節的缺口表）。這些都是 Object_PvP 的事，不是 Engine 的缺口；但其中「部位」牽動已定的 #365 決定（第 2.2.3 節）。

### 2.2 哪些共用、哪些是每個種類自己的（2026-12-02 改寫；2026-12-03 補源碼證據）

**修訂說明**：第一版把 U1 寫成「共用角色（身體、hitbox、部位、動畫、武器）」。使用者指出：「怪物形狀，弱點都不一樣，你怎麼可能同一套。有寫怪物都沒腳」（2026-12-02，side chat 轉主會話）。第一版的原意是「共用處理流程、各種類有自己的資料」，但沒有把現在寫死的地方列出來，只用「要等 (1c) 的讀檔」帶過；移動寫成「共用 `StepBody`」對沒有腳的怪物不成立；拿 lightyear 的 fps bot（和玩家同形）當證據，證明不了異形怪物。這一節照使用者的指正重寫問題與缺口。2026-12-03 取得 Source SDK 2013 與 DOOM 3 的源碼後，第 2.2.4、2.2.5 節補了遊戲層的證據，U1、U1′ 給出推薦（第 10.2 節）。

#### 2.2.1 問題的新表述

**共用的只有「流程」與「網路同步」**：

```text
打中了哪個碰撞體（形狀）── 屬於這個種類的哪個部位 ── 照這個部位的規則算傷害（(H3) 的欄位語意）── 同步結果
```

**每個種類自己的資料**（程式不預設人形）：

| 每個種類自己的 | 例子 | 現在寫死在哪 |
|---|---|---|
| 骨架與模型 | 爬行者四足、蛇沒有腳、飛蟲有翅膀 | 骨架本來就是每個模型的；但讀角色時片段名固定（上表） |
| 形狀（hitbox）與形狀標籤 | 背上一顆弱點球、尾巴三節膠囊、甲殼 | `hitbox.json` 只認 `head`／`body`／`leg`（`CharacterRig.cpp:266-267`），別的名字報錯 |
| 部位與規則（倍率、血池、會不會致死、擋不擋） | 弱點 3 倍、甲殼 0.2 倍、尾巴打斷但不致死 | 倍率只讀三欄（`CharacterRig.cpp:171-173`）；`HitPart` 是固定 enum（`sim/CombatRules.hpp:18`、`PartRank` `:42`） |
| 片段集與動畫圖 | 蛇只有「蜿蜒」「撲咬」，沒有「瞄準」「蹲」 | 16 個固定片段、都必填（`CharacterRig.hpp:36-39`）；`ComposeBody` 吃玩家的 `Locomotion`、瞄準、蹲（`CharacterRig.hpp:92`） |
| 移動方式 | 走（重力＋move and slide）、飛（沒有重力、三維）、爬牆、鑽地、游 | 只有一種：`MovePlayers` 的 `StepBody`（`PvpWorld.cpp:471-500`），帶重力與墜落傷害 |
| 行為 | 大腦（第 3 節） | — |

所以 **U1 改問**：部位、弱點、骨架、片段集、移動方式都改成每個種類自己的資料時，「規則部位」的定義放在哪裡、移動方式怎麼選（第 10.2 節 U1、U1′）。

#### 2.2.2 缺口：現在的三部位要怎麼拿掉

> **現況（2026-12-22）**：前五列由 [yojinn-io/GYO-Engine#587](https://github.com/yojinn-io/GYO-Engine/pull/587)（`v8-product-pvp-limb-damage-data`） 做完；片段集、移動方式兩列留 M1。以下是研究當時的狀態。

| 地方 | 現在 | 要變成 | 誰做 |
|---|---|---|---|
| `hitbox.json` 的 `part` | 只認三個名字 | 任意字串（形狀標籤），由種類自己宣告 | G6 的 (1c) 讀檔 |
| `HitPart` enum、`PartRank` | 固定四值、頭＞軀幹＞腿 | 部位的索引；同距的優先順序也是資料 | G6 |
| `character.json` 的 `health.part_permille` | 三個固定欄 | 部位清單（每個部位：名字、倍率、血池、致死、擋不擋） | G6（看 U1 定在哪） |
| `ShotRecord`／`HitRecord` 的 `part` | enum 的 u8 | 部位表的索引（Codec 升版）；**哪一張表**看 U1 | G6 |
| Client 的受擊片段、命中標記 | 只分頭與其他（`PlayerAnimation.cpp:171`、`ClientWorld.cpp:972`） | 看部位表的表現標籤 | G6 |
| 片段集 | 16 個固定 | 每個種類宣告自己的片段與動畫圖；玩家的 16 個是「人形玩家」這一種的資料 | 怪物 M1 |
| 移動 | 只有 `StepBody` | 移動方式是種類的資料，每種一個 System（只處理選了它的實體） | 怪物 M1／M2 |

核心 PvP 不受影響的條件：人形玩家這一種的資料＝現在的三部位、16 個片段、走路，結果逐位元相同（S5 基準）。

#### 2.2.3 會不會牽動部位傷害 #365 的決定

會，牽動 L1 的兩個子點（L3、L2 不受影響）：

| #365 的決定 | 內容 | 和「每個種類自己的部位」的關係 |
|---|---|---|
| L1 (1c) 前半 | 每個角色的 `hitbox.json` 宣告自己的形狀標籤 | **一致**，正是這次要的 |
| L1 (1c) 後半 | **模式**的規則表用標籤名對到規則部位；交換內容傳「規則部位在模式表裡的索引」（`limb-damage-research.zh-Hant.md` 1.3、1.5） | **已推翻（`-monster-u1-a`，2026-12-03 使用者本人）**：規則部位改跟種類走，交換內容傳「被打的那個種類的部位表索引」；要跟著改的地方見第 2.2.6 節。原來的衝突：每加一種怪物，每個開怪物的模式表都要列它的標籤；弱點倍率是種類的性質，放在模式不自然。而且 I1 的 F 已經把部位倍率改到角色資料（`v8-arch-gyo2-inventory-i1-f`、`-inventory-i1-approved`；`mode-config-declaration.zh-Hant.md:267`），(1c) 的「規則部位屬於模式」只剩一半成立 |
| L3 (H3) | 程式只實作「部位→血池→死亡條件」的語意，各家規則都是表 | 不衝突；只是表放在哪（種類或模式）由 U1 定 |
| L5 (d) | 每個規則部位標擋／不擋 | 跟著規則部位走；U1 定在種類，它就在種類 |
| L2、L2′ | PV3 的時機與回溯上限 | 不衝突 |

U1 選 (A) 就是**改 #365 L1 後半的決定**；使用者 2026-12-03 已明確同意（AGENTS §2.6，HANDOFF `v8-arch-gyo2-monster-u1-a`）。

#### 2.2.4 移動方式

- Mass：重力只套用在帶 `FMSGravityTag` 的實體（`MassSample/Plugins/MassCommunitySample/Source/MassCommunitySample/Common/Processors/MSMovementProcessors.cpp:33-34`），移動由不同的 processor 組成、實體用 tag 選（`:15-39`、`:74`）。**移動方式是組合出來的，不是一個萬用的控制器**。
- DOOM 3：移動方式是一組固定的種類（`MOVETYPE_ANIM`／`SLIDE`／`FLY`／`STATIC`／`DEAD`，`doom3-files/neo/game/ai/AI.h:54-61`），每種一個函式（`AnimMove`、`SlideMove`、`FlyMove`、`StaticMove`，`neo/game/ai/AI.cpp:2647`、`:2766`、`:3044`、`:3127`），每一幀照實體目前的種類分派（`AI.cpp:1079-1118`）；飛行的參數寫在每隻怪物的定義（`fly_speed`、`fly_bob_*` 等，`AI.cpp:720-729`）。預設是 `MOVETYPE_ANIM`（`AI.cpp:56`），執行中由腳本改（事件宣告在 `AI.h:616`；實作在 `AI_events.cpp`，**沒有下載、未確認**）。
- DOOM 3 的尋路資料也照怪物選：每隻怪物用 `use_aas` 指定一份尋路資料，並檢查自己的大小合不合（`AI.cpp:1295-1312`）；飛行的怪物用同一份資料、另一種走法（`ShowFlyPath` 與 `ShowWalkPath`，`AI.cpp:1323-1327`）。**對 U4 的意思**：尋路資料要能按體型分份（navmesh 本來就要依 agent 半徑烘），飛行另走一種查詢。
- GYO 照這個形：種類資料寫移動方式（`walk`／`fly`／…），每種一個 System；走路的那一個就是現在的 `StepBody`（玩家也用它）。
- **連帶影響尋路（U4）**：Recast 烘的是「可以站的表面」（Godot 的流程從 heightfield 開始，`godot/modules/navigation_3d/3d/nav_mesh_generator_3d.cpp:427-526`），飛行的怪物用不上 navmesh，要三維的格子或直接轉向；voxel 地圖本身就是三維格子，對飛行反而方便（推論）。第 4.5 節的 U4 只涵蓋地面怪物。

#### 2.2.5 源碼證據

**引擎層（本機原有）**：本機 34 個 repo 沒有處理異形或多弱點怪物的遊戲源碼（`rg` 搜 hitgroup、weakpoint、hitbox、hurtbox、damage multiplier、bodypart，命中的都不相關），只有機制：

- **Jolt**：ragdoll 的設定＝一副骨架＋**每個關節一個部件**，部件數跟著骨架（`settings->mParts.resize(skeleton->GetJointCount())`，`JoltPhysics/Samples/Utils/RagdollLoader.cpp:272-276`；型別 `JoltPhysics/Jolt/Physics/Ragdoll/Ragdoll.h:89-99`、`:119-122`），也可以從資料檔讀（`RagdollLoader.cpp:24-32`）；打中後用子形狀的 user data 或 physics material 知道打到哪一塊（`JoltPhysics/Jolt/Physics/Collision/Shape/Shape.h:203-204`、`:249`、`:267-268`）。範例只有人形（`JoltPhysics/Assets/Human.tof`）。
- **Godot**：`PhysicalBone3D` 每一塊綁一根骨頭的名字（`godot/scene/3d/physics/physical_bone_3d.h:38`、`:178`、`:238`、`:262-263`），骨頭清單是骨架自己的，沒有固定的部位列舉。
- 第一版引的 lightyear fps bot（`examples/fps/src/server.rs:86-114`）和玩家同形，**只證明「NPC 和玩家走同一條命中與網路流程」**，撤回當作 U1 的證據。

**遊戲層（2026-12-03 取得，第 11.2.1 節）**：

- **Source SDK 2013**（Half-Life 2 的 NPC）——形狀是模型的資料，部位是固定的人形列舉，異形靠程式覆寫：
  - 每個模型帶幾組 hitbox（`numhitboxsets`、`pHitboxSet`，`source-sdk-2013-files/src/public/studio.h:2169-2177`）；一組＝名字＋一串 hitbox（`mstudiohitboxset_t`，`:1686-1694`）；每個 hitbox＝綁一根骨頭、一個盒子、一個**群組號**與名字（`mstudiobbox_t`，`:453-461`）。所以「打中哪個形狀」完全是模型的資料，數量不固定。
  - 群組號卻是全遊戲共用的固定列舉，而且是人形的：`HITGROUP_GENERIC`／`HEAD`／`CHEST`／`STOMACH`／左右手／左右腳／`GEAR`（`src/game/shared/shareddefs.h:376-384`）。
  - 倍率跟著群組號、放在遊戲規則（全域設定 `sk_npc_head` 2、其餘 1，`src/game/server/ai_basenpc.cpp:184-188`），由 NPC 的虛擬函式 `GetHitgroupDamageMultiplier` 回傳（`:1093-1121`），列舉外的號碼一律 1 倍（`:1117-1118`）；受傷入口 `TraceAttack` 照群組號套倍率（`:1125-1185`）；受擊動作也照群組號選（`GetFlinchActivity`，`:427-462`）。
  - 異形 NPC 都靠**程式**覆寫，不靠資料：Strider（三腳巨型機械）只有群組號是 `HEAD` 的形狀吃子彈、其他一律 0.01（`src/game/server/hl2/npc_strider.cpp:3000-3049`，判斷在 `:3040-3046`），不是用 hitbox 打到的射線一律當成 `HEAD`（`:4167-4177`）——**它的弱點借用了人形的「頭」這個名字**；Antlion Guard 只照傷害種類減傷、不分部位（`npc_antlionguard.cpp:2281-2302`）；Headcrab 只處理重力槍（`npc_headcrab.cpp:2016-2041`）。
- **DOOM 3**（蜘蛛型、飛行等多種非人形怪物）——部位名、數量、倍率全是每隻怪物自己的資料，共用的只有查表：
  - 每隻怪物的定義用 `damage_zone <名字>` 把一串關節歸到一個區域（名字任意、數量不固定），用 `damage_scale <名字>` 給區域倍率；讀進來變成「每個關節屬於哪個區域、倍率多少」兩張表（`SetupDamageGroups`，`doom3-files/neo/game/Actor.cpp:2316-2358`；欄位 `Actor.h:221-222`）。
  - 受傷時用「打中的關節」查倍率（`GetDamageForLocation`，`Actor.cpp:2365-2371`；入口 `Damage` 在 `:2155-2195`，`:2178` 套倍率）。打中的位置怎麼換成關節號，在投射物的程式（`Projectile.cpp`，**沒有下載、未確認**）。
  - 受擊動作照區域名找 `pain_<區域名>`，模型沒有這個片段就退回 `pain`（`Actor.cpp:2257-2289`）：**片段集是每個模型自己的，程式只約定命名、缺了有退路**。
  - 名字只有 `head` 有一處特別用途（把頭的關節併進 head 區域，`Actor.cpp:670-680`）；倍率沒有任何寫死的部位。
  - 每隻怪物的骨架與 ragdoll 也是自己的（定義裡的 `ragdoll` 檔，`Actor.cpp:1063-1071`；物件用的 `articulatedFigure`，`AFEntity.cpp:594-603`）。

**比較**：

| | Source 2013 | DOOM 3 | Jolt／Godot（機制） |
|---|---|---|---|
| 形狀集合 | 模型的資料，數量不固定 | 模型＋怪物定義，跟著骨架 | 跟著骨架 |
| 部位（群組／區域）名 | **全遊戲固定的人形列舉** | **每隻怪物自己取名，數量不固定** | 骨頭名 |
| 倍率放哪 | 遊戲規則的全域設定＋NPC 類別的程式 | 每隻怪物的定義 | — |
| 異形或弱點怎麼表達 | 程式覆寫；借用 `HEAD` 當弱點 | 資料：多一個區域、給倍率 | — |
| 受擊動作 | 照固定列舉選 | `pain_<區域名>`，缺了退回 | — |
| 交換或記錄的「打中哪」 | 群組號＋hitbox 號 | 關節號 | 子形狀的 user data |

**結論**：兩家都證實「**形狀集合是每個模型的資料**」；分歧在**部位與倍率**。Source 把部位釘成人形列舉，結果遇到三腳巨型機械也得借「頭」當弱點、靠程式覆寫——正是使用者 12-02 指出的問題的成熟版本；DOOM 3 讓每隻怪物自己定區域名與倍率，共用程式只做「關節→區域→倍率」與「區域名→受擊片段（缺了退回）」，非人形怪物不用寫程式。GYO 的 I1 F 已經把倍率搬到角色資料，方向和 DOOM 3 一致。所以推薦 U1 (A)；使用者 2026-12-03 已定 (A)（第 10.2 節）。兩家都沒有「模式改寫部位規則」這一層（DOOM 3 是單人遊戲；Source 的全域設定是難度，不是模式），(C) 的模式覆寫沒有證據，等真的有模式要它再加。

#### 2.2.6 #365 L1 後半被推翻後要跟著改的地方（只列、不改）

> **現況（2026-12-22）**：程式表 12 列與文件表由 [yojinn-io/GYO-Engine#587](https://github.com/yojinn-io/GYO-Engine/pull/587)（`v8-product-pvp-limb-damage-data`） 做完；已在冷庫的文件不改。逐項對照見 `limb-damage-data-declaration.zh-Hant.md` 第 8.4 節。以下是研究當時的狀態。

使用者 2026-12-03 定 U1 (A)（HANDOFF `v8-arch-gyo2-monster-u1-a`）。下列位置**本卡不動**，等怪物線開實作卡（M1，前置 G6）時由那張卡同批改。行號以 gyo2 `c941283ac` 讀的為準，開卡時要重新讀。

**文件**（`docs/architecture/target/v2/` 下）：

| 位置 | 現在寫的 | 要改成 |
|---|---|---|
| `limb-damage-research.zh-Hant.md:102`（1.3 表的 (1c) 列） | 模式的規則表用標籤名對到規則部位；交換內容傳模式表的索引；Client 和 Match 的模式表必須相同 | 種類資料宣告標籤→部位與規則；交換內容傳種類部位表的索引；兩端要相同的是種類資料（`characterDigest`） |
| `limb-damage-research.zh-Hant.md:120-123`（1.4 第 1、2 點） | 模式帶傷害規則表（每個規則部位的欄位） | 部位的欄位在種類；模式只帶整體規則（用不用部位血池、有沒有總血量） |
| `limb-damage-research.zh-Hant.md:127-133`（1.5 推薦） | 第 4 點「核心模式的表把標籤對到三個規則部位、不列的形狀＝不判」 | 核心 PvP 的三部位改由「人形玩家」這一種的資料宣告；加註被 `-monster-u1-a` 推翻 |
| `limb-damage-research.zh-Hant.md:415`、`:449`（L1 的選項與決定列） | (1c)：角色宣告標籤、模式表對到規則部位 | 加註後半被 `-monster-u1-a` 推翻 |
| `limb-damage-research.zh-Hant.md:429`（要同步的批次表那一點） | `HitPart::Arm` 改成 (1c) 的寫法 | 照 U1 (A) |
| `mode-config-declaration.zh-Hant.md:267`（G6 那一列） | 規則表 `damage`：(H3) 的欄位、(d) 的擋／不擋、形狀標籤 → 規則部位；`HitRecord::part` 改成傳表的索引 | 欄位、擋不擋、標籤→部位都移到種類；`part` 傳種類部位表的索引；模式的 `damage` 只留整體規則 |
| `mode-config-declaration.zh-Hant.md:18`、`:198` | (1c) 的摘要；角色形狀進 digest | 摘要加註；`:198` 的方向（角色進 `characterDigest`）不變 |
| `rebuild-batch-plan.zh-Hant.md:153`（肢體傷害 (3) 那一列） | 「`hitbox.json` 標籤＋模式規則表，交換內容傳表索引、模式表進內容比對」 | 標籤＋種類的部位表；交換內容傳種類部位表的索引；比對靠 `characterDigest` |
| `inventory-equipment-research.zh-Hant.md:220`（護甲護哪些部位） | 部位的名字來自 L1 (1c) 的模式表 | 部位的名字來自種類資料；護甲只對有那個部位名的種類生效（I6 開卡時定細節） |
| `inventory-equipment-research.zh-Hant.md:151`（`Item` 的索引說明） | 「像 L1 (1c) 部位用表索引上 wire」 | 比喻改成種類的部位表 |
| `inventory-integration-declaration.zh-Hant.md:210`、`inventory-i1-declaration.zh-Hant.md:315` | `health.part_permille` 的三個固定欄 | 改成部位清單（每個部位：名字、倍率、血池、致死、擋不擋）；方向和 I1 F 一致，只是欄位變成清單 |

**程式與資料**（gyo2；都是 G6 本來就要改的三部位寫死處，U1 (A) 決定的是改成「種類的部位表」而不是「模式表」）：

| 位置 | 現在 | 要改成 |
|---|---|---|
| `games/object_fps_pvp/include/object_fps_pvp/sim/CombatRules.hpp:18`（`HitPart` enum）、`:42`（`PartRank`）、`:59`、`:67` | 固定四值、頭＞軀幹＞腿 | 種類部位表的索引；同距的優先順序也是種類資料 |
| `games/object_fps_pvp/src/sim/CombatRules.cpp:13-19`（`ShotDamage`）、`:43-48`（`PartRank`） | 照 enum 選三個倍率 | 照種類部位表的那一列算 |
| `games/object_fps_pvp/src/character/CharacterRig.cpp:166-173` | 只讀 `part_permille` 的 head／body／leg | 讀部位清單 |
| `games/object_fps_pvp/src/character/CharacterRig.cpp:266-267` | `hitbox.json` 只認三個名字，別的報錯 | 任意標籤，對到種類宣告的部位 |
| `games/object_fps_pvp/include/object_fps_pvp/character/CharacterRig.hpp:45`、`:55` | 形狀帶 `sim::HitPart` | 形狀帶部位索引 |
| `games/object_fps_pvp/include/object_fps_pvp/world/Components.hpp:90`（`ShotRecord::part`）、`:102`（`HitRecord::part`） | enum 的 u8 | 種類部位表的索引 |
| `games/object_fps_pvp/src/world/PvpWorld.cpp:221-249`（`ShotCodec`、`HitCodec`） | 寫讀 enum | 寫讀索引（Codec 升版）；索引的意思由被打的實體的種類決定，Client 用同一份種類資料解讀；超出表的索引當「其他」（解碼不檢查範圍，`limb-damage-research.zh-Hant.md:102`） |
| `games/object_fps_pvp/include/object_fps_pvp/sim/PlayerAnimation.hpp:77`、`src/sim/PlayerAnimation.cpp:171` | 受擊片段只分頭與其他 | 看部位的表現標籤（DOOM 3 的「`pain_<部位名>`、缺了退回」是參考，第 2.2.5 節） |
| `games/object_fps_pvp/src/client/ClientWorld.cpp:891`、`:1158` | 頭的位置、命中標記只認 `HitPart::Head` | 看部位的表現標籤 |
| `assets/object_fps_pvp/characters/player/character.json`（`health.part_permille`）、各角色的 `hitbox.json` | 三個固定欄、三個名字 | 部位清單；人形玩家這一種保留 head／body／leg，結果逐位元相同（S5 基準） |
| `games/object_fps_pvp/docs/mutations.json`（8 處 `find` 含 `HitPart`，例如 `:64`、`:182`、`:2866`、`:5414`、`:6494`） | 對 enum 的突變 | 照新程式改 `find`／`replace`（突變重跑範圍照 D184） |
| 測試：`tests/object_fps_pvp/AnimationTests.cpp`、`RulesTests.cpp`、`client/ClientTests.cpp`、`script/CorePvpScript.cpp`、`world/InventoryTests.cpp`、`world/TargetTests.cpp`、`world/WorldTests.cpp` | 用 `HitPart` 或 `part_permille` | 照新形狀改寫；核心 PvP 的結果不變是驗收 |

#### 2.2.7 第一隻怪物先用方塊佔位：沒有骨架時怎麼成立（2026-12-03）

**決定**：#423 骨骼動畫盤點的 Q5，使用者原話「先用方塊站位置。後續我會給你替換用的模型和動畫。」（HANDOFF `v8-research-anim-inventory-q1-q5`）。比過、沒選的：(A) UAL2 的人形 `Zombie_*`、(B) 找四足素材、(C) 兩種都做（卡片原推薦）。理由：先不在外觀上花工夫，等正式素材。

**同日補充**，原話：「補充：雖然怪物是方塊，但是要有的機能也要有，只不過沒有動畫和模型。」——方塊只是外觀；移動、攻擊、受擊、部位、死亡、掉落都照做，缺的只有動畫和模型。所以方塊不是「簡化版的怪物」，而是**檢驗怪物系統不靠動畫與模型也完整**的第一個種類（第 2.2.8 節）。

**對怪物系統的要求**：一開始就不能假設人形骨架，也不能假設**有**骨架。部位、移動、受擊要在「方塊（沒有骨架）」上成立，日後換上任意骨架時**只換種類的資料**，部位表、大腦、掉落、網路都不動。

**U1 (A) 在方塊上怎麼表達**——把「形狀掛在哪」和「形狀屬於哪個部位」分開：

| 項目 | 有骨架的種類（日後） | 方塊（第一期） | 根據 |
|---|---|---|---|
| 形狀掛在哪 | 某根骨頭（球）或兩根骨頭之間（膠囊） | **實體本身**（沒有骨頭，形狀跟著實體的位置與朝向） | Jolt 打中後用子形狀的 user data 認部位，不必經過骨頭（`Shape.h:203-204`、`:249`） |
| 部位 | 種類的部位表；形狀帶部位名 | **同一張表的寫法**：例如整個方塊是 `body`，頂上一顆小球是 `core`（弱點 3 倍）；也可以只有一個部位 | DOOM 3 的區域名、數量由怪物定義決定（`Actor.cpp:2316-2358`） |
| 沒有對到部位時 | 照表 | 照表；一個部位都沒寫＝整體 1 倍 | DOOM 3：位置不在表內時倍率 1、區域名空（`Actor.cpp:2366-2367`、`:2379`） |
| 受擊表現 | `hit_<部位名>`，缺了退回 `hit`（Q2 已定，照 DOOM 3） | 沒有片段：退回到「沒有片段」這一級——不播動作，只有命中標記與聲音（日後可加閃色） | DOOM 3 的退路一路退到 `pain`（`Actor.cpp:2257-2289`）；GYO 多一級「沒有片段」 |
| 片段集與動畫圖 | 種類宣告自己的片段 | **空的**：不跑動畫、不需要模型檔 | — |
| 移動方式 | 任一種（U1′ (A)） | 走（現在的 `StepBody`，速度推動、帶重力）；**不靠動畫的 root motion** | DOOM 3 的移動有靠動畫的 `MOVETYPE_ANIM` 與靠速度的 `MOVETYPE_SLIDE` 兩種（`AI.h:54-61`），沒有動畫的種類只能選後者 |
| 命中判定擺姿勢 | 照動畫擺骨頭再放形狀 | 不擺：形狀直接照實體的位置與朝向放（比擺姿勢便宜） | — |
| 網路、大腦、掉落、屍體 | 不受影響 | 不受影響 | 第 3、5、6 節 |

**方塊的部位寫成資料的樣子**（示意，格式在 M1 定；欄位名未定）：

```text
characters/box_crawler/
  character.json   大小 0.8×0.6×1.2 m（沒有模型，大小直接寫）、移動方式 walk、速度
                   部位表：body（1 倍、致死）、core（3 倍、致死）、shell（0.2 倍、擋子彈＝L5 (d)）
  hitbox.json      形狀：box  掛在實體  大小同上            → body
                         sphere 掛在實體  偏移 (0, 0.7, 0) 半徑 0.15 → core
                         box  掛在實體  前面一片薄板          → shell
  （沒有 animations、沒有 models）
```

一隻方塊可以有好幾個部位：部位是「形狀上的標籤＋種類的部位表」，和骨頭無關；判定照舊是「打中哪個形狀→它的部位→部位表的規則」。Client 上把弱點畫成不同顏色的小方塊或球，就看得出來打哪裡（畫法是表現，跟著形狀走）。

**換上正式模型時**：種類資料多了模型、骨架、片段集，形狀改掛到骨頭上；**部位名照舊**的話，部位表、交換內容（種類部位表的索引）、大腦、掉落表都不改。部位清單有變（例如多了尾巴），種類的 digest（`characterDigest`）跟著變，兩端靠內容比對擋下不一致——不需要別的機制。

**現在寫死要骨架的地方**（遊戲層；和第 2.2.2 節的三部位缺口同一批改，M1）：

| 位置 | 現在 | 方塊要的 |
|---|---|---|
| `games/object_fps_pvp/src/character/CharacterRig.cpp:273`、`:276-277` | `hitbox.json` 的形狀必須寫 `bone` 或 `from`／`to`，查不到骨頭就報錯 | 不寫骨頭＝掛在實體本身；形狀種類多一個盒子（方塊的外形） |
| `CharacterRig.cpp:251-253` | 角色必須有身體模型，從模型量高度，沒有就報錯 | 沒有模型時，大小直接由種類資料給 |
| `CharacterRig.cpp:213`、`:226`（`kClipNames`，`CharacterRig.hpp:36-39`） | 16 個片段都必填 | 片段集是種類宣告的，可以是空的（玩家這一種仍是 16 個） |
| `CharacterRig.hpp:45-60`（`HitShapeDefinition`、`HitShape`） | 形狀用 node 號 | 形狀的掛點是「實體本身或某根骨頭」 |

**已有的先例**：靶子就是方塊（`world/Targets.hpp:46` 的 `TargetShape`：大小、位置、朝向；`Components.hpp:80` 的 `Shootable`）。但靶子是 scene 物件、不複製、沒有部位、不會動，**不能直接拿來當怪物**；能借的是「方塊的畫法與碰撞」。

#### 2.2.8 方塊也要有完整功能：攻擊、受擊的時間點由規則表驅動（2026-12-03）

**問題**：有動畫時，「爪子揮到最低點那一刻才算打中」可以掛在動畫的某一格上；方塊沒有動畫，這個時間點要從哪來。

**兩種做法的成熟例子**：

- **動畫驅動**——DOOM 3：發射投射物的時間點寫在動畫的影格指令裡（`FC_LAUNCHMISSILE`，開局時從每個動畫找出那一格與骨頭，`doom3-files/neo/game/ai/AI.cpp:3938-3955`）；怪物被藏起來時動畫不更新，為了讓影格指令照樣觸發，還得另外推進動畫（`AI.cpp:1136-1139` 的註解：「UpdateAnimation won't call frame commands when hidden」）。**代價**：玩法的時間點綁在動畫上，沒有動畫就沒有攻擊；換一套動畫，攻擊節奏就跟著變；伺服器必須跑動畫。（近戰 `Event_AttackMelee` 由誰在哪一格呼叫在腳本與動畫檔裡，**沒有下載、未確認**。）
- **規則驅動**——GYO 自己的武器已經這樣：`cooldown_seconds`、`reload_seconds` 寫在武器規則表，Match 用 `TicksFor` 換成步數（`games/object_fps_pvp/include/object_fps_pvp/sim/WeaponRules.hpp:5-8`、`:29-45`（`reloadSeconds` `:31`、`cooldownSeconds` `:41`）；`sim/CombatRules.hpp:34-36`）；`body_action` 只選「上半身播什麼」（`WeaponRules.hpp:25-26`），動畫是表現，不決定什麼時候開槍。

**推薦（卡片自判 S8）**：怪物照 GYO 武器的做法，**玩法的時間點全部寫在規則表**，動畫只是表現、日後配合規則的時間：

| 功能 | 由什麼驅動（規則表的欄位，示意） | 方塊的表現 | 換上模型後 |
|---|---|---|---|
| 攻擊 | 每招一列：`windup_seconds`（預備）→ 判定的那一步（範圍、角度、打哪個部位、數值）→ `recovery_seconds`（收招）、`cooldown_seconds`；大腦選招、Match 照 tick 推進 | 預備時變色或縮放（「要咬了」的預告），判定那一步閃一下 | 播對應片段，**片段長度配合規則時間**（放慢或加快），不是反過來 |
| 受擊 | 部位表每個部位可帶 `stagger_seconds`（硬直）：期間大腦不出招、移動減速 | 閃色、被打的部位閃 | Q2：`hit_<部位名>` 有就播，沒有退回 `hit` |
| 移動 | 速度、轉身速度、移動方式（U1′ (A)） | 方塊平移、轉向 | 走路片段照速度混合（Q1 的 8 方向混合） |
| 死亡 | 生命歸零那一步就生成屍體實體、搬物品（I4）；倒地時間若要有，也是規則表的秒數 | 方塊消失、原地出現屍體（容器方塊） | 死亡片段（Q3：用已同步的值選一段），播在屍體上 |
| 部位 | 第 2.2.7 節（形狀上的標籤＋種類的部位表） | 弱點畫成不同顏色 | 形狀改掛骨頭 |
| 掉落 | 第 6 節 | 照 I4 | 照 I4 |

**為什麼這樣選**：

1. 使用者要方塊也有全部功能；動畫驅動下方塊根本打不了人。
2. Match 不必為了時間點跑動畫（`AnimateMonsters` 只為了擺命中姿勢才需要；方塊連這個都不需要）。
3. 攻擊節奏是平衡的一部分，放在規則表才能進 `rulesDigest`、讓模式或種類調整；綁在動畫上，換素材就改了平衡。
4. 網路上 Client 只要知道「哪一招、從哪一步開始」（動作狀態＋開始 tick，第 5.2 節已列要複製的「動作」），就能用同一張表算出預告與收招，方塊和模型都一樣。

**不選動畫驅動的代價**：日後拿到的動畫，揮擊最低點未必剛好在 `windup_seconds`；要嘛調規則表的秒數、要嘛縮放片段。這是素材對齊的工作，不影響系統。若之後真的要「動畫一格一格決定判定」（格鬥遊戲式），再加「規則時間由片段標記算出來」的工具，執行期仍讀規則表。

### 2.3 資料放哪

照 P6，模型與身體放 `characters/<name>/`。剩下的問題是**行為**與**掉落**綁在哪裡。三份資料各有自己的擁有者：

```text
assets/object_fps_pvp/
├── characters/crawler/      角色（骨架、hitbox、部位、片段集、移動方式、裝備欄）——每個種類自己的資料（第 2.2 節）
├── brains/crawler/brain.json   行為（狀態、轉移條件、感知距離、攻擊資料）——新
├── loot/…                   掉落表——形狀歸 I4／I7（P14），本卡不定
└── scenes/<arena>.json      生成點（玩法組 monsters，位置＋生成的是什麼）
```

**生成的「是什麼」**有兩種寫法；使用者 2026-12-02 定 **(A)**（第 10.2 節 U2）：

- **(A) 生成表組合**：scene 的生成點指一張生成表（`spawns/<t>.json`），表裡每一列＝角色＋大腦＋掉落表＋權重。角色、大腦、掉落各自是遊戲內容（像武器規則表、物品定義表），生成表才把它們綁在一起；同一個 `raider` 角色換一個大腦就是友軍或寵物。
- **(B) 怪物定義檔**：`monsters/<m>/monster.json` 一次寫角色、大腦、掉落表；生成點指怪物名。檔案少、好讀，但「同一模型換一種行為」要多一份定義檔。

兩種都合 P6（不開 `enemies/`、模型不綁玩法）。DayZ 是「生成點與 `types.xml` 分開」（`v8-arch-gyo2-inventory-i2-q1` 的網路查證），接近 (A)。

### 2.4 怎麼生成（擺放點、刷新、波次），由模式配置控制

照 P4、P5、P13，和 I2 的擺放點同一條路：

| 項目 | 做法 | 先例 |
|---|---|---|
| 擺放 | scene 的玩法組 `monsters`：生成點（位置、朝向、指向生成表或怪物名、數量）；`id` 從 301 起（scene 格式第 3 節的慣例） | `pickups` 從 201 起（`games/object_fps_pvp/docs/scene-format.zh-Hant.md:45-46`） |
| 生成 | Match 開局（或觸發時）生成怪物實體、Server 配號、照一般實體複製；不是 `Placed`（Client 不該事先知道） | I2 Q1 A、U6 |
| 刷新、波次 | 模式的 `sets.monsters` 設定：總數上限、死後幾秒補、波次表（第幾秒、哪些生成點、幾隻）；地圖不決定規則 | 擺放點的 `respawn`（I2 Q5）；模式配置第 3.2 節 `sets` |
| 開關 | 模式沒列 `monsters` 就不生成、不跑 AI、不複製（R1：「不同步靠沒有值」） | `mode-config-declaration.zh-Hant.md` 第 4 節第 2 點 |
| 大地圖的佔位 | `.gox` 的「M1～M6」圖層是怪物佔位；照「地圖＝幾何、場景＝放在幾何上的東西」，由工具匯入時轉成 scene 的生成點，不烘進碰撞 | `big-map-declaration.zh-Hant.md:143` |

Mass 的生成也是「生成點資料產生器」與「生成 processor」分開（`…/Common/Misc/ThisLocationSpawnDataGenerator.h:15-60`、`:44-46`）。

---

## 3. 第 2 題：AI 決策

### 3.1 四種做法各適合什麼

| 做法 | 適合 | 不適合 | 在 ECS 裡的形狀 |
|---|---|---|---|
| **狀態機（FSM／階層 FSM）** | 狀態少、轉移清楚（巡邏→查看→追擊→攻擊→回去）；大量怪物 | 狀態一多，轉移線爆炸（階層化可以緩解） | 一個欄位存目前狀態；每個狀態一段邏輯 |
| **行為樹（BT）** | 有順序的動作（找掩體→換彈→探頭）、Boss 的招式組合 | 「每 tick 從根重跑」的成本；事件驅動版要黑板與中斷 | 樹是資料、每隻一個游標；bevy_behave 把節點變成實體（**未確認**） |
| **效用 AI（utility）** | 很多可選行為、要「看起來聰明」的權衡（餓了又被攻擊） | 分數曲線要調；可除錯性差 | 每個行為一個評分 System，選最高的；big-brain 的 Scorer／Action（**未確認**） |
| **GOAP** | 少數重要 NPC 的長鏈計畫 | 大量怪物（每隻要做規劃搜尋）；資料難寫 | 世界狀態的符號表＋A* 規劃 |

Unreal 的 StateTree 是「階層狀態機＋每個狀態的選擇條件」的混合，MassSample 稱它「lightweight generic statemachine」（`MassSample/README.md:1205`）；它的 task 讀寫 fragment（`MSNavMeshMoveTask.cpp:15-20`）。

### 3.2 狀態在 ECS 裡放哪：三家的比較

| 來源 | 做法 | 位置 |
|---|---|---|
| Unity Entities | 列出三種：每個狀態一種 archetype（tag／shared component）、同 archetype 用 enableable 或每狀態一個 job 過濾、同 archetype 用 enum 在一個 job 裡分支；並說**單一 job 分支最簡單**，先做再量 | `com.unity.entities/Documentation~/state-machine.md:9-30`、`:59` |
| flecs | 狀態＝exclusive 關係（加第二個目標會取代第一個），enum 自動是 exclusive pair；v4 用 `DontFragment`＋`Exclusive` 免得換 table | `flecs/examples/cpp/relationships/enum_relations/src/main.cpp:4-16,42-43`；`flecs/docs/MigrationGuide.md:492-501`；作者文章「Why storing state machines in ECS is a bad idea」（`flecs/docs/Docs.md:46`，文章本身未讀） |
| Bevy | 只有 App 層級的 `States`（`State<S>` 是 Resource，`crates/bevy_state/src/state/resources.rs:56-58`），沒有每個實體的狀態機；範例用 observer 驅動行為（`examples/ecs/observers.rs:93,163-172`） | — |
| GYO | `state_machine` Module 是 Resource 層級（像 Bevy `States`）；Kernel 有 Message、Event／Observer、Hook | `engine/modules/state_machine/include/engine/state_machine/`；`engine/ecs/kernel/include/engine/kernel/Registry.hpp:245-280,350` |

**判斷**：狀態放在怪物身上的一個 component 欄位（`Brain{state, since}`），不用「每個狀態一個 component」——後者每次轉移都改 archetype，而 GYO 的 Kernel 沒有 enableable component。這和 Unity 的建議一致；偏離 flecs 的 exclusive pair（GYO 沒有 `DontFragment`，要另做就是改 Kernel，沒必要）。

### 3.3 決策頻率與大量怪物的開銷

| 手段 | 別家 | GYO 現況 |
|---|---|---|
| 整組 System 降頻 | Bevy `on_timer`（`crates/bevy_time/src/common_conditions.rs:36`，用法 `examples/ecs/observer_propagation.rs:14`）；flecs `ecs_set_rate`／`ecs_set_interval`（`flecs/include/flecs/addons/timer.h:112,204`）；Unity `IRateManager`（`com.unity.entities/Unity.Entities/RateUtils.cs:29-48`） | Kernel 的條件可以帶一個登記時給的值（`Conditions.hpp:1-13`），所以「`Tick % N == k`」寫得出來；Bevy 的 `on_timer` 在條件裡存計時器（`FnMut`），GYO 的條件不能捕獲（`v8-arch-gyo2-mode-config-kernel-step`），改讀 `world_time` 的 Tick 即可，不用補 Engine |
| 每隻錯開（time slicing） | Unity 文件：用 shared component 把實體分到不同幀（`Documentation~/performance-chunk-allocations.md:37`，只有文字） | 遊戲層：`(EntityId + Tick) % N`，思考 System 只處理這一份 |
| 依距離分級（LOD） | Mass 的 LOD 與表現切換（`…/Common/Traits/MSBasicVisualizationTrait.cpp:13-16`；可變 tick 率在 Mass 本體，**未確認**） | 遊戲層：離所有玩家都遠的怪物「睡著」（不思考、不尋路、不送） |
| 事件喚醒 | Mass Signal：射擊 processor 收集被打的實體、`SignalEntities`，訂閱的 processor 只處理被點名的實體（`…/ProjectileSim/Processors/MSProjectileSimProcessors.cpp:104-106`；`…/MSProjectileHitObservers.cpp:153-189`） | Kernel 的 Message（聽覺：「這裡有聲音」）與 Observer（被打）就夠 |

**執行緒**：GYO 的 WorldExecutor v1 只有 Serial（LIM-2，`engine/ecs/kernel/include/engine/kernel/WorldExecutor.hpp:60`）。AI、感知、尋路全在 Match 的一條執行緒上，怪物數的上限要量（第 9 節 M3 的量測），不在研究段推數字。

### 3.4 建議

**(A) 資料化的階層狀態機（StateTree 型），選擇處可用效用分數**——推薦。

- 狀態、轉移條件、每個狀態的參數都寫在 `brain.json`；程式只實作「條件」與「動作」的種類（看到目標、聽到聲音、血量低於、距離小於…；巡邏、查看、追擊、近戰、射擊、逃跑…）。
- 同一層有多個可進的狀態時，用分數選（效用 AI 的那一半），不寫死先後。
- 思考（評估轉移）低頻、錯開；執行（移動、轉向、攻擊）每 tick。思考寫意圖（目標點、看向、攻擊鍵），執行交給種類選的移動方式與攻擊的 System（第 2.2.4 節）。
- 理由：大量怪物時便宜（一個欄位＋分支）；資料可讀；Boss 的招式也能用子狀態表達；和 Mass「StateTree task 寫目標、移動 processor 執行」同形。

替代：

- **(B) 行為樹**：Boss 或複雜敵人表現力較好；大量怪物時每 tick 的樹走訪較貴，要事件驅動才划算。可以之後當成某一種狀態的「動作」掛進 (A)，不必二選一。
- **(C) 純效用 AI**：每隻每次思考要評分所有行為；行為一多可除錯性差。
- **GOAP 不推薦**做為通用框架：成本與資料難度都不合「大量怪物」；Boss 需要時再說。

Bevy 本體沒有 AI 框架（偵察 grep `crates/` 與 `examples/` 無結果）；生態有 big-brain（效用）、bevy_behave（行為樹），本機沒有、**未確認**。所以這一塊沒有「照 Bevy」可照，(A) 是照 Mass／Unity 的形狀做在遊戲層。

---

## 4. 第 3 題：感知與尋路

### 4.1 感知

| 感官 | 做法 | 用到的機制 | 缺口？ |
|---|---|---|---|
| 視線 | 視野角＋距離先篩，再對 `Walls` 打射線 | `Physics3d::CastRay(query, ray, maxT, filter)`（`engine/modules/physics_3d/include/engine/physics_3d/SpatialQuery.hpp:105-121`）；`Walls` 查詢（`world/Sight.hpp:27-28`） | 無 |
| 聽覺 | 開槍、腳步、門響發一個 Message（位置、響度）；怪物在範圍內就記下 | Kernel Message（`Registry.hpp:245`） | 無 |
| 記憶 | `LastKnown{位置, tick}`、目標的 `EntityId`；過期就忘 | 一般 component；目標死了自動解除可用 Kernel 通用關係的「鎖定目標」場景（#387 用來驗證的六個場景之一） | 無 |
| 誰在附近 | 怪物找玩家：玩家只有幾個，直接走過去 | `Query` | 現在無；玩家與怪物都多時見 4.3 |

lightyear、Unity Netcode、replicon 都**沒有**內建的感知；三家的相關性也都不用視線（`v8-arch-gyo2-net-relevance-not-line-of-sight` 的對照）。感知是遊戲規則。

### 4.2 尋路：三家怎麼做

| 來源 | 烘焙 | 查詢 | 動態障礙 | 位置 |
|---|---|---|---|---|
| **Godot**（本機 4.8 beta） | Recast（只有 `Recast/`，zlib，336 KB）：heightfield → 過濾 → compact → 侵蝕 → region（Watershed／Monotone／Layers）→ contour → poly mesh；可在執行期、可丟到 worker；分塊烘焙＝每塊一個 region，`border_size` 讓邊對齊，再由 map builder 接邊 | **自己的 A\***（在多邊形上），funnel 後處理；沒有 Detour | 障礙物 `carve_navigation_mesh`（`rcMarkConvexPolyArea`）；避讓用 RVO2（Apache 2.0） | `godot/modules/navigation_3d/3d/nav_mesh_generator_3d.cpp:40`、`:427-526`、`:199-230`、`:398-401`；`…/nav_mesh_queries_3d.cpp:344`、`:195-206`；`godot/thirdparty/README.md:1014-1023`；`godot/servers/navigation_3d/navigation_server_3d.h:64-310`；`…/nav_agent_3d.h:63-64` |
| **Godot 的格子 A\*** | — | `AStarGrid2D`（含 JPS）、`AStar3D`（圖） | `set_point_solid` | `godot/core/math/a_star_grid_2d.h:37`、`:71`、`:212`；`godot/core/math/a_star.h:41` |
| **Unreal Mass** | navmesh（引擎本體，本機沒有）；MassSample 的 StateTree task 在 navmesh 上找隨機點 | 同左 | — | `MassSample/…/Experimental/Navigation/MSNavMeshMoveTask.cpp:22-38`；Unreal 用 Recast＋Detour：**未確認** |
| **Bevy** | 本體沒有；生態 vleue_navigator（polyanya）、oxidized_navigation（Rust 的 Recast 式分塊烘焙）——本機沒有、**未確認** | — | — | 偵察 grep `bevy/crates/`、`examples/` 無結果 |

本機所有 repo 裡**沒有 Detour**（偵察以 `find` 搜過）。

### 4.3 GYO 的地圖能不能生成尋路資料

可以，而且資料就在工具手上：

- 工具 `tools/voxel_map_editor` 讀 `.gox`（`src/GoxImport.cpp`）、持有完整的格子（`include/voxel_map_editor/Grid.hpp`，`gyo.voxel_grid`），烘出「面＋碰撞盒」寫成 `gyo.voxel_map`。
- Engine 的 `voxel_map` Module 只讀、驗證、展開；它看到的是合併過的碰撞盒（`engine/modules/voxel_map/include/engine/voxel_map/VoxelMap.hpp:176`、`:229`），不是原始的格子。
- 所以照 P16，**尋路資料由工具烘**、寫成另一份資料契約；Engine 只讀它、回答查詢。Recast 本來就是把幾何體素化成 heightfield 再做（Godot 的流程第一步就是 `rcCreateHeightfield`），從格子直接產 heightfield 甚至比從三角形快、沒有取樣誤差（推論）。
- 規模：`Kiriyu_Extraction_250m` 是 500×500×64 格（`big-map-declaration.zh-Hant.md:140`）。若直接在格子上做 A\*，可走面約 25 萬格×層數；一次長路徑的搜尋很重，要分層（HPA\*，以 16×16 的區塊做抽象）。navmesh 把大片空地合成少數多邊形，節點少得多（推論，量測在實作段）。
- 動態的部分：門（`doors` 玩法組）開關會改變通不通。Godot 用障礙物 carve 或重烘；常見的另一種是「門是一條可開關的連接（off-mesh link）」，查詢時看門的狀態（Godot 的 `NavigationLink3D`，`navigation_server_3d.h:163`）。

### 4.4 層次歸屬（AGENTS §1.4）

```text
工具（voxel_map_editor）     ── 烘焙：格子 → 尋路資料（若用 Recast：Recast 只在這裡，Plugin，adapter 包住）
       │ 資料契約 gyo.nav_*（新，Engine 定、工具對齊）
Engine：navigation Module    ── 讀、驗證、查詢（路徑、最近可走點、射線是否可走）；我們的介面，沒有外部庫
       │
遊戲：怪物組                  ── 什麼時候問、門怎麼影響、跟著路徑走（種類選的移動方式）
```

- **navigation 是 Module，不是 Plugin**：執行期的查詢介面是我們的（用「路徑、可走點」這種使用者的話），不出現 Recast 的型別。Recast（若採用）只在工具裡，是 Plugin，照 adapter 規則包起來。
- **不進 Kernel**：尋路和 ECS 無關（P2）；Godot 也是獨立的 server／module。
- **作者選用**（像 `voxel_map` 的 `library_only`），沒有怪物的遊戲不帶它。

### 4.5 建議

**(A) 工具烘 navmesh（Recast 當工具的 Plugin），Engine 新增 navigation Module 做多邊形 A\*＋funnel**——推薦。

- 照 Godot 的分工（Recast 只烘、查詢自己寫），差別是烘焙從 Engine 搬到工具（P16）。Godot 的查詢沒有用 Detour，證明「Recast＋自己的 A\*」是成熟、可行的組合；查詢的碼量小（`nav_mesh_queries_3d.cpp` 一個檔）。
- 分塊照 Godot：每個 region（8×8 區塊柱）一塊 navmesh、邊對齊，大地圖可以只重烘改過的塊。
- 每種身體大小一份 navmesh（Recast 的 agent 半徑、高度是烘焙參數；多 agent 的做法在 Unreal **未確認**）。
- 偏離 Bevy：Bevy 本體沒有尋路，生態是 Rust 的庫；GYO 做成選用 Module，等同 Bevy 生態的 crate，沒有衝突點。

替代：

- **(B) 工具烘「可走格子」（voxel 原生 2.5D：腳下實心、頭上淨空），Module 做格子 A\*／HPA\***：不需要任何外部庫、和 voxel 最貼；但斜坡、台階、agent 半徑的侵蝕、大地圖的節點數都要自己處理（Recast 已經處理的事）。
- **(C) Engine 執行期烘焙**（Godot 支援）：違反 P16；只有「地圖在遊戲中會被破壞」時才需要，現在沒有這個需求。

不論選哪個，**M2（大腦＋直線移動）可以先做**：尋路和大腦之間只有「給我一條路」一個介面，可並行（第 9 節）。

---

## 5. 第 4 題：網路與權威

### 5.1 AI 只在 Match 跑，Client 只收結果

三家都是這樣：

- Unity：ghost 預設 `Interpolated`（`com.unity.netcode/Runtime/Authoring/BaseGhostSettings.cs:101`）；內插的 ghost「在 Client 上不做模擬」（`Runtime/Snapshot/GhostPrefabCreation.cs:49-53`）；預測迴圈只對有 `PredictedGhost` 的打開模擬（`Runtime/PredictionTicking/GhostPredictionSystemGroup.cs:21-91`）。文件建議大部分 ghost 內插、需要時才對某個 Client 改預測（`Documentation~/prediction-switching.md:3-19`）。
- lightyear：伺服器對每個實體選 `PredictionTarget`／`InterpolationTarget`（`crates/replication/replication/src/send.rs:308-327,409-446`）；fps 範例的 bot 有兩種（`examples/fps/src/server.rs:86-114`）。
- replicon：不內建內插、預測，只給掛鉤（`bevy_replicon/src/lib.rs:603-632`）。

GYO 一樣：大腦、感知、尋路的 System 都掛 `OnServer`（`Replication.hpp:727`）；單機（Local World）是自己的權威，照跑。**AI 不需要兩端決定性**（Client 不跑），但為了 A/B 與重播，隨機要可重現（第 6.3 節）。

### 5.2 要複製哪些狀態

| 給誰 | 內容 | 公開／私人 | 回滾 |
|---|---|---|---|
| 畫位置 | 身體（腳的位置、yaw；和 `PlayerBody` 同形或共用） | 公開 | 不回滾（見 5.3） |
| 畫動作 | 動作的選擇：步態輸入、目前的攻擊或動作編號＋開始的 tick（Client 用同一份種類資料算姿勢，和揮拳「片段序號由已複製的值算」同理，P15） | 公開 | 不回滾 |
| 血條、死亡 | 生命、部位血池（G6 的 `LimbHealth` 同一個 component）、死亡狀態 | 公開 | 不回滾 |
| **不送** | 大腦狀態、記憶、目標、路徑、感知 | — | — |

不送大腦的理由：Client 用不到；送了就是在幫透視（雖然 P11 說目前不考慮防作弊，但不送是零成本）。Unity 有「只送給內插的 Client」之類的逐 component 過濾（`Runtime/Authoring/GhostModifiers.cs:60-72`），GYO 的做法更簡單：不登記 `Replicate`。

### 5.3 Client 怎麼顯示、回滾時怪物怎麼處理

- **內插**：照遠端玩家現在的做法（`games/object_fps_pvp/include/object_fps_pvp/present/Interpolation.hpp:1-7`，概念取 lightyear 的 `InterpolationTimeline`）。現在這段程式只寫給玩家；怪物要用時把它從「遠端玩家」推廣到「任何內插的實體」，仍在遊戲層。lightyear 的內插在函式庫裡（`crates/replication/interpolation/src/lib.rs:1-21`），GYO 目前放遊戲層是 port 時的決定（PV17）；第二個產品要用時再看要不要搬進 net（第 8 節）。
- **回滾**：怪物的 component 在權威登記時選 `NoRollback`（像 `Item`、`ItemIn`、`OnGround`，`PvpWorld.cpp:1436`、`:1440`、`:1443`），收到就直接寫，回滾不碰。Client 的重跑裡沒有任何 System 會改它們（AI 都是 `OnServer`）。這和 Unity「內插的 ghost 在重跑時凍住」同義（`NetcodeClientPredictionRateManager.cs:67-73`）。
- **擋不擋路**：Unity 文件指出重跑的預測實體會撞到「凍住的」非預測實體、產生偏差（`com.unity.netcode/Documentation~/prediction-details.md:31,68`）。GYO 自己的玩家預測若被怪物的膠囊擋住，Client 用的是內插（過去）的位置，Match 用的是現在的位置，必然修正。建議第一版**怪物不擋玩家的移動**（互相穿過，或只有 Match 端的軟推開），之後要擋再量修正的頻率（第 10 節 S1，卡片自判）。

### 5.4 命中判定怎麼擺怪物的姿勢

- Match 端：判定**流程**和玩家同一條——`AnimateMonsters` 每 tick 推進怪物的動畫狀態（像 `AnimatePlayers`，`PvpWorld.cpp:664-677`），`JudgeShots` 照怪物種類的骨架與形狀擺好、打形狀、從形狀回到那個種類的部位。改動：判定迴圈的目標從「`players` 查詢」改成「有種類與形狀的實體」；`ComposeBody` 現在吃玩家的步態、瞄準、蹲（`CharacterRig.hpp:92`），怪物要用自己的動畫圖（第 2.2.2 節）。
- **延遲補償**：Client 看到的怪物是內插的過去，Match 判的是現在，所以怪物和遠端玩家一樣需要 PV3（P7，已排在 G6 之後、由模式資料開關）。Unity 建議回溯 250～500 ms（`Documentation~/server-rewind.md:27`）；lightyear 只對掛了 `LagCompensationHistory` 的實體記歷史，fps 範例的內插 bot 就有掛（`examples/fps/src/server.rs:86-114`；歷史預設約 500 ms，`crates/integration/avian/src/lag_compensation/history.rs:31-46`）。GYO 照 lightyear：怪物有沒有歷史由模式資料決定，記錄只在 Match。
- **成本**：limb 研究第 5.1 節：每發對每個目標都擺整副姿勢、沒有 broadphase、同 tick 多射手會重算。怪物多時這是第一個會爆的地方。lightyear 先打「歷史 AABB 的包絡」再做精確測試（`lag_compensation/history.rs:121-146`、`query.rs:23-65`），limb 研究 5.4 也建議先打包圍膠囊；怪物線要在 M1 就做這一步（遊戲層），不等 PV3。

### 5.5 相關性與頻寬

GYO 的 net 已經有三樣機制（**不是缺口**）：

| 機制 | 位置 | 怪物怎麼用 |
|---|---|---|
| `PeerVisibility`（作者每 tick 填） | `engine/modules/net/include/engine/net/Replication.hpp:517-547` | 作者的規則：離這個玩家很遠的怪物不送（距離，不是視線，P11）；Object_PvP 開打後全部都送（`PvpWorld.cpp:925-929`），怪物組自己的規則加在這裡 |
| `NetPriority`（累積優先度） | `Replication.hpp:577-585` | 近的怪物權重高；遠的久久送一次 |
| 每個 Peer 每 tick 的值位元組上限 | `Replication.hpp:194`、`:764` | 超過時照優先度排 |

對照：Unity 的距離 importance 與「4 格外不相關」（`Runtime/Snapshot/GhostDistanceImportance.cs:98-157`）、每個 prefab 的 `MaxSendRate`（`BaseGhostSettings.cs:122-157`）；replicon 的 `ReplicatePriority` 只影響 mutation、不影響插入與移除（`bevy_replicon/src/lib.rs:588-601`）。GYO 沒有「每個實體固定幾 Hz」，累積優先度＋預算可以近似；真的不夠再補（要量，第 9 節 M3）。

**和睡著的關係**：沒有玩家附近的怪物不思考、不送，這兩件可以用同一個「離所有玩家多遠」的判斷（遊戲層一次算、兩處用）。

---

## 6. 第 5 題：怪物掉落

### 6.1 和 I4 的交集（以統合宣告為準）

本卡讀了統合宣告（`inventory-integration-declaration.zh-Hant.md`，gyo2 head `d100cdfff`）與 I4 統合卡的工作樹（`claude/gyo2-inventory-i4-545dab`，2026-12-02 讀時還沒有新的 commit 或未提交的改動）。怪物掉落用到的形狀全部是它們的：

| 需要 | 形狀 | 擁有者 |
|---|---|---|
| 物品是什麼 | S2 物品定義表、S3 物品實體 | I1（已合併） |
| 物品在誰身上 | S4 `ItemIn{holder, slot}`，`Detach`、`Many`：holder 被刪時物品留下 | I1 |
| 地上的物品 | S8 `OnGround`；Match 生成、Server 配號 | I2 |
| 屍體、容器、翻找、可見性 | I4（容器、翻找、搜屍、防複製六條、預算） | I4 統合卡 |
| 戰利品表、擲骰 | I7（戰利品點＋擲骰；research 第 7.2 節：「戰利品表（模式配置）」——和統合宣告「模式不列物品」的關係由 I4／I7 定） | I7 |

本卡**不另定**掉落表的格式（P14）。怪物這邊只需要兩件：**生成表（或怪物定義）裡指一張掉落表的名字**，以及**死的時候呼叫同一個「照表擲骰、生成物品實體」的入口**。

### 6.2 掉在哪裡

| 選項 | 做法 | 優點 | 代價 |
|---|---|---|---|
| (A) 屍體容器 | 照 I4 統合宣告：死的時候**生成一具新的屍體實體**，死者身上的東西搬過去（`ItemIn` 的 holder 改成屍體，**格號不變**）；擲出的物品直接 `ItemIn{屍體, slot}`；拿槍的怪物身上的 AK 也照這條路搬到屍體 | 和玩家屍體**同一種**屍體（I4 搜屍、翻找預算、防透視），翻找與可見性不必多處理一種 holder；物品晚送 | 屍體要有存在多久的規則（DayZ 的 lifetime 一類） |
| (B) 掉在地上 | 物品實體 `OnGround`（S8），散在屍體附近 | 和 I2 撿起同一條路，現在就能做 | 每件物品一個地上實體、一開始就送給看得到的人（沒有翻找） |
| (C) 由資料選 | 掉落表或生成表寫用 (A) 還是 (B)；預設 (A) | 小怪掉素材在地上、Boss 留屍體，都能寫 | 兩條路都要測（但兩條路都是 I2／I4 本來就有的） |

使用者 2026-12-02 定 **(C)，預設 (A)**（U5）：兩條路都是背包線本來要做的，怪物只是多一個生成來源（`-inventory-i2-q4` 也說丟棄、死亡掉落、撤離要一起設計）。

**修訂 2 的更正**：第一版的 (A) 寫成「怪物實體死後留下、自己變成屍體」。I4 統合宣告定的是「屍體是新生成的實體，死者的東西搬過去，格號不變」；主會話 2026-12-02 判照 I4（理由：屍體只有一種，翻找與可見性不必多處理一種 holder）。上表已照 I4 改；怪物實體本身在生成屍體後照一般的死亡處理刪除。

### 6.3 隨機要決定性：種子從哪來

- 只有 Match 擲骰（P13：Client 不能事先知道），所以**不需要兩端算出一樣**；需要的是**同一局重播時一樣**（A/B、測試、除錯）。
- 推薦：Match 開局產生一個**局種子**（不複製給 Client），每次擲骰用 `hash(局種子, 怪物的 EntityId, 死亡 tick, 第幾次擲)` 當亂數來源；測試時局種子可以給定。這延續 P15「隨機＝已知值的 hash、不存亂數狀態」的寫法，又讓 Client 猜不到（`EntityId` 與 tick Client 都知道，少了局種子就算不出來）。
- 掉落表進 `rulesDigest`、擲骰結果不進（research 第 7.2 節 I7 的寫法）。
- Engine 沒有亂數設施（`engine/` 下只有 net 的連線種子用 `std::random_device`，`engine/modules/net/src/NetModule.cpp:25-26`）；Bevy 本體也沒有，範例用 `rand` 的 `ChaCha8Rng` 自己設種子（`bevy/examples/3d/clustered_decal_maps.rs:163`）。所以這是作者能處理的，不是缺口。

---

## 7. 各家比較（彙總）

| 面向 | Bevy（主參考） | Unity Entities／Netcode | Unreal Mass（MassSample） | Godot | lightyear／replicon | GYO 推薦 |
|---|---|---|---|---|---|---|
| AI 框架 | 本體無（生態：big-brain、bevy_behave，未確認） | 無範例；狀態機三種寫法（`state-machine.md:9-30`） | StateTree task 寫 fragment（`MSNavMeshMoveTask.h:21-39`） | （本卡沒查） | 無 | 遊戲層的資料化階層狀態機 (A) |
| 每實體狀態 | 無（`States` 是 Resource） | enum 分支最簡單（`:59`）；enableable | fragment＋StateTree | — | — | `Brain{state, since}` 欄位 |
| 降頻 | `on_timer`（`common_conditions.rs:36`） | `IRateManager`（`RateUtils.cs:29-48`） | LOD（本體，未確認） | — | — | 帶值條件讀 Tick＋錯開 |
| 事件喚醒 | observer（`observers.rs:93`） | — | Signal（`MSProjectileSimProcessors.cpp:104-106`） | — | — | Kernel Message／Observer |
| 尋路 | 本體無 | （本卡沒查） | navmesh（本體） | Recast 烘＋自己的 A\*（`nav_mesh_generator_3d.cpp:40`、`nav_mesh_queries_3d.cpp:344`） | — | 工具烘＋navigation Module (A) |
| NPC 的網路 | — | 預設內插、不模擬（`GhostPrefabCreation.cs:49-53`） | MassReplication（本體，未確認） | — | 伺服器選內插／預測（`send.rs:308-327`） | 只在 Match、內插、`NoRollback` |
| 延遲補償 | — | 物理歷史 32 tick（`PhysicsWorldHistory.cs:26-57`） | — | — | 只對掛 history 的實體（`history.rs:68-72`） | 照 lightyear，PV3 由模式開 |
| 頻寬 | — | 距離 importance、`MaxSendRate` | — | — | 累積優先度（replicon `lib.rs:588-601`） | 現有 `PeerVisibility`＋`NetPriority`＋預算 |

---

## 8. 第 6 題：層次歸屬

每一項先寫前提：**Engine 要解決（只有 Engine 做得到）**，還是**作者能處理**（`premise-engine-or-author`）。

| 需求 | 前提 | 歸屬 | 證據 |
|---|---|---|---|
| 怪物實體、大腦、狀態、記憶 | 作者能處理（ECS 本來就給） | Object_PvP | Kernel 有 component、Message、Observer、Hook（`Registry.hpp:245-280,350`） |
| 角色表（多種角色）、判定迴圈走非玩家 | 作者能處理 | Object_PvP | `Components.hpp:274-275`、`PvpWorld.cpp:606-636` |
| 非人形部位名 | 作者能處理（G6 的 (1c)） | Object_PvP（G6） | `CharacterRig.cpp:266-267` |
| 每個種類的片段集、動畫圖、移動方式 | 作者能處理（遊戲層的資料與 System；model 的取樣是現有的純函式） | Object_PvP | `CharacterRig.hpp:36-39`、`:92`；`PvpWorld.cpp:471-500` |
| 思考降頻、錯開 | 作者能處理（帶值條件＋Tick） | Object_PvP | `engine/ecs/kernel/include/engine/kernel/Conditions.hpp:1-13` |
| 視線 | Engine 已有 | physics_3d | `SpatialQuery.hpp:105-121` |
| 聽覺、記憶 | 作者能處理 | Object_PvP | Kernel Message |
| **尋路資料的格式與查詢** | **Engine 要解決**：查詢要和地圖資料（Engine 的 `voxel_map` 格式、工具的烘焙）一起定契約；每個有 NPC 的產品各寫一份會分歧；Godot、Unreal、Unity 都在引擎（Bevy 在生態＝GYO 的選用 Module） | 新的選用 Module `navigation`（介面是我們的）；烘焙在工具 | `engine/modules/` 沒有尋路；`tools/voxel_map_editor/include/voxel_map_editor/Grid.hpp` 有格子 |
| Recast（若採用） | 第三方 | Plugin，只在工具的 adapter 裡 | `godot/thirdparty/recastnavigation/License.txt`（zlib） |
| **空間查詢的 broadphase** | **Engine 要解決**：`CastRay` 等查詢逐一走作者給的 Query 裡每個 collider（`SpatialQuery.hpp:89-99`），作者無法替 Engine 的查詢加加速結構；但**要先量**——怪物不當 collider（第 5.3 節不擋路、第 5.4 節 hitbox 不是 collider）時，`Walls` 的數量不隨怪物增加，可能一直不需要 | physics_3d（等量測） | avian 有 BVH broadphase（`avian/src/collision/broad_phase/bvh_broad_phase.rs:31`） |
| 誰在誰附近（大量怪物對大量玩家） | 作者能處理（遊戲自己的格子雜湊）；第二個產品也要時再看 | Object_PvP | Bevy 本體沒有（範例用 observer 維護自己的索引，`examples/ecs/observers.rs:142,152`） |
| 決定性亂數 | 作者能處理 | Object_PvP | 第 6.3 節 |
| 怪物的內插 | 作者能處理（現在就在遊戲層）；**候選**：第二個產品也要時搬進 net（lightyear 在函式庫裡） | Object_PvP（現在） | `present/Interpolation.hpp:1-7` |
| 相關性、優先度、頻寬預算 | Engine 已有 | net | `Replication.hpp:517`、`:582`、`:764` |
| 每實體固定送頻 | 作者能用優先度近似；要量 | 不補（等量） | Unity `MaxSendRate`（`BaseGhostSettings.cs:122-157`） |
| 群體避讓 | 作者能處理（簡單的分離力）；RVO 等之後 | Object_PvP（之後可另成選用 Module） | Godot 的 RVO2（`nav_agent_3d.h:63-64`） |
| 延遲補償的歷史 | 作者能處理（PV3 已定在遊戲層、由模式開） | Object_PvP（PV3） | `limb-damage-decisions` L2 |
| 掉落表、擲骰、屍體 | 作者能處理 | Object_PvP（I4／I7 的形狀） | 統合宣告 S2～S8 |
| 執行緒（AI 都在一條上） | 量了才知道是不是問題；Kernel 的 LIM-2 已登記 | Kernel（既有限制） | `WorldExecutor.hpp:60` |

Engine 這一側新出現的詞只有「尋路（路徑、可走點、連接）」，沒有「怪物」「大腦」「掉落」。

---

## 9. 建議的分批

### 9.1 樹狀總覽

```text
怪物線（排在「正式地圖」那一期：核心 → 訓練圖、安全屋 → 正式地圖＋怪物、AI、掉落、解謎）
├─ M1 high｜角色表＋怪物實體＋生成點＋被打與死亡（還不會動）
├─ M2 high｜大腦（資料化階層狀態機）＋感知（視線、聽覺、記憶）＋直線移動與近戰
├─ N1 high｜尋路：資料契約、工具烘焙（Recast Plugin）、navigation Module 查詢   ← 和 M1 並行（U6）
├─ M3 high｜接尋路與門、睡著／錯開、相關性規則、Linux 量測 N 隻
├─ M4 high｜掉落：生成屍體實體＋搬移／地上、指向掉落表、局種子擲骰（等 I4 搜屍、I7 掉落表）
└─ M5 high｜拿武器的怪物、怪物進 PV3 歷史、Boss（子狀態或行為樹動作）
```

### 9.2 各批

| 批 | 內容 | 上段／下段（根據） | 模型／檔位（實作、審查、檢證；純淨 Code Review） | 前置 |
|---|---|---|---|---|
| M1 `v8-product-pvp-monster-body`（代號開卡時定） | 角色安裝清單（`characters/characters.json`），`GameRules` 從一個角色改成角色表；玩法組 `monsters`；scene 的生成點（301 起）；Match 生成、複製（身體、動作、生命，`NoRollback`）；`AnimateMonsters`；`JudgeShots` 走所有有形狀的種類、照種類的部位算，先打包圍膠囊；種類自己的片段集與移動方式（至少「走」以外再一種，驗證不是人形專用）；**第一個種類是方塊**（第 2.2.7、2.2.8 節：形狀掛在實體本身、片段集空、受擊退回到沒有片段、攻擊與受擊的時間由規則表驅動；功能完整，缺的只有動畫和模型；同批改第 2.2.7 節列的寫死骨架處），和人形玩家一起涵蓋「沒有骨架」與「有骨架」兩端；`TagMonsterOverheads`；死亡；Client 內插推廣到怪物；核心 PvP 逐位元相同 | **上段**：資料格式（角色表、scene 組）、交換內容（新 component 的 Codec）、核心 PvP 的 digest | Opus／high；Opus／high；Opus／high；Fable／high | G6 的部位讀檔（否則怪物只能有 head／body／leg）；同批改第 2.2.6 節列的文件與程式；模式配置（已合併） |
| M2 `v8-product-pvp-monster-brain` | `brain.json` 的格式；狀態、轉移條件、效用選擇；思考低頻與錯開；意圖 → 種類選的移動方式與攻擊；感知三種；近戰傷害走「(部位, 數值)」；隨機用局種子；守恆或決定性的測試（同一局種子同結果） | **上段**：新資料格式 | 同上 | M1 |
| N1 `v8-arch-gyo2-navigation`（代號開卡時定） | `gyo.nav_*` 資料契約；工具的烘焙（Recast 的 adapter、授權檔）；navigation Module（讀、驗證、A\*＋funnel、最近可走點、連接的開關）；分塊；對齊測試（工具的產出通過 Module 的驗證） | **上段**：資料契約、Engine 的公開介面、新 Plugin | Opus／high；Opus／high；Opus／high；Fable／high | 無（可並行）；U4 的選擇 |
| M3 `v8-product-pvp-monster-nav` | 怪物跟著路徑走；門＝可開關的連接；睡著（離所有玩家遠）；相關性規則；Linux 上量 N＝10／50／200 隻的思考、尋路、判定與流量 | **上段**：效能門檻、相關性規則 | 同上 | M2、N1；Linux 恢復 |
| M4 `v8-product-pvp-monster-loot` | 生成表或怪物定義指向掉落表；死亡時擲骰；照 U5（(C)、預設 (A)：生成屍體實體、物品與武器搬過去、格號不變）；屍體存在多久；防複製與守恆測試延伸到怪物 | **上段**：和 I4 的介面、決定性 | 同上 | M1、I4（搜屍）、I7（掉落表） |
| M5 | 拿武器的怪物（裝備欄、`UseWeapons` 共用）；怪物進 PV3 歷史；Boss | **上段**：判定 | 同上 | M3、PV3 |

- 模型與檔位照 `agents/navigator.md`、`agents/effort-gearbox.md`：上段不用小模型；實作、審查 Opus；純淨 Code Review Fable。決定性的局部（M2 的種子、M4 的擲骰）要不要升 xhigh，開批時照使用者 2026-11-19 的用法（xhigh 只在需要調查時）判。
- 量測都在實作段（P17）；研究段沒有跑任何量測。
- **時程**（使用者 2026-12-02，HANDOFF `v8-arch-gyo2-core-first-training-safehouse`）：「先做核心，訓練圖（用於測試基本的功能），安全屋（用於測試交互），正式地圖（這個可以往後放一些，主要是，和怪物、AI、掉落、解謎一起處理最好）」。所以整條怪物線排在正式地圖那一期，在訓練圖、安全屋之後；安全屋研究 #414 的換 World、撤離與回程也移到那一期。

---

## 10. 和 I4、模式配置、部位傷害的關聯；要使用者決定的點

### 10.1 關聯表

| 對象 | 怪物線用它的什麼 | 怪物線給它什麼 | 注意 |
|---|---|---|---|
| I4 統合宣告（`local_4ea58a15`） | 搜屍、容器、翻找預算、防複製（P12） | 一個新的「死亡掉落」來源（怪物）；屍體照 I4 是新生成的實體 | 屍體只有一種（主會話 2026-12-02 判照 I4）；對齊筆記已用訊息送 I4 卡 |
| I7（戰利品表） | 掉落表的格式、擲骰入口 | 第二個用表的地方（戰利品點之外） | 種子做法（第 6.3 節）若 I7 另定，照 I7 |
| 模式配置 #367 | 玩法組（R1）、`sets`、規則表 | 新組 `monsters`、它的設定（上限、刷新、波次） | 登記排在核心之後（`mode-config-declaration.zh-Hant.md` 第 2.4 節） |
| 部位傷害 G6 | (1c) 的標籤、(H3) 的欄位、「(部位, 數值)」 | 第一種非人形角色；近戰是第二個傷害來源 | M1 前置 G6 的讀檔 |
| PV3 | 歷史與回溯 | 怪物也要歷史 | 成本隨有歷史的實體數線性（limb 研究 5.3） |
| 頭頂 UI #372 | `Overhead`、`TagMonsterOverheads` | — | — |
| 揮拳 #397 | 「隨機＝已知值的 hash」 | — | — |
| 斷線保留座位 #406 Q4 | — | — | 離場時物品刪除是到 I4 搜屍前的暫時規則；怪物屍體和它同時改 |
| 安全屋 #414 | 換 World、撤離與回程 | — | 和怪物線同在正式地圖那一期 |
| 解謎（新功能，**還沒有研究**） | — | — | 和怪物線同在正式地圖那一期；本研究不寫內容，只標關聯 |

### 10.2 要使用者決定的點

| 編號 | 問題 | 選項 | 推薦 | 機制與取捨 |
|---|---|---|---|---|
| **U1**（**已定 (A)**，2026-12-03 使用者本人，`-monster-u1-a`；推翻 #365 L1 後半） | 每個種類自己有部位、弱點時，「規則部位」（倍率、血池、致死、擋不擋）定義在哪 | (A) **跟種類走**：種類資料宣告形狀標籤→部位與規則；模式只帶整體的規則（用不用部位血池、有沒有總血量）；交換內容傳「被打的那個種類的部位表索引」（種類的 digest 已在內容比對，`characterDigest`）。**改 #365 L1 後半**；(B) **維持 #365 L1**：種類宣告標籤與倍率（I1 F），模式表把每個種類的標籤對到規則部位；每加一種怪物，每個開怪物的模式表都要改；(C) **種類定、模式可覆寫**：預設跟種類走，模式表可以按部位名改寫或合併（例：CS 型模式把人形合回三部位）。也改 #365 L1 後半 | **(A)** | 第 2.2.3、2.2.5 節。證據：DOOM 3 每隻怪物在自己的定義裡取區域名、給倍率，共用程式只查表，非人形怪物不用寫程式（`Actor.cpp:2316-2371`）；Source 把部位釘成人形列舉，Strider 只好借 `HEAD` 當弱點、用程式覆寫（`npc_strider.cpp:3040-3046`、`shareddefs.h:376-384`）——(B) 那一端的代價。I1 F 已把倍率搬到角色，(A) 把剩下的規則（血池、致死、擋不擋）一起搬過去，部位規則只在一處。(C) 的模式覆寫兩家都沒有，等真的有模式需要再加；加的時候交換內容（種類部位表的索引）與種類資料都不用改，所以不是「先保守、之後放寬」。(A)／(C) 改已核准的 #365 L1 後半，使用者已明確同意 (A)（要跟著改的地方見第 2.2.6 節）；(B) 不改決定，但部位規則分在種類（倍率）與模式（其餘）兩處。共用的部分不變：「打中形狀→部位→(H3) 算傷害→同步」的流程、網路、大腦只寫意圖（這部分第一版的 (B) 全部獨立、(C) 用 `PlayerInput` 仍不推薦，理由同第一版） |
| **U1′**（**已定 (A)**，2026-12-03 使用者本人，`-monster-u1-a`） | 移動方式怎麼由種類選 | (A) 種類資料寫移動方式，每種一個 System、只處理選了它的實體（Mass 的形，`MSMovementProcessors.cpp:15-39`）；走路那一種就是現在的 `StepBody`；(B) 一個萬用的控制器帶參數（重力開關、能不能爬牆） | **(A)** | 第 2.2.4 節。證據：DOOM 3 是一組固定的移動種類、每種一個函式、照實體的種類分派（`AI.h:54-61`、`AI.cpp:1079-1118`），參數寫在怪物定義（`AI.cpp:720-729`）；Mass 用 tag 選 processor（`MSMovementProcessors.cpp:15-39`）。兩家都不是萬用控制器；ECS 裡照 Mass 的形，每種一個 System。飛行的怪物另外影響 U4：DOOM 3 的尋路資料按體型分份、飛行另一種走法（`AI.cpp:1295-1312`、`:1323-1327`） |
| **U2**（**已定 (A)**，2026-12-02） | 「生成的是什麼」寫在哪 | (A) 生成表組合角色＋大腦＋掉落表；(B) 一個怪物定義檔綁三樣 | **(A)** | (A) 同一模型換行為（友軍、寵物）不用多檔、合 P6「是不是敵人由模式定」；(B) 檔少、好讀。第 2.3 節 |
| **U3**（**已定 (A)**，2026-12-02） | AI 決策架構 | (A) 資料化階層狀態機＋效用選擇；(B) 行為樹；(C) 純效用 | **(A)** | 第 3.4 節；(B) 之後可當 (A) 的一種動作 |
| **U4**（**已定 (A)**，2026-12-02） | 尋路 | (A) 工具烘 navmesh（Recast Plugin）＋navigation Module；(B) 工具烘可走格子＋格子 A\*／HPA\*；(C) Engine 執行期烘 | **(A)** | 第 4.5 節；(A) 多一個第三方 Plugin（zlib，只在工具）；(B) 不用外部庫但斜坡、半徑、規模要自己做 |
| **U5**（**已定 (C)**，2026-12-02） | 怪物死後東西在哪 | (A) 屍體容器（照 I4：生成新的屍體實體，東西搬過去，格號不變）；(B) 掉在地上；(C) 由資料選、預設 (A) | **(C)** | 第 6.2 節；(A) 修訂 2 照 I4 更正 |
| **U6**（**已定**，2026-12-02） | 批次先後 | M1 等 G6 讀到部位資料再開；N1 和 M1 並行。沒選的：M1 先用 head／body／leg 開 | 見左 | M1 要等 G6 的部位讀檔；先開會讓第一種怪物被釘成人形部位（使用者 12-02 指出的問題），之後再改。整條線排在正式地圖那一期（第 9.2 節末的時程） |

### 10.3 卡片自判（不問，寫明理由，使用者可推翻）

- **S1 第一版怪物不擋玩家的移動**（第 5.3 節）：避免 Client 預測和 Match 的系統性偏差；Unity 文件明說這是問題來源。
- **S2 Client 內插、不預測怪物；怪物 component `NoRollback`**（第 5.1、5.3 節）：三家的預設都是這樣。
- **S3 局種子＋hash 擲骰**（第 6.3 節）。
- **S4 大腦、記憶、路徑不複製**（第 5.2 節）。
- **S5 狀態放欄位、不用「每狀態一個 component」**（第 3.2 節）。
- **S6 先打包圍膠囊再擺姿勢**（第 5.4 節）：在 M1 做，遊戲層。
- **S7 broadphase 不先做**：先量（第 8 節）。
- **S8 攻擊、受擊、死亡的時間點寫在規則表，動畫只是表現**（第 2.2.8 節）：照 GYO 武器的 `cooldown_seconds`／`reload_seconds`；方塊沒有動畫也能完整運作（使用者 2026-12-03 補充）；DOOM 3 的影格指令是另一端，代價是沒有動畫就沒有攻擊。

---

## 11. 未確認清單

### 11.1 憑記憶、未讀源碼的說法

- Unreal：AIController 佔有 Pawn、Character 移動共用；Mass 的 LOD 可變 tick（`FMassSimulationVariableTickFragment`）；MassReplication 的 bubble 與依 LOD 的複製頻率；Unreal 的 navmesh 用 Recast＋Detour、多 agent 各一份 navmesh；BehaviorTree、StateTree 的本體。
- Bevy 生態：big-brain（效用）、bevy_behave（行為樹，節點是實體）、vleue_navigator（polyanya）、oxidized_navigation（Rust 的分塊烘焙）。
- Detour 的 `dtNavMesh` 分塊、`dtNavMeshQuery`、DetourCrowd、DetourTileCache；Godot 3.x 以後不用 Detour 是刻意的（這點只知道「本機 Godot 沒有 Detour」，原因未確認）。
- Unity HelloNetcode 的 `ShootingSystem` 範例（`server-rewind.md:21` 有連結）。
- flecs 作者的文章「Why storing state machines in ECS is a bad idea」的內容（只有連結）。
- DayZ 的 lifetime、塔科夫的 Scav AI 與掉落：只當參考點，沒有源碼。
- 規模推論（格子 A\* 的節點數、navmesh 的壓縮比、Recast 從格子建 heightfield 的優點）：沒有量。
- side chat 對 U1 的方向（2026-12-02）：Source 的部分**已確認**（每個模型自己的 hitbox 集合、NPC 類別覆寫受傷函式，第 2.2.5 節；只是群組號是全遊戲固定的人形列舉，這點 side chat 沒說到）；`.qc` 原始檔不在下載的範圍、未確認；Unreal 的 Physics Asset 與 physical material、魔物獵人的肉質表仍是記憶。
- DOOM 3 的兩處沒有下載：打中位置換成關節號的程式（`Projectile.cpp`）、腳本改移動方式的事件實作（`AI_events.cpp`）；怪物的 `.def` 資料是遊戲資產、不在 repo。第 2.2.5 節對它們的描述只到「呼叫端」。

### 11.2 源碼的取得

2026-12-03 照使用者同意的範圍（「#412 下載照建議（放在 GitHome 裡就可以），U2–U6 照建議」，HANDOFF `v8-arch-gyo2-monster-ai-download-u2-u6`）只抓第 11.2.1 節的兩組、共 11 個檔：用 `gh api repos/<repo>/contents/<path>?ref=<commit>` 抓原始檔，不 clone。檔案只讀、不執行、不建置，每組一個 `SOURCE.txt`（repo、commit、取得日期、授權）。其他各列沒有取得。

#### 11.2.1 U1 的證據（已取得兩組）

路徑全部和記憶一致，沒有不存在的檔。

| 名稱 | repo、commit、授權 | 存放 | 檔案（大小） |
|---|---|---|---|
| Source SDK 2013 | `ValveSoftware/source-sdk-2013`，master `3e957b70b167929f120360115d359d1ecb4c1699`（2026-11-20）；Source 1 SDK License（repo 的 `LICENSE`；GitHub 標 NOASSERTION） | `~/Code/GitHome/source-sdk-2013-files/` | `src/public/studio.h`（112,656 B）、`src/game/shared/shareddefs.h`（35,057 B）、`src/game/server/ai_basenpc.cpp`（413,298 B）、`src/game/server/hl2/npc_antlionguard.cpp`（155,271 B）、`src/game/server/hl2/npc_strider.cpp`（167,255 B）、`src/game/server/hl2/npc_headcrab.cpp`（108,856 B）；共 6 檔、約 992 KB |
| DOOM 3（GPL 版） | `id-Software/DOOM-3`，master `a9c49da5afb18201d31e3f0a429a037e56ce2b9a`（2012-02-01）；GPL-3.0 | `~/Code/GitHome/doom3-files/` | `neo/game/Actor.h`（11,550 B）、`neo/game/Actor.cpp`（80,250 B）、`neo/game/AFEntity.cpp`（73,393 B）、`neo/game/ai/AI.h`（24,387 B）、`neo/game/ai/AI.cpp`（137,648 B）；共 5 檔、約 327 KB |

沒有取得（不在使用者同意的範圍）：

| 名稱 | 來源、授權 | 原本想確認的 |
|---|---|---|
| Veloren | GitLab `veloren/veloren`；GPL-3.0；Rust、ECS（specs） | ECS 裡多種族的身體、移動能力、命中與 AI 怎麼切 |
| Unreal Lyra Starter Game | Epic（要帳號） | 骨架自己的 Physics Asset＋材質標弱點 |
| 魔物獵人 | 閉源，沒有源碼 | 只有社群整理的肉質表 |

#### 11.2.2 其他（AI、尋路、網路）

| 名稱 | 來源 | 大小（未確認，估計） | 確認什麼 |
|---|---|---|---|
| recastnavigation（Recast＋Detour＋DetourCrowd＋DetourTileCache） | GitHub `recastnavigation/recastnavigation`，zlib | 數 MB | U4 (A) 的查詢要不要直接用 Detour、分塊與動態障礙的做法 |
| big-brain | crates.io（GitHub repo 位置未確認） | < 1 MB | Bevy 生態的效用 AI 怎麼切 component／System |
| bevy_behave | crates.io（GitHub repo 位置未確認） | < 1 MB | Bevy 生態的行為樹、節點是實體的寫法 |
| oxidized_navigation、vleue_navigator（含 polyanya） | GitHub／crates.io | 各 < 5 MB | Bevy 生態的 navmesh 烘焙與查詢、和 ECS 的接法 |
| Unity EntityComponentSystemSamples（含 HelloNetcode） | GitHub `Unity-Technologies/EntityComponentSystemSamples` | 數百 MB（含資產） | 伺服器回溯射擊、內插 NPC 的範例 |
| Unreal Engine 的 MassAI、MassLOD、MassReplication、StateTree、AIModule | Epic 的私有 GitHub（要帳號與授權） | 數十 GB（整個引擎） | Mass 的 LOD、複製、StateTree 本體；記憶寫「Unreal 官方拿不到」（`reference-engines-local`），可能不可行 |

---

## 12. 結論（一段話）

怪物和玩家共用的只有**流程**——「打中形狀→屬於哪個部位→照部位規則算傷害」與網路同步；骨架、形狀、部位與弱點、片段集、移動方式都是**每個種類自己的資料**（現在照人形玩家寫死的地方列在第 2.2.2 節）。第一隻怪物先用方塊佔位（使用者 2026-12-03），所以連「有骨架」都不能假設：形狀可以掛在實體本身、片段集可以是空的、移動不靠動畫，攻擊與受擊的時間點寫在規則表（S8），功能完整、缺的只有動畫和模型；日後換模型只換種類的資料（第 2.2.7、2.2.8 節）。源碼證據（第 2.2.5 節）：DOOM 3 讓每隻怪物自己定區域名與倍率、共用程式只查表；Source 把部位釘成人形列舉，異形怪物只能借「頭」當弱點、用程式覆寫。使用者定 U1 **(A) 部位規則跟種類走**（推翻 #365 L1 後半，要跟著改的地方列在第 2.2.6 節，等實作卡同批改）、U1′ **(A) 每種移動方式一個 System**（DOOM 3 與 Mass 都是固定的幾種、照實體選）；其他已定的：U2 (A) 生成表組合、U3 (A) 資料化階層狀態機＋效用選擇、U4 (A) 工具用 Recast 烘 navmesh＋Engine 選用的 navigation Module（本研究唯一確定的 Engine 機制缺口；尋路資料要能按體型分份，飛行另議）、U5 (C) 由資料選、預設屍體容器（照 I4：生成新的屍體實體，東西搬過去，格號不變）、U6 M1 等 G6 讀到部位資料再開、N1 和 M1 並行。大腦只在 Match 跑，網路上怪物 Client 內插、不預測、`NoRollback`，命中靠 PV3，頻寬用現有的相關性、優先度與預算；擲骰只在 Match、用局種子。整條怪物線排在正式地圖那一期（核心 → 訓練圖、安全屋之後），和安全屋的換 World、撤離與回程，以及還沒研究的解謎同期。
