<!-- batch: v8-product-pvp-monster-notice -->
# 怪物會起疑、聽得到牠在想什麼（怪物的行為第 1 批）：事前宣告

2026-12-30，作者 Opus 5.6／high。上層：主會話（架構師）。設計：`research/monster-behaviour-design.zh-Hant.md`。
**狀態：2026-12-30 使用者在主會話核准動工（第 1 批，1a、1b 兩個 PR）。**

以 #731（怪物繞路）與 Boss 第 2 個 PR 合併後的樣子為準；行號照 `claude/pvp-monster-path-walk` `213018483`，Boss 的照本機分支 `claude/pvp-boss-inn` `430120ee6`，動工時重新核對。路徑省略 `games/object_fps_pvp/`；`include/…/`＝`include/object_fps_pvp/`；資料在 `assets/object_fps_pvp/`；測試在 `tests/object_fps_pvp/`。

- **核心**（使用者 2026-12-29，試玩怪物後）：「這個怪物感覺很笨，我離開他的視野，他也可以再次找到霧」「怪物沒有視野，也沒有行為（攻擊不算）」「恐懼和緊張也來自於怪物的行為。」（「找到霧」讀成「找到我」。）這批做兩件：牠發現你要一點時間；你聽得出牠現在是哪一種狀態。
- **種類**：功能（遊戲層）。
- **上段**：資料格式、多一個複製的 component。
- **不做**：腳步與開門被怪物聽到、被打縮一下（第 2 批；使用者 Q2-C 的「反應慢約 1 秒」到第 2 批才完整，見第 3.1 節）；追得比玩家快、撲（第 3 批）；仇恨（第 4 批）；找附近幾處、巡邏、站崗左右看（第 5 批）；偷襲加傷害（使用者 Q2-C）；眼睛顏色與頭上記號（使用者 Q1-C）。

| 會不會動到要特別同意的東西 | |
|---|---|
| Engine 公開介面、Design Invariants | 不動 |
| wire | **多一個複製的 component `MonsterMood`**（第 3.3 節）。既有 component 的欄位不變 |
| 遊戲的資料格式 | `brains/<id>.json` 1 → 2 → 3；`character.json` 預計 16（第 7.1 節）。沒有新的檔案種類 |

---

## 0. 用遊戲的例子開頭

訓練場。怪物站在角落，小林從牠側面走過來。

```text
離牠約 13 公尺  聽到低沉的呼吸，約 3 秒一次                                  平靜
走進牠正面      6 公尺，站著。約 0.6 秒後牠低吼一聲，呼吸停了，轉過來盯著      起疑
  ├─ 再站 1 秒     牠尖叫，追上來，急促地喘                                    確定
  └─ 馬上退到方塊後  牠盯著那裡 1～1.5 秒，慢慢走過去，左、右、後各看一下
                    沒找到，慢慢往回走；約 3 秒後呼吸聲回來了。緊接著突然停下，低吼，轉身看
                    再走回原位                                              以為安全了，又嚇一次
                    （要在離牠原位約 4 公尺以外被察覺；更近的話牠已經到家，只聽到低吼）
被追時躲到方塊後  1 秒後牠跟丟，喘聲變成斷續的嗅聞，走到你消失的地方找          找
  └─ 牠又看到你     不是一瞬間：剛跟丟時 2 公尺約 0.5 秒，4 公尺約 0.7 秒，8 公尺約 1.2 秒
                    10 秒內不會再尖叫一次，只聽到喘聲
```

**核准時要先知道的三件事**：

1. **牠會變得比較好對付。** 發現得慢、跟丟得了，而追的速度還是 2.5 公尺／秒，一路後退仍然打不到你；第 3 批才改。這批要試的是緊張感。
2. **聽到槍聲，牠先起疑、慢慢走過去**，不再直接走去找。
3. **聲音是程式做的暫用檔**，好不好聽不在這批判斷；要判斷的是四種分不分得出來。

---

## 1. 前提

| 前提 | 誰定的 | 掛在它上面的 | 成立否 |
|---|---|---|---|
| 狀態只靠聲音表示；行為照做；動作等模型 | 使用者 2026-12-30（Q1-C） | 第 3.3～3.5 節 | 成立 |
| 揮擊前整隻變紅保留 | 使用者 2026-12-26（怪物大腦 Q2-A），12-30 主會話再確認 | 不碰 `BlockLookAt` | 成立 |
| 五批照原本，不簡化 | 使用者 2026-12-30「你照舊」 | 範圍 | 成立 |
| 遊戲中的數值都要能在編輯器調；腳步聲隨距離變小算玩法 | 使用者 2026-12-30；後半是主會話定的 | 第 4 節 | 成立 |
| 訓練場的怪物主動攻擊，但不走近、不開槍就不會來 | 使用者 2026-12-26（怪物大腦 Q1-A，B18） | 視野維持 8 公尺；站崗不左右看 | 成立。四個進場點離牠 7.0、8.2、9.6、11.5 公尺；最近的一個在牠正面外 69 度，側面那一區只到 4 公尺 |
| AI 只在 Match 跑，Client 只收結果 | 怪物大腦宣告第 1 節 | `MonsterMood` 由 Match 寫 | 成立 |
| 怪物的聲音有一條播放的路：`src/client/MonsterSounds.cpp`、`PlacedSound`、收任意聲音的 `HeardGains`、載入怪物的聲音檔 | Boss 第 2 個 PR（寫好，還沒合併；聲音的位置正要搬） | 第 3.5 節接在它上面，不另做一條 | **1a 要等它合併** |
| 怪物的聲音放在牠的 `character.json`，招式與倒下的由 Boss 第 2 個 PR 搬 | 主會話 2026-12-30；方向來自使用者對屍體標題說的「每個怪物都不一樣，應該和怪物資料是一起的」 | 第 3.4 節、版本號 | 成立；**搬的部分還沒寫** |
| 怪物繞得過障礙物 | #731，還沒合併 | 「走過去看」走得到方塊後面 | **1b 要等它合併** |
| 選目標走「看得到哪些活人」這一個函式 | #717 | 起疑只改這個函式 | 成立（`SeenNow`，`MonsterMind.cpp:177`） |

---

## 2. 別家怎麼做

| 題目 | 成熟的做法 | 這批 |
|---|---|---|
| 發現要時間 | *Splinter Cell: Blacklist*：幾個形狀疊起來，最快的算；每個形狀的時間依距離縮放；中間有「去看看」。*The Last of Us*：看到就加、看不到就減（來源與頁碼在設計文件第 13 節） | 照用，形狀改成「角度＋距離」的區 |
| 沒有過程時的做法 | Source SDK 2013：固定的反應延遲，平靜和警戒各一個值（`src/game/server/ai_basenpc.cpp:5470`） | 不取。固定延遲沒有「退回去就沒事」 |
| 跟丟、再找到時出聲 | Source SDK：跟丟時 `LostEnemySound`（同檔 `:10331`），再找到躲掉的敵人時 `FoundEnemySound`（`:5493`） | 照用，由資料寫 |
| 每種狀態的重複聲音 | DOOM 3：平靜與戰鬥各一種，最短與最長的間隔寫在怪物的資料，中間隨機（`neo/game/ai/AI.cpp:4575`，`SetChatSound`） | 照用，狀態不限兩種 |

**偏離的地方**：Source 與 DOOM 3 是單機，由同一個程式決定狀態並播聲音。我們的 Match 不播聲音，所以送「現在是哪一種」給 Client，Client 自己照資料播。這和 `MonsterAct`（招式）是同一個做法。ECS 的寫法沒有新東西：一個複製的 component、一個 Frame World 的 System。

---

## 3. 設計

### 3.1 看：每個玩家一份

`MonsterBrain` 多一份清單，每個牠察覺到的玩家一筆（下面是 `zones` 有寫秒數時的規則）：

```text
player     哪個玩家
noticed    0～1，察覺了多少
certain    確定是玩家了沒有
seenTick   最後一次看到是哪一步
struckTick 最後一次被他打到是哪一步（沒有：0）
```

每次思考（0.1 秒），對每個活著的玩家：

```text
在某一區裡，而且中間沒有牆？
├─ 是  已經確定 → 維持
│      還沒     → noticed 加上「這次思考的時間 ÷ 那一區在這個距離要幾秒」；幾區都算就取最快的；蹲下時秒數 × crouch_scale
│                 加到 1 → 確定
└─ 否  已經確定 → 滿 lose_seconds 秒 → 不再確定，noticed 變成 wary_at
       還沒     → 慢慢減，從 1 到 0 要 forget_seconds 秒；
                到 0，而且沒有還有效的 struckTick，才刪掉這一筆
死了、離開 → 刪掉這一筆
```

- **「看得到的人」只算已經確定的**（`SeenNow` 的結果）。所以選目標、招式對準誰、`attack_ready` 都不用改。
- **拿掉「正在追的人不看角度」**（`atAnySide`，`MonsterMind.cpp:164`）。貼身 1.5 公尺內有一區不分方向，所以繞到身後貼著牠，牠還是知道。（例外：認出之後 `turned_away_seconds` 秒內不看角度，見 `v8-product-pvp-monster-keeps-noticed`，寫在 `docs/object_fps_pvp/assets.zh-Hant.md` 第 3.10 節。）
- **剛跟丟時再看到你**，只要補 0.6；`noticed` 會繼續減，2 秒後就退光，再看到要從頭算（4 公尺約 1.2 秒）。
- **被打到**：牠知道是誰、從哪裡打來，不知道他之後去了哪裡。之後 `forget_seconds` 秒內只要看得到他，那次思考就確定，不必重新察覺；過了就當沒這回事。`SenseMonsters` 現在刻意不記是誰開的槍（`ShotFired`，`MonsterMind.cpp:105`），要多帶編號，只給這一件用；槍聲仍然只給位置。
- **寫進 `lastKnown` 的位置，只來自這次思考看得到的人**：到了 `wary_at`、還沒確定的人之中察覺最多的那個（一樣多取編號小的）。看不到就不更新，所以躲到牆後再移動，牠不會跟著知道。
- **多人時誰優先**：起疑的人改寫 `lastKnown`，要兩件都成立：(a) 沒有任何確定的人，包括剛看不到、還沒滿 `lose_seconds` 的；(b) `forget_seconds` 秒內沒有被別人打到。所以追甲時甲剛躲起來，牠先去甲消失的地方，不會轉去還沒確定的乙；甲從暗處打牠，牠去看開槍的地方，不會被路過的乙帶走。乙被確定之後，就照選目標的規則。
  - **實作時定的**（2026-12-30）：條件 `suspects` 和這兩件用同一個判定，不成立時 `suspects` 也不成立。否則牠會因為乙而起疑，走去的卻是甲的位置。照 (a) 的字面，甲躲起來滿 `lose_seconds` 之後，在視野裡的乙就可以把牠帶走。
- 確定的人不只一個時怎麼選目標，照現在：看得到現在的目標就不換，否則換最近的。第 4 批才改。
- **`zones` 都沒寫秒數**：看得到就確定，看不到就立刻不確定，不留清單，被打到也不多記，和現在一樣（除了正在追的人也看角度）。Boss 用這個；現有測試自己寫的大腦也用這個。（keeps-noticed 的例外「認出之後 `turned_away_seconds` 秒內不看角度」不適用：這種視野寫了那一格會被拒收。）
- **偷襲後牠多久反應過來**：從正背後打，牠要轉 120 度才看得到你，每秒 240 度，加上思考的間隔，約 0.5～0.6 秒後追過來。第 2 批再加縮住的 0.5 秒，合起來才是使用者選的約 1 秒。

計算放在新的 `sim/Noticing.hpp`：純函式，收距離、角度、蹲不蹲、經過多久，不認得 World。

**每次思考的射線**：和現在一樣，每個玩家最多一條。側面 4 公尺與背後 1.5 公尺以內，現在先被角度擋掉、之後會多查；正在追的人在背後時，現在會查、之後不查。（認出之後 `turned_away_seconds` 秒內例外，見 keeps-noticed。）

### 3.2 大腦的資料（`brains/<id>.json`）

出貨的 `stalker`（版本 3，1b 之後）：

```json
{
  "version": 3, "id": "stalker", "think_seconds": 0.1, "hearing": 1,
  "sight": {
    "zones": [
      { "degrees": 120, "from_metres": 0, "to_metres": 8,   "near_seconds": 0.4, "far_seconds": 2.0 },
      { "degrees": 220, "from_metres": 0, "to_metres": 4,   "near_seconds": 0.8, "far_seconds": 1.6 },
      { "degrees": 360, "from_metres": 0, "to_metres": 1.5, "near_seconds": 0.3, "far_seconds": 0.3 }
    ],
    "crouch_scale": 3, "wary_at": 0.4, "forget_seconds": 5, "lose_seconds": 1
  },
  "states": [
    { "name": "calm", "mood": "calm", "do": { "action": "go", "to": "home" },
      "to": [
        { "state": "hunt", "when": [{ "is": "sees_target" }] },
        { "state": "search", "when": [{ "is": "hurt" }] },
        { "state": "wary", "when": [{ "is": "suspects" }] },
        { "state": "wary", "when": [{ "is": "heard" }] }
      ] },
    { "name": "wary", "mood": "wary",
      "to": [
        { "state": "hunt", "when": [{ "is": "sees_target" }] },
        { "state": "search", "when": [{ "is": "hurt" }] }
      ],
      "steps": [
        { "name": "stare", "do": { "action": "face_target" },
          "to": [{ "state": "check", "when": [{ "is": "in_state", "seconds": 1, "to_seconds": 1.5 }] }] },
        { "name": "check", "do": { "action": "go", "to": "last_known", "speed_scale": 0.5 },
          "to": [
            { "state": "peer", "when": [{ "is": "arrived" }] },
            { "state": "peer", "when": [{ "is": "stuck", "seconds": 1 }] }
          ] },
        { "name": "peer", "do": { "action": "glance", "degrees": [-70, 70, 180], "hold_seconds": 0.6 },
          "to": [
            { "state": "stare", "when": [{ "is": "suspects" }] },
            { "state": "stare", "when": [{ "is": "heard" }] },
            { "state": "leave", "when": [{ "is": "in_state", "seconds": 3.5, "to_seconds": 5 }] }
          ] }
      ] },
    { "name": "leave",
      "to": [
        { "state": "hunt", "when": [{ "is": "sees_target" }] },
        { "state": "search", "when": [{ "is": "hurt" }] },
        { "state": "wary", "when": [{ "is": "suspects" }] },
        { "state": "wary", "when": [{ "is": "heard" }] }
      ],
      "steps": [
        { "name": "walk_off", "mood": "calm", "do": { "action": "go", "to": "home", "speed_scale": 0.4 },
          "to": [{ "state": "look_back", "when": [{ "is": "in_state", "seconds": 3.5 }] }] },
        { "name": "look_back", "mood": "wary", "do": { "action": "face_target" },
          "to": [{ "state": "calm", "when": [{ "is": "in_state", "seconds": 1 }] }] }
      ] },
    { "name": "search", "mood": "search",
      "to": [{ "state": "hunt", "when": [{ "is": "sees_target" }] }],
      "steps": [
        { "name": "walk", "do": { "action": "go", "to": "last_known" },
          "to": [
            { "state": "look", "when": [{ "is": "arrived" }] },
            { "state": "look", "when": [{ "is": "stuck", "seconds": 1 }] }
          ] },
        { "name": "look", "do": { "action": "glance", "degrees": [-70, 70, 180], "hold_seconds": 0.6 },
          "to": [
            { "state": "walk", "when": [{ "is": "hurt" }] },
            { "state": "walk", "when": [{ "is": "heard" }] },
            { "state": "walk", "when": [{ "is": "suspects" }] },
            { "state": "leave", "when": [{ "is": "in_state", "seconds": 3.5, "to_seconds": 5 }] }
          ] }
      ] },
    { "name": "hunt", "mood": "hunt", "…": "和現在完全一樣" }
  ]
}
```

比現在多的寫法：

| 寫法 | 意思 | PR |
|---|---|---|
| 狀態的 `mood` | 送給 Client 的名字。裡面的狀態沒寫，就用外面那層的；都沒寫就是沒有。`choices` 的選項也能寫 | 1a |
| `sight.zones` | 取代 `sight.metres`、`sight.degrees`。每區：總角度、從幾公尺到幾公尺、近端與遠端各要幾秒，中間按比例。兩個秒數一起寫或一起不寫；不寫＝馬上確定。`sight` 整段不寫＝看不見，只用聽的 | 1b |
| `crouch_scale`、`wary_at`、`forget_seconds`、`lose_seconds` | 第 3.1 節。有一區寫了秒數時四個都必填，都沒寫時不可以寫 | 1b |
| 條件 `suspects` | 現在看得到某個人，還沒確定，但察覺已經到 `wary_at`（多人時另見第 3.1 節） | 1b |
| `in_state` 選填的 `to_seconds` | 從 `seconds` 到它之間，每次進入這個狀態時決定一個值，玩家數不出來。由怪物的編號與進入的那一步算出，不用亂數，所以重跑一次結果相同 | 1b |
| `go` 的 `speed_scale` | 走多快，乘角色的速度。不寫是 1 | 1b |
| `glance` | 取代 `look_around`：從開始時的方向算，依序轉到幾個角度，各停一下 | 1b |

- `sees_target` 的字不變，意思變成「看得到，而且已經確定」。
- `face_target` 不改：它本來就是面向「最後知道的地方」，沒有目標也能用。
- 慢慢走過去時又聽到槍聲：目的地換成新的位置，繼續走，不重新盯。否則有人一直開槍，牠就會被釘在原地。
- `walk_off` 是 3.5 秒，比呼吸的間隔（最長 3.2 秒）長，所以回頭之前一定會先響一次呼吸；這段時間牠走 3.5 公尺，所以走過去查看的距離超過約 4 公尺時，回頭發生在半路，要轉半圈。改呼吸的間隔、這個秒數、這個速度任何一個時，三個要一起看。
- **範圍一律寫成兩個有名字的欄位**，不寫成 `[0.4, 2.0]`：工具的 `span` 只收整數，而且要前面不大於後面，近端與遠端不一定如此（第 4 節）。
- 兩個「1 秒」各管各的：`lose_seconds` 是牠多久不再確定；`hunt` 的 `target_unseen` 是牠多久後改去找。
- `mood` 的名字和招式一樣，讀生成表時檢查角色有沒有寫（`MonsterSpawns.cpp:74` 旁）。

### 3.3 送給 Client 的：`MonsterMood`

```text
mood    第幾個（0：沒有；1 起是角色檔 moods 的順序）
```

- 只在 `mood` 改變時寫，也只在那時送。內容 1 byte，加上外框估計不到 20 bytes。
- 不送「從哪一步開始」：同一種 `mood` 不會連續開始兩次；中途加入的人第一次看到時只當成現況，不出聲（第 3.5 節）。
- **codec 版本從 1 開始，不動任何既有的 codec。** 連線時比對的是所有複製 component 的名字、順序與各自的版本（`Replication.hpp:312`），多一個就不同，所以舊的 Client 連新的 Match 會被拒絕，不必另外升什麼號碼。
- 權威端寫、`NoRollback`、複製，和 `MonsterAct` 同一類。沒有大腦的怪物沒有這個 component。
- 不併進 `MonsterAct`：那是「正在出哪一招」，兩件事改變的時間不同，併在一起每次都要兩個一起送。
- Client 不收察覺了多少，也不收牠盯著誰。改 Client 的人頂多知道聽得到的事。

### 3.4 聲音的資料（`character.json`）

**怪物的聲音全部放在牠自己的 `character.json`**（主會話 2026-12-30 定，和使用者對屍體標題定的同一個方向）。招式與倒下的聲音由 Boss 第 2 個 PR 從 `sfx.json` 搬過來；1a 只加 `moods` 與 `footsteps`，寫法跟著它搬好的樣子。

- 沒選的：全部放 `sfx.json`。角色檔仍要有 `mood` 的名單（編號用），一種怪物的東西會分在兩個檔。

```json
"moods": ["calm", "wary", "hunt", "search"],
"sounds": {
  "moods": {
    "calm":   { "again": { "clip": "object_fps_pvp.audio.monster_breath", "volume": 0.9, "maximum_distance": 14, "group": "effects", "seconds": 2.8, "to_seconds": 3.2 } },
    "wary":   { "enter": { "clip": "object_fps_pvp.audio.monster_growl",  "volume": 1.2, "maximum_distance": 20, "group": "effects" } },
    "hunt":   { "enter": { "clip": "object_fps_pvp.audio.monster_scream", "volume": 2.0, "maximum_distance": 45, "group": "effects", "quiet_seconds": 10 },
                "again": { "clip": "object_fps_pvp.audio.monster_pant",   "volume": 1.2, "maximum_distance": 22, "group": "effects", "seconds": 0.7, "to_seconds": 0.9 } },
    "search": { "again": { "clip": "object_fps_pvp.audio.monster_sniff",  "volume": 1.0, "maximum_distance": 16, "group": "effects", "seconds": 1.2, "to_seconds": 2.8 } }
  },
  "footsteps": { "clip": "object_fps_pvp.audio.monster_step", "volume": 1.0, "maximum_distance": 18, "group": "effects", "stride_metres": 1.1 }
}
```

- **實作時改的寫法**（2026-12-30，數值不變）：原本的例子把聲音寫在 `moods` 裡面。Boss 第 2 個 PR 搬好後，牠的聲音都在 `sounds` 底下、每筆自己寫 `group`、只有 Client 讀，所以分成兩段：`moods` 是名單（規則，兩端要相同），聲音在 `sounds.moods.<名字>` 與 `sounds.footsteps`。`sounds.moods` 寫了名單沒有的名字時拒絕，和招式的名字同樣處理（Boss 分支 `551d5897b` 起）。
- `enter`：變成這種 `mood` 時一次。`quiet_seconds`（選填）：上次播過之後幾秒內不再播，`again` 照常。沒有它的話，繞著方塊跑時最快約 1.7 秒就會再尖叫一次。生出來就帶著大腦起始狀態的 `mood`，所以剛出現不播 `enter`；第一次思考就變成別種時照播。`again`：之後每隔幾秒一次，第一次在進來後過一個間隔。都可以不寫。
- 兩段都選填；一個 `mood` 可以完全沒有聲音，之後只用來接動作。
- 腳步的「一次移動超過幾公尺就不算走路」沿用 `sfx.json` 的 `footsteps.teleport_distance`。
- **變小的規則和其他聲音相同**：`sfx.json` 的 `spatial`（3 公尺內最大聲、之後和距離成反比、隔牆剩四分之一），音量群組用 `effects`。`sfx.json` 沒寫 `spatial`、`footsteps` 或這個群組時，照現在其他聲音的做法：不出聲，記一筆。
- 名字與順序進 `CharacterDigest`（Client 與 Match 要用同一個編號）；聲音不進，和方塊的顏色一樣。
- 模型進來後，同一列加「播哪個動作」。

### 3.5 Client

```text
Frame World
├─ InterpolateMonsters   既有：多帶 MonsterMood，和位置用同一條時間軸
├─ HearMonsters          Boss 第 2 個 PR 的：多看 mood 的變化、間隔、走了幾步
└─ PlaySounds            既有：播清單；位置、距離、隔牆的算法不變
```

- 播放的路用 Boss 第 2 個 PR 的：`HearMonsters` 每個 frame 交出 `PlacedSound`（一個聲音＋位置），`PlaySounds` 播它。`mood` 與腳步加在同一個 System，不碰門的 `PlacedCue`。
- 什麼時候該出聲，放在新的 `present/MonsterVoice.hpp`：純邏輯，不認得 World。腳步沿用 `FootstepTracker`，步距改成由呼叫的人給；怪物的位置沒有「踩在地上」這個欄位，一律當成踩著，所以沒有落地聲，掉下去時水平幾乎不動也不會出聲。
- 角色檔的聲音要一起載入：Boss 第 2 個 PR 已經有 `MonsterClips`，多列這幾個（實作時搬到 `present/SoundCues.hpp`，改名 `ClipsOf`，沒有 Client 的測試也要用）。
- 第一次看到的怪物，只從 `again` 開始，不補播 `enter`。死了就不再出聲；已經開始播的不切斷。
- 單機（Solo）走同一條路。

### 3.6 暫用的聲音

新的 `sounds-src/placeholder_monster_sounds.py`，和既有的 `placeholder_sounds.py` 同樣做法：程式合成、固定種子、每次結果相同。六個檔：呼吸、低吼、尖叫、喘、嗅、腳步。使用者之後給的檔，同名換掉就好。六個檔都登記到 `asset_catalog.json`。

---

## 4. 玩法的數值放在哪裡（給工具「資料」的怪物頁）

工具現在還沒有「角色」與「行為」兩種資料，所以照決定 `v8-arch-gyo2-gameplay-numbers-in-editor`：先放資料檔，登記到工具「資料」第 6 段的前半（角色與行為）。**這張表就是要登記的內容**；C++ 裡不留新的玩法數值；「察覺滿了是 1」是定義，不是可以調的數。既有的 `kArriveMetres`（0.25 公尺，離目的地多近算到）已經登記在那份清單，這批不動。

| 數值 | 起始值 | 檔案與欄位 | 型態 |
|---|---|---|---|
| 看多遠、多寬、幾秒確定 | 第 3.2 節三區 | `brains/stalker.json` `sight.zones[]` 的 `degrees`、`from_metres`、`to_metres`、`near_seconds`、`far_seconds` | 清單，一列一區，全是數字 |
| 蹲下慢幾倍 | 3 | 同檔 `sight.crouch_scale` | 數字，≥ 1 |
| 察覺多少開始起疑 | 0.4 | 同檔 `sight.wary_at` | 0～1 |
| 察覺多久退光 | 5 秒 | 同檔 `sight.forget_seconds` | 秒 |
| 多久看不到算跟丟 | 1 秒 | 同檔 `sight.lose_seconds` | 秒 |
| 聽力 | 1 倍 | 同檔 `hearing`（既有） | 倍 |
| 多久想一次 | 0.1 秒 | 同檔 `think_seconds`（既有） | 秒 |
| 盯多久、張望多久、走開多久、回頭多久 | 1～1.5、3.5～5、3.5、1 秒 | 同檔各狀態 `in_state` 的 `seconds`、選填 `to_seconds` | 秒 |
| 起疑與離開時走多快 | 0.5、0.4 倍 | 同檔 `go` 的 `speed_scale` | 倍 |
| 追丟後多久改去找；多近算到了眼前；卡住多久放棄（都是既有的） | 1 秒；0.6 公尺；1 秒（兩處） | 同檔 `target_unseen.seconds`、`target_within.metres`、`stuck.seconds` | 秒；公尺；秒 |
| 張望的角度、各停多久 | -70、70、180 度；0.6 秒 | 同檔 `glance` 的 `degrees`、`hold_seconds` | 角度的清單；秒 |
| 每種狀態的聲音多大、傳多遠、隔多久；尖叫幾秒內不重播 | 第 3.4 節 | `characters/hooded_spirit/character.json` `sounds.moods.<名字>` 的 `enter`、`again` | 一列一種 `mood` |
| 牠的腳步多大、傳多遠、幾公尺一步 | 1.0、18、1.1 | 同檔 `sounds.footsteps` | 數字 |
| 走多快、轉多快（既有；倍數與偷襲的反應時間都從它們算） | 2.5 公尺／秒、240 度／秒 | 同檔 `movement` | 數字，歸角色頁 |
| 槍聲傳多遠（既有） | 15、25 公尺 | `weapons/<槍>/weapon.json` `noise_metres` | 歸武器，不在怪物頁 |
| 聲音怎麼隨距離與牆變小 | 3 公尺、0.08、0.25 | `audio/sfx.json` `spatial`（既有，這批不改） | 數字 |

**和工具「資料」總宣告第 10.5 節對過**（`2c23f203d`，`tools-data-declaration.zh-Hant.md`；契約看 `tools/editor/docs/data-contract.zh-Hant.md`）：

| 這裡的欄位 | 那邊有沒有 | 要做的 |
|---|---|---|
| 一般的數字、秒、倍數 | 有（`number`） | 無 |
| `zones`、`moods`、`glance.degrees` | 有（`list`；`moods` 用 `unique` 擋同名） | 無 |
| `enter`、`again`、`footsteps` | 有（選填的 `group`） | 無 |
| 原本的 `[0.4, 2.0]` | **沒有**：`span` 只收兩個整數，前面不大於後面 | 這份改成兩個有名字的欄位（已改），工具不用補 |
| `in_state` 原本「有時一個數、有時一對」 | **沒有**，那邊也要把這種寫法改成固定的 | 同上，已改成選填的 `to_seconds` |
| 動作與條件，看 `action`、`is` 決定有哪些格 | 還沒有，是 PR 2-1 的 C1 | 照它；那邊寫動作 5 種、條件 10 種。1b 之後動作仍是 5 種（`look_around` 換成 `glance`），條件 11 種（多 `suspects`）；Boss 第 3 個 PR 再多一種 |
| 狀態包狀態 | 說明檔照 4 層展開 | 新的樹只有 2 層，夠用 |
| 聲音檔的名字、`mood` 的名字 | 沒有「選一個資產」的型別；名字先當文字欄 | 同那邊對招式名字的做法：文字欄，對不對由遊戲說 |

- 對應的 PR：聲音、腳步、`moods` 在 **2-2 角色**；視野、秒數、動作在 **2-3 行為**。兩個的估計都沒算到這些欄位，我粗估各多 100 行。
- 那邊的 2-3 寫的是「看多遠、視野、聽力」三個數字；1b 之後視野是一個清單，總覽要改成列出最遠的一區。
- **先後**：1a、1b 先進，工具照新格式寫一次就好，建議這樣。反過來的話，照原則「編輯器已經有那一種資料時，新的數字同一個 PR 就要能改」，1a、1b 要自己補說明檔，各多約 100 行。

---

## 5. 分批

| PR | 內容 | 程式 | 測試 | 資料、聲音腳本、文件 | 合計 | 先後 |
|---|---|---|---|---|---|---|
| **1a** `v8-product-pvp-monster-voice` | `mood`、`MonsterMood`、角色檔的 `moods` 與 `footsteps`、Client 播聲音、六個暫用檔。`stalker` 只加 `calm`、`search`、`hunt` 三個 `mood`，**牠的行為不變** | 480 | 450 | 200（另加這份宣告約 450） | 約 1,600 | 等 Boss 第 2 個 PR 合併 |
| **1b** `v8-product-pvp-monster-notice` | 第 3.1、3.2 節；`stalker` 換成新的樹 | 520 | 750 | 60 | 約 1,330 | 等 1a 合併（#731 排在 Boss 前面，那時已經在 master） |

- **為什麼 1a 等 Boss 第 2 個 PR**（主會話同意）：它已經寫好同一條播放的路。1a 用它的 `MonsterSounds`，不另寫一份。
- **核准後不用等就能寫的 1a**（疊在 master 上，不碰上面那條路）：大腦讀 `mood`、角色檔讀 `moods` 與 `footsteps`、`MonsterMood` 的寫入與複製、`present/MonsterVoice.hpp`、聲音腳本與它們的測試。等 Boss 的只有「接進 `HearMonsters`」與版本號。
- 合計約 3,000 行，超過 2,000，所以拆。1a 單獨合併就有用：現在完全聽不到牠。1b 不能先做：起疑只有聲音這一個表示，沒有聲音等於看不出來。
- 比設計文件原本估的 2,000 多，原因寫在設計文件第 9 節。

### 模型與檔位

兩個 PR 都是上段（資料格式；1a 另有複製的內容）。

| 角色 | 模型／檔位 | 理由 |
|---|---|---|
| 實作 | Opus／high | 跨多檔，要先理解大腦、複製與播放三處 |
| 設計審查 | Opus／high | card-flow 第 3 節 |
| 純淨 Code Review | 1a Opus／high；1b Fable／high | 1a 以播放與資料為主；1b 是感知與決定的機制 |
| 檢證 | Opus／high | 1b 會反轉既有判定（第 6.2 節） |

### 試玩（確認，不擋合併），交給測試卡

1. 怪物行為-1（1a）：閉著眼睛站在旁邊，分不分得出平靜、追、找；隔著方塊聽不聽得到。
   **牠看不到你之後，還會不會追過來**：被追時繞過轉角躲起來，看牠走到哪裡、找多久、什麼時候放棄。1a 的行為和現在一樣，所以看的是現況。
   問使用者：「牠看不到你之後，想要牠更會追，還是更容易甩掉？」並附上只改 `brains/stalker.json` 就能調的三個數字（括號是 1a 的值）：多久算跟丟（1 秒）、在最後的位置找多久（3 秒）、看多遠（8 公尺）。背景在第 7.3 節。
2. 怪物行為-2（1b）：第 0 節走一遍；躲回去來不來得及；「又直接找到我」的感覺還在不在；躲在方塊後面時，聽不聽得出牠走了、又回頭。

---

## 6. 測試、突變、停止條件

### 6.1 判定

| 條款 | 內容 | PR |
|---|---|---|
| V1 | `mood` 取最裡面有寫的那一層；都沒寫就沒有。大腦寫了角色沒有的 `mood`，拒絕並指出名字 | 1a |
| V2 | 只在改變時寫 `MonsterMood`，同一種不重寫；兩個 Client 與中途加入的第三個，看到的都等於 Match | 1a |
| V3 | `enter` 一次，`quiet_seconds` 內不重播；`again` 的每個間隔都在範圍內（容許多一個 frame）；剛出現時不播 `enter`；中途加入的人聽不到舊的 `enter`；死後不再出聲 | 1a |
| V4 | 怪物的聲音和玩家的腳步用同一個距離與隔牆算法；超過 `maximum_distance` 不播 | 1a |
| V5 | 第 3.4 節每一條拒絕都有案例；`moods` 的名字換順序會改變 `CharacterDigest`，換聲音不會 | 1a |
| V6 | **1a 不改變行為**。同一台機器、改前與改後各建一個執行檔，用出貨的訓練場跑同一份 60 秒的輸入（走近、開槍、躲、被追、被打），逐步比怪物的位置、朝向、招式、血量，要完全相同。不比整個 World 的 digest（多了 component，本來就會變）。這是一次性的證據，放 `build/evidence/`，不進測試 | 1a |
| V7 | Boss 的招式與倒下的聲音，播的檔、時刻、位置都不變 | 1a |
| N1 | 每一區在近、遠、中間三個距離的秒數；兩區重疊取快的；邊界外不算；蹲下乘倍數 | 1b |
| N2 | 看到就加、看不到就減；到 1 才確定；確定後離開一下（不到 `lose_seconds`）仍然確定；滿了就降到 `wary_at` | 1b |
| N3 | 兩個玩家各記各的：看著甲不會讓乙也被確定；死了或離開就刪掉。追甲、甲剛躲起來時，乙在視野裡起疑：牠仍去甲消失的地方。甲從暗處打牠、乙在視野裡起疑：牠去開槍的位置 | 1b |
| N3b | **不隔牆追蹤**：起疑時、剛跟丟時、剛被打到時，玩家躲到牆後再橫移 3 公尺，`lastKnown` 都不動，牠走去的是舊位置 | 1b |
| N4 | 被看不到的人打到：5 秒內看到他的那次思考就確定；過了 5 秒要重新察覺。`lastKnown` 是開槍的位置。從正背後 6 公尺打，到開始追是 0.5～0.7 秒 | 1b |
| N5 | `stalker`：在正面 6 公尺站 1 秒後躲開 → 盯、走過去、張望、離開、回頭一次、回原位；回頭時離家至少 1.5 公尺，而且轉了 120 度以上；離開到回頭之間，Client 至少播一次呼吸，玩家在牆後時音量也不是 0。再站久一點 → 追 | 1b |
| N6 | 追的時候躲到牆後滿 1 秒 → 找；4 公尺處再看到，要約 0.7 秒才追 | 1b |
| N7 | 平靜時聽到槍聲 → 先起疑，走去的速度是一半。有人連續開槍 10 秒，牠仍然一直往前走 | 1b |
| N8 | `in_state` 有 `to_seconds` 時：每次抽到的值都在範圍內，實際離開最多晚一次思考；同樣的輸入跑兩次完全相同；同一隻 20 次裡至少有 3 種不同的長度 | 1b |
| N9 | 沒寫秒數的大腦：看到的那次思考就確定，看不到的那次就不確定，被打到不多記 | 1b |
| N10 | **另一種性格只加資料**：測試做一隻看不見、聽力 2 倍的，不改程式就有不同的行為 | 1b |
| N11 | 出貨的訓練場：四個進場點，不開槍、不走動，60 秒內牠一直平靜（既有 B18 加嚴） | 1b |

量測（只記錄，不設門檻）：1、10、50 隻配 4 個玩家時思考的時間，改前改後；一次完整的遭遇送了幾次 `MonsterMood`、共幾 bytes。

### 6.2 會改到的既有測試

**1a**：`BrainTests.cpp:125` 現在守「狀態不收 `mood`」，**反過來**；同檔 `:109` 與 `MonsterMindTests.cpp:361` 拿版本 2 當「不支援的版本」，改用更大的號碼。其餘只補，判定不變：

- **大腦的版本**：自己寫大腦的 `BrainTests`、`MonsterMindTests`、`MonsterStrikeTests`、`MonsterLandingTests`（8 種）、`MonsterRouteTests`（#731）、`MonsterAreaTests`（Boss）；出貨的 `inn_keeper.json`（Boss）也要升。
- **角色的版本**：寫 `character.json` 的測試檔，master 上 8 個，加上 `MonsterRouteTests` 與 `MonsterAreaTests`。
- **測試自己的角色配出貨 `stalker` 的，角色要加 `moods`**，否則 V1 會拒絕：`MonsterMindTests`、`MonsterStrikeTests`（`slammer`）、`MonsterRouteTests`（`walker`）。
- `SoundCuesTests.cpp`：`FootstepTracker::Observe` 的步距改由呼叫的人給，三處呼叫跟著改。
- `MonsterStrikeTests.cpp:463`「兩個 Client 與中途加入的第三個」：多比 `MonsterMood`（就是 V2）。

**1b**（行號照 #731 的分支）：

| 測試 | 現在守的 | 改成 |
|---|---|---|
| `MonsterMindTests.cpp` `[mm-keep]` | 正在追的人繞到背後 3 公尺仍看得到 | **反過來**：看不到；1.5 公尺內才看得到。[使用者的抱怨正是這一條]（認出之後 `turned_away_seconds` 秒內例外，見 keeps-noticed。） |
| 同檔 :142、:145（`[mm-lost]` 那個案例的前半） | 有看得到的目標時，不換成更近的人；案例裡的目標站在背後 | 目標在背後這一半反過來；「不換」這個性質**改放在正面重驗**，不能一起丟掉。:152「背後的第一人看不到」本來就這樣，不變 |
| 同檔 `[mm-stalker]`、`[mm-stuck]` | 看到 → 追；聽到 → 直接去找 | 加上起疑與離開的步驟；最後回到原位、面向原來的方向不變 |
| 同檔 `[mm-turn]`、`[mm-look-round]` | 轉身不超過上限；不倒著走；找的時候剛好轉一圈 | 上限不變；「不倒著走」改在回頭之後回家的那段驗（走去查看之前已經先盯著，那段不必轉身）；一圈改成三個角度 |
| 同檔 `[mm-apart]`（:407） | 兩隻不在同一步思考；128 步內要看到 10 次以上 | 守的事不變；要約 1.6 秒才確定，所以步數加長 |
| 同檔 `[mm-not-started]`（:382） | 開始前不看、不聽；開始後約 79 步就看得到 | 開始前的部分不變；開始後要約 86 步，步數加長 |
| 同檔 `[mm-fell-out]`（:303） | 走出場外掉下去會死、會再來 | 守的事不變；先盯再慢走，等待的上限加長 |
| 同檔 `[mv-mood]`（1a 加的） | 看到 1 秒後是 `hunt` | **反過來**：先是 `wary`，再 1 秒才是 `hunt`。寫入次數多一次；「變了才寫」不變 |
| `BrainTests.cpp` | 格式、出貨的 `stalker` | 版本 3 的格式與新的樹 |
| `MonsterStrikeTests.cpp` 用出貨 `stalker` 的 6 個案例 | 繞到側面不轉、冷卻時轉向、出招中聽到的事、打四下打死、兩個 Client、出貨訓練場 | 守的事都不變。照現在的等待上限估計都夠（最緊的是出貨訓練場「走過去會被打」：約 3.9 秒，上限 5 秒），動工時實跑確認 |
| `MonsterRouteTests.cpp`（#731）「開槍後放棄、找一圈、回家」 | 步驟是 calm、walk、look、calm | 步驟換成新的樹；「頂住 1 秒就放棄、最後回到家」不變 |
| 同檔「繞方塊跑，牠一直跟著」`[mp-shipped-chase]` | 一開始用「聽到」讓牠追；全程離玩家不超過 4.2 公尺 | 守的事不變，開始改成「已經確定」，因為聽到之後會先盯著。**實跑後仍不成立，就算一條反轉**，計入停止條件 4 |
| 同檔兩個 Client 看牠繞過門 | 用「聽到」讓牠走過去，700 個 frame 內到 | 速度減半，上限加長 |
| 同檔 `[mp-shipped-block]`、`[mp-shipped-door]`、`[mp-below-seen]`、`[mp-below-two]`、`[mp-crowd-prey]`、`[mp-apart]` | 繞過方塊、穿過門、到不了的人、兩隻互相讓路 | 守的事不變；要先察覺，等待的上限加長 |
| 同檔 `[mp-below-heard]` | 頂住滿 1 秒才放棄 | 不變；半速時腳步每 3 步才算前進一次，下限放寬 2 步 |

其餘測試自己寫的大腦：`sight` 改寫成一區、不寫秒數，判定不變。

**查過、判定不受影響的**（讀程式，沒有執行）：

- `MonsterLandingTests.cpp`：8 種大腦都是看 360 度、不用聽的，所以拿掉「正在追的人不看角度」對它們沒有差別。17 個案例只換 `sight` 的寫法與版本。
- `ClientTests.cpp` 的怪物案例：測試內容把出貨怪物的大腦拿掉了（`tests/object_fps_pvp/data/content/spawns/hooded_spirit.json`），沒有大腦就沒有 `MonsterMood`，所以不會多出聲音。怪物在走的那個案例由測試自己移動，角色檔有 `footsteps` 時會有腳步聲，那個案例只比位置。Boss 加的「招式的聲音各一次」要重跑，它守的正是 V7。
- `HitMarkTests`、`MonsterTests`（只有一條用到 `stalker` 的錯誤訊息，那個檢查在 `mood` 之前）、`MonsterLootTests`、`LocalTests`、`WalkTests`：不用大腦，只有版本號。
- `core_script`：怪物沒有大腦。

### 6.3 突變

照 card-flow 第 4.3 節；V、N 每條至少一個手寫的，寫在暫時清單，不進長期清單。例：兩區取慢的、蹲下不乘、確定後立刻忘記、跟丟後不降、看不到也更新 `lastKnown`、被打到後不看也算確定、`mood` 取最外層、中途加入照播 `enter`、尖叫不看 `quiet_seconds`、起疑的人蓋掉開槍的位置、間隔固定用短的。

### 6.4 停止條件

1. 要改 `engine/**` 任何一個檔。
2. V6 有任何一步不同。
3. 要第二個新的複製 component，或改既有複製 component 的欄位。
4. 第 6.2 節以外，要反轉的既有判定超過 3 條。
5. 任何一個 PR 超過估計的 1.5 倍。
6. N11 不成立（進場就被察覺），而且改資料解決不了。
7. 同一個測試失敗，照 gearbox〈失敗の判定〉判到第 3 類。

時間盒：不適用（實作批）。

---

## 7. 接點與並行的卡

### 7.1 版本號（2026-12-30 讀各分支）

合併順序（主會話）：#726 → #732 → #729 → #731 → #730 → #701 → Boss 第 2 個 → **1a → 1b**。

| | 現在 | 前面的會變成 | 1a | 1b |
|---|---|---|---|---|
| `MonsterMood` 的 codec | 沒有 | — | **1** | 不變 |
| 既有的 codec：`MonsterBody` 1、`MonsterHealth` 1、`MonsterAct` 2 | | 都沒有人改 | 不變 | 不變 |
| `character.json` | 13 | #730：14；Boss 第 2 個：15 | **16** | 不變 |
| `CharacterDigest` 的標記 | `/4` | Boss：`/5`（#730 也升的話順延） | **`/6`** | 不變 |
| `brains/<id>.json` | 1 | Boss 第 2 個多一隻 `inn_keeper`，版本 1 | **2** | **3** |
| `audio/sfx.json` | 7 | 聲音搬走後要不要升，由 Boss 第 2 個 PR 定 | 不變 | 不變 |

- **wire 不會撞**：各 component 的 codec 版本是分開的。#732 與 #701 沒有加或改任何 codec；#726 把門與開關合成一個 component，和怪物無關。
- 會撞的只有**檔案的版本號**，後合併的加 1，git 不會提醒：寫死版本的測試會失敗，所以併入後要重跑全部。
- Boss 第 3 個 PR（還沒核准）會在大腦加 `health_below` 條件、`character.json` 再升一次，排在誰後面就再加 1。

### 7.2 一起改到的檔

| 卡 | 一起改到的 | 先後 |
|---|---|---|
| 怪物繞路 #731 | `MonsterMind.cpp`、`Monsters.cpp`、`MonsterRouteTests.cpp` | 先合併 |
| 怪物掉落 #730 | `character.json`、`MonsterView.cpp` | 先合併 |
| 延遲補償 #701 | `RemoteView.hpp`、`RemoteView.cpp`、`ContentHash.cpp`，改的行不同；它記位置，不記 `mood` | 先合併 |
| 受傷與用藥 #732 | 只有 `ClientWorld.cpp`，改的地方不同 | 先合併 |
| Boss 第 2 個 PR | `MonsterSounds.*`、`MonsterView.cpp`、`MonsterMind.cpp`（看得到的人多一個「在區域裡」的條件）、`CharacterDefinition.*` | 先合併。它的大腦在 1b 改成一區 `zones`、不寫秒數；區域的條件在算 `noticed` 之前檢查，區域外的人不會讓牠起疑 |
| 工具「資料」2-1～2-3 | 第 4 節 | 建議在 1b 之後 |

- 〈後續小事〉（`rebuild-batch-plan.zh-Hant.md`）查過怪物、`MonsterMind`、`sfx`、腳步：沒有一列的觸發是這批。「怪物的更新頻率與相關性」不受影響：這批不讓牠走更久。
- 怪物大腦宣告第 8.3 節「腳步、門響也能聽到」由第 2 批做；「揮擊的聲音」仍等音檔，不在這批。
- 待開卡：第 2～5 批，照設計文件第 9 節的順序。觸發是 1b 合併。
  - **第 3 批（追得比玩家快、會撲）要一起比「揮擊好不好閃」**：怪物大腦-3 的三組還沒給使用者看，主會話 2026-12-31 併進第 3 批，因為那時追的速度與招式都會變，數字要重定。起因是使用者 2026-12-29：「可以，怪物攻擊頻率需要調整，要不然會很容易散開了。」
    三組的起點（蓄力／打得到多遠／角度；每次間隔都是 1.4 秒）：B 0.8 秒／1.5 公尺／120 度，C 0.7 秒／1.5 公尺／120 度，A 0.6 秒／1.0 公尺／60 度。現在出貨的是 0.8 秒／1.0 公尺／60 度、間隔 2.0 秒。
    題目與步驟在主 checkout 的 `build/evidence/v8-product-pvp-monster-brain/play-test-dodge/cases.zh-Hant.md`。那裡的副本是舊程式（`cf59fa9fb`，`character.json` 版本 11），沒有啟動過；第 3 批要用當時的程式重做，不能直接拿來比。

### 7.3 之後要改：跟丟（使用者 2026-12-30）

使用者試玩怪物繞路-1（當時的 master，還沒有這批）後的原話：「可以繞，但是怪物會丟失視野。這個沒問題，先這樣，不過後面會改。、」
他接受現況，**沒有說要怎麼改**，所以 1a、1b 的程式不因此改動；怪物行為-1 試玩時問（第 5 節〈試玩〉）。他 12-29 說的是另一面：「我離開他的視野，他也可以再次找到」。

被追時繞過轉角，牠看不到你之後（讀資料與程式得出，沒有實跑）：

| 版本 | 牠怎麼做 |
|---|---|
| 現在的 master、1a | 朝最後看到你的位置走，滿 1 秒算跟丟；走到那裡，原地轉一圈，共停 3 秒，沒看到就回家。你躲起來之後換的位置，牠不知道；途中一看到你就馬上再追 |
| 1b | 一樣走到最後的位置；改成左、右、後各看一下，停 3.5～5 秒；慢慢離開，3.5 秒後回頭看一次才回家。再看到你要重新確定（4 公尺約 0.7 秒），所以**更容易甩掉牠** |
| 第 2 批 | 找法不變；多了聽得到腳步、落地、門：躲起來之後站著走動，牠會改去聲音的地方 |
| 第 5 批 | 到了最後的位置，再去附近 2～3 個躲得了人的地方找。在宣告裡，要牠「不那麼容易丟」主要靠這批 |

不用等第 5 批、只改 `brains/stalker.json` 就能調的：多久算跟丟（`target_unseen.seconds`，1b 之後還有 `lose_seconds`）、在最後的位置找多久（`in_state`）、看多遠。

---

## 8. 我自己判的（使用者可以推翻）

- 起疑時完全安靜，不加緊張的背景聲：突然安靜最容易察覺，也最省。
- 被打到但看不到人時，牠直接去找：沒有一聲反應，只有約 1～3 秒後的嗅聞。「被打縮一下、叫一聲」是第 2 批。
- 尖叫這批只給玩家聽，不會引來別隻；第 4 批才會。
- 聽不清楚的玩家（沒開聲音、聽力不好）這批沒有替代方法，只剩看牠停下、轉過來。頭上記號是 Q1 沒選的 B，之後可以做成設定，不在這批。
- 用耳朵聽得出方向靠左右聲道；前後分不出來，和現在玩家的腳步聲一樣。

## 9. 沒有確認的

- 沒有跑過遊戲。秒數與距離是設計文件的模型算的（平地、沒有牆、沒有延遲）；音量是照現在的公式算的，沒有用耳朵聽過。
- `MonsterMood` 一次的實際 bytes、思考多花的時間，都沒有量，1a、1b 各自量。
- #731 還沒合併；它若再改 `SeenNow`、`stuck` 或 `HasArrived`，1b 動工時重新核對第 3.1、3.2 節。
- 第 6.2 節的判斷是讀程式推的，沒有執行。Boss 第 2 個 PR 還沒合併，它若再改聲音的路，1a 動工時重新核對第 3.4、3.5 節。
- 隔著牆 6 公尺，呼吸的音量約 0.11、低吼約 0.15（自己的腳步是 1.2）。聽不聽得到只能用耳朵試。

## 10. 敵對式檢查

Opus／high，2026-12-30，對象 `124e76ee1`；只給這份、使用者原話與程式（含 #731 的分支），沒有執行。blocker 2、should 8、nit 7，全部採用。最重要的兩條：

- 原本的條文會讓牠在剛跟丟和剛被打到時，隔著牆知道你現在的位置，正是使用者抱怨的事。改成只從看得到的人更新，加 N3b。
- 原本走開只有 2 秒，呼吸聲來不及響，「以為安全了」聽不出來。改成 5 秒，N5 加驗。


**第二次**，同樣的模型與材料，對象 `3928c7ae0`。blocker 1、should 5、nit 8，全部採用；它也重推了第一次的兩個 blocker：單人時沒有一條路會讓牠知道牆後的現在位置，呼吸一定會響。主要改了：

- 從 6 公尺處回家只要 4 秒，走 5 秒才回頭的話牠已經到家，看不到「突然停下、回頭」。改成慢一點、早一點回頭，N5 改驗離家多遠與轉了幾度。
- 多人時，起疑的人會蓋掉「甲消失的地方」與「開槍的位置」。補上優先順序，N3 加兩個案例。
- 被打的紀錄會被太早刪掉；尖叫最快約 1.7 秒就會重複。各補一條規則。

第二次之後改的（上面這些、第 3.4 節、第 4 節的欄位寫法、第 6.2 與 7 節）沒有再檢查。
