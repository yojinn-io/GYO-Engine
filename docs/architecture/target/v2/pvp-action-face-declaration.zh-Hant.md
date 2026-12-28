<!-- batch: v8-product-pvp-action-face -->

# 物件互動第 3 批：提示與開畫面各收成一處（宣告）

Object_PvP，機制（遊戲層）。研究：`research/interaction-design-research.zh-Hant.md`（以下稱研究文件）第 5.5 節。前一批：`v8-product-pvp-container-on-object`（yojinn-io/GYO-Engine#628）。

狀態：主會話 2026-12-26 審完，同意 J1～J4，補了兩點（第 2.2 節的先後、第 9 節第 5、6 條）。使用者 2026-12-26 核准動工（原話「照建議」）。主會話 2026-12-28 同意先疊在第 2 批的 `b53cfeb44` 上寫，還沒建置。實作後和核准的草稿不同的地方只有寫法，列在第 13 節。

使用者的核心（原話）：「按鍵E是一個觸發事件，在選定目標後按下E，就會觸發目標的事件，至於會發生什麼和E沒關係，看目標綁定的事件是什麼。」

## 0. 結論

- 現在「看著它時顯示什麼字」有 8 個 System，「按 E 之後 Client 做什麼」有 3 個 System，每個都先問目標是哪一種物件。
- 改成目標回答一份 `ActionFace`：顯示哪一行字、開哪一種畫面、是不是出口、能不能長按撿起。提示的 System 剩一個，處理按 E 的 System 剩一個，兩個都只讀這份回答。
- `FixtureKind` 拿掉。帶 `Container` 的物件一律顯示「調べる」並且打得開，不必再列舉寶箱、屍體。
- 玩家看到的字、畫面與操作都不變，沒有要使用者決定的題目。
- 不改 `engine/**`、連線內容、存檔、scene 格式。
- 有兩處和研究文件不同，主會話已同意：回答由 Sim World 現算，不是畫面 World 的 component（J1）；門不改成 component（J2）。

## 1. 現況核對

程式照 `b53cfeb44`（第 2 批併入 master `1858f2347` 之後）重新核對。路徑省略 `games/object_fps_pvp/src/client/`。這一節寫的是改之前的樣子。

| 做什麼 | 位置 | 怎麼認目標 |
|---|---|---|
| 門的提示 | `InteractionView.cpp:102` | `ClientDoors` 裡有沒有這個 id |
| 地上物品的提示 | `GroundView.cpp:31` | `ShownGroundItem` |
| 屍體的提示 | `CorpseView.cpp:19` | `Corpse` |
| 出發口、商人、倉庫箱、撤離點、寶箱的提示 | `FixtureView.cpp:44`、`:66`、`:73`、`:80`、`:87` | `FixtureKind` |
| 出口的按下計數、開始翻找、記下打開的對象 | `InventoryScreen.cpp:561`（`OpenInventory`） | `FixtureKind` 三種、`Corpse`、`ShownGroundItem` |
| 開對話 | `ClientWorld.cpp:2403`（`OpenTalk`） | `FixtureKind::Merchant` |
| 開倉庫 | `ClientWorld.cpp:2519`（`OpenStash`） | `FixtureKind::Stash` |
| 長按撿起 | `ClientWorld.cpp:689`（`AskOfE`） | `ShownGroundItem` |

兩端現在不一致的地方：第 2 批之後，Match 判斷「能不能翻」只看 `Container`（`world/Search.hpp` 的 `Searchable`），Client 仍列舉寶箱、屍體、地上的容器。新做一種帶 `Container` 的物件時，Match 會翻，Client 沒有提示也不開頁。現在的地圖沒有這種物件，所以玩家還碰不到。

## 2. 做法

### 2.1 目標的回答

新檔 `include/object_fps_pvp/client/ActionFace.hpp`（公開的 header，測試直接問它）：

```cpp
// The page an action opens (a kind of page, not of thing).
struct OpensNothing final {};
struct OpensContainer final {};                    // the inventory page, at the target, once the Match searches it
struct OpensTalk final { std::string merchant; };
struct OpensStash final {};
struct OpensWayOut final {};                       // no page of its own: Tab opens none until the authority has answered
using Opens = std::variant<OpensNothing, OpensContainer, OpensTalk, OpensStash, OpensWayOut>;

struct HoldToPickUp final { bool fits = false; };  // whether it could be picked up now

// What the interaction key does at a thing now, as the player is told it.
struct ActionFace final {
    std::optional<present::UiLine> line;           // none: nothing is said ({key} is filled in by the prompt)
    std::vector<present::Filled> values;           // the line's other placeholders
    std::optional<NamedCount> about;               // the info line: an item's name and count
    Opens opens;
    std::optional<HoldToPickUp> hold;              // held, the key picks it up; none: a hold is as a tap
};
```

- 回答裡放的是**哪一行字**，不是組好的字。`lines.json` 的內容在畫面 World，文字在那裡組。
- `present::Say` 多一個收 `span` 的版本，原本的不動。
- 研究文件的 `ActionId action` 這一批不放。綁定還不存在，欄位沒有人讀；第 4 批加。

### 2.2 誰回答

每種物件在自己的檔案寫一個函式，讀 Sim（或 Solo）World 的 component，不是自己這種就回 `nullopt`：

| 函式 | 讀什麼 | 回答 |
|---|---|---|
| `DoorFace` | `DoorShape`、`DoorState`、`NotReceiving` | 開或關的那行字；Match 沒在送時沒有字 |
| `GroundFace` | `OnGround`、`Item`、`Stack` | 四種撿起／翻找的字、名稱與數量；物品是容器或實體帶 `Container` 時 `OpensContainer` 與 `hold` |
| `ContainerFace` | `Container` | 「調べる」、`OpensContainer`。寶箱、屍體、之後的冰箱與怪物屍體都是這一個 |
| `MerchantFace` | `MerchantStand` | 「話しかける」、`OpensTalk` |
| `StashFace` | `StashChest` | 「倉庫を開く」、`OpensStash` |
| `DeployFace` | `DeployGate`、`DeployState`、`NotReceiving`、隊伍規則、`LeftTheOthers` | 出發的字與人數、`OpensWayOut`；從多人局過來的單人換成「一人で出発する」 |
| `ExtractFace` | `ExtractPoint` | 「撤離する」、`OpensWayOut` |

`FaceOf(world, id)` 依序問這些函式，用第一個回答。`GroundFace` 排在 `ContainerFace` 前面：躺在地上的東西要能撿起，不能只剩「調べる」。現在沒有實體同時帶 `OnGround` 與 `Container`（地上的容器，格子來自物品定義，`Container` 只放在寶箱與屍體上），所以先後目前不影響結果；清單旁的註解寫明先後與理由，並用測試守住（第 9 節第 5 條）。`SnapshotOf` 只對焦點問一次，和焦點的 id 一起放進快照。

`DeployFace` 只負責讀 World，換成回答的部分是 `DeployAction`（同一個公開 header），單元測試問它。`LeftTheOthers` 是 Solo World 的 Resource，建 World 時由 `ScreenChange::afterMulti` 寫入。

出發口的人數沒送來時，現在是「沒有字，但按 E 仍算按了出口」。新做法照舊：`line` 是空的，`opens` 仍是 `OpensWayOut`。

**回答的約定（第 4 批照用）**：

- `nullopt` 只代表「不是我這種」，接著問下一個函式。
- 是我這種、但現在答不出來（門沒在送、規則或自己的玩家不在），回一份沒有 `line` 的 `ActionFace`。這樣不會輪到後面的函式搶答。
- Client 說的要和 Match 做的一致。躺在地上又帶 `Container` 的東西，Match 是先翻（`world::Searchable`），所以 `GroundFace` 也這樣說。

### 2.3 誰讀

新檔 `FocusCardView.hpp`、`FocusCardView.cpp`，放焦點卡的登記、`ApplyFocus`、`WriteCard` 與下面兩個 System：

- **`PromptFocus`**：把 `ActionFace` 的那行字與資訊行寫進焦點卡。那行字在 `lines.json` 沒寫時，資訊行也不顯示（現在的規則）。
- **`UseFocus`**：遊戲中、還沒出發、這一個 frame 按了 E 時跑：
  - `OpensWayOut` → 出口的計數加一，並忘掉還沒打開的對象（後半是 #596 的規則）。
  - `OpensContainer` → 翻找的計數加一，記下 `Opened`。
  - `OpensTalk` → 記下商人，要求對話頁。
  - `OpensStash` → 要求倉庫頁。

`OpenInventory` 只剩「Tab，或 Match 已經開始翻這次的對象 → 打開背包頁」，不再讀目標。順序是 `ForgetOpened` → `UseFocus` → `OpenInventory`。`OpenTalk`、`OpenStash`、`PressedAt`、8 個提示 System 與 `FocusPromptSet` 拿掉。`AskOfE` 改讀 `hold`。

同一個 frame 同時按 E 和 Tab 時，現在是 Tab 贏：三個 System 都寫 `GamePageRequest`，沒有寫先後的照登記順序跑（`docs/architecture/target/kernel.zh-Hant.md` DI-KS 5），`OpenInventory` 登記在最後，後寫的蓋掉先寫的。新的順序保持這個結果。

### 2.4 固定物的外形

`FixtureKind` 除了給提示用，還用來從五種 component 各取一次外形。為了整個拿掉它：

- `FixtureShape` 改成實體自己的 component，由 `FixtureObject` 放一次。`MerchantStand`、`StashChest`、`DeployGate`、`ExtractPoint`、`LootChest` 不再各存一份。
- `FixturesOf` 改成對 `FixtureShape` 走一次，快照只剩 id 與外形。新的固定物不必改畫面程式。
- `FixtureShape`、`FixtureBox`、`FixturePose` 搬到 `world/FixtureShape.hpp`，不含 scene 的讀取。`ClientExchange.hpp` 改引入它，不再引入 `Fixtures.hpp`。
- **digest 不變**：雜湊的先後仍是標籤、外形、其餘欄位。動工時把現有每一張 scene 改前改後的 digest 比對一次，結果放進證據。

### 2.5 做完後，加一種東西要改哪裡

| | 要改的地方 |
|---|---|
| 冰箱（帶格子的固定物） | 只有資料（第 2 批已做到，這一批保持） |
| 不是寶箱也不是屍體、但帶 `Container` 的實體 | 生成它的那一處；提示與開頁不用改 |
| 任務白板（QB2） | component 與 scene 讀取；一個 `Face` 函式與清單一行；`Opens` 多一種、`UseFocus` 多一個分支；`GamePage` 多一個值與任務頁；一行字。`FixtureView`、`InventoryScreen`、`ClientExchange` 不用改 |

## 3. 自己判的

- **J1：回答由 Sim World 現算，只算正在看的那一個。** 比過兩種：
  - A 研究文件的寫法：畫面 World 裡，每種物件的 System 把 `ActionFace` 寫成目標身上的 component。畫面 World 現在沒有「這是商人」「這扇門開著」這些 component，要先從 Sim World 逐種搬過去，等於換個形式留下 `FixtureKind`。所有物件都要一直更新，地上物品的「放不放得下」每件都要試算一次。
  - **B（採用）**：事實本來就在 Sim World 的實體上，問的時候才算。沒有第二份資料，也就沒有過期的問題。
  - 代價：`FaceOf` 有一份 7 個函式的清單，新種類要加一行。A 也要在建 World 的地方加一行登記，差別不大。研究文件不選函式表（C5）的理由是一個 System 得宣告全部種類的讀寫；`FaceOf` 在 World 交換時跑，不是 System，沒有這個問題。
  - 別家的做法：Godot 顯示說明文字時，由 Viewport 向滑鼠下的那個 Control 問 `get_tooltip`，不預先寫好每一個（本機 `godot` `94fc09c`，`scene/main/viewport.cpp:1590`、`scene/gui/control.cpp:4641`）。Lyra 也是由查詢的一方向物件要選項清單（研究文件第 3.1 節，文件等級）。Bevy 沒有對應的現成功能：`bevy_picking` 只提供游標下是誰（`crates/bevy_picking/src/hover.rs:64` 的 `HoverMap`），要說什麼由使用者自己寫。
  - 使用者說的「放在場景物件身上」不受影響：能不能翻、門開著沒有、是哪個商人，全部在物件的 component 上，`ActionFace` 只是把它們轉成給玩家看的樣子。
- **J2：門留在 `ClientDoors`。** 研究文件要門改成 component，是因為提示要從畫面 World 的實體讀。照 J1 不需要，只從 `ClientDoors` 拿掉給提示用的 `receiving`。
- **J3：`FixtureShape` 改成 component（第 2.4 節）。** 不做也能拿掉 `FixtureKind` 這個 enum，但會留下一份五種類型的清單，任務白板還要再加一行。約 100 行。主會話審定放進這一批。
- **J4：當上段處理。** 不動協議與資料格式，但任務白板和第 4 批都建在 `ActionFace` 上，也動到權威端 World 的 component。判斷不出來時照 `agents/navigator.md` 算上段。
- **J5：焦點卡搬出門的檔案。** 批次表〈後續小事〉焦點卡那一列的 (2) 就是這件事，順手完成。

## 4. 不做

- 不做綁定、`ActionId`、開關（第 4 批）。
- 不改任何提示文字，不加屍體的資訊行（批次表 T2，要先問使用者寫什麼）。
- 不改伸手距離、焦點的判定、長按的規則、門的擺動與聲音。
- 不改 Match 怎麼處理 E。

## 5. 看得到或操作有變的

讀程式比對過，沒有。逐項：

- 提示的字、資訊行、何時消失：同一份快照算出來，換算的地方不同，結果相同。
- 按 E 開對話、倉庫、背包的時機：相同。對話與倉庫當下開，容器等 Match 開始翻才開。
- 等出口回覆時按 Tab 不開背包：相同。
- 同一個 frame 按 E 和 Tab：相同（第 2.3 節）。
- 只帶 `Container` 的新物件會有提示、打得開：是新行為，但現在的地圖沒有這種物件。

動工後發現任何一項不同，就停下來列給使用者決定。

## 6. 和別的分支重疊

動工前寫的表。`b53cfeb44` 已經有撤離、結算頁、控制台、受傷關畫面、怪物本體、大廳與天空；第 1 節照它核對過。還沒進來的由主會話排順序，合併 master 時再看一次。

| 分支 | 重疊 | 處理 |
|---|---|---|
| 撤離 #596、結算頁 | `FixtureView.cpp`、`InventoryScreen.cpp` 的出口段、`ClientWorld.cpp`、`lines.json` | 內容已看過，兩個分支在這兩個檔的改動相同。(1) 出口按 E 時忘掉還沒打開的對象 → 搬進 `UseFocus`。(2) 單人、從多人局過來時出發口換一行字，現在讀畫面 World 的 `GameOrigin::afterMulti` → `BuildSolo` 從 `ScreenChange` 收這個值，交給 `DeployFace` |
| 控制台 #603、設定頁 | `ClientExchange.hpp`、`InteractionView.*` 加開發者用的外框 | 各自加段落。`BuildInteractionFocus` 留在原檔，不搬，減少衝突 |
| 受傷關畫面 | `InventoryScreen.cpp` 的 `CloseInventory` | 不同函式 |
| 怪物本體兩個 | `ClientExchange.hpp`、`ClientWorld.*` | 加段落 |
| 背包小視窗 `v8-product-pvp-pack-window` | 目前只有宣告，預期 `GroundView`、`InventoryScreen` | 誰先都可以。地上的背包由 `GroundFace` 回答 |
| 大廳、天空、滑軌小修 | `ClientTests.cpp`、`ClientWorld.cpp`、`mutations.json` | 加段落 |

## 7. 後面的卡撐不撐得住

- **第 4 批綁定**：撐得住。`FaceOf` 先查 `used` 綁到誰的哪個動作，再問那個目標；開關顯示門的「開ける」就是問門。`used` 寫成空的就沒有回答，也就沒有提示。綁到門不用再改；綁到容器時要多一處：`UseFocus` 打開的是焦點本身，`OpensContainer` 要帶上目標的 id，否則開的是開關。綁的門 Match 沒在送時，開關也沒有提示。第 4 批的宣告要寫這兩點。綁定在 Sim World 的實體上，不必送到畫面 World。
- **第 4 批的兩個輸入**（開關的狀態、門把要求記住）：都在 Match 端，這一批不碰，也不擋。
- **任務白板 QB2**：撐得住，要改的地方見第 2.5 節。「出發後頁面自動關」用現有的 `DepartureStaying` 與倉庫頁相同的寫法。
- **要鑰匙的鎖 PZ2**：撐得住。提示要看身上有沒有鑰匙，玩家的物品在 Sim World 讀得到。
- **怪物屍體 M4**：撐得住。它帶 `Container` 就有提示、打得開。

## 8. 批次表的相關列

| 列 | 判定 | 理由 |
|---|---|---|
| `LootChest` 與 `FixtureShape` 搬到不含 scene 讀取的 header | **做完剩下的一半** | 第 2.4 節。`LootChest` 不必搬，Client 不再讀它 |
| 焦點卡 (2)：註冊與 `WriteCard` 搬成自己的單元 | **這次做** | J5 |
| 焦點卡 (1)(3)：`ItemLine` 與 `MerchantLine`、`{{ }}` 跳脫 | 不做 | 商人檔的讀法與文字的組法，和提示的收斂無關 |
| T3 焦點提示的 System 改用 SystemSet 排順序 | **不再需要** | 現在已經是 `FocusPromptSet`；收成一個 System 後連它也拿掉 |
| T2 屍體焦點卡的資訊行 | 不做 | 要先問使用者。之後只要在 `ContainerFace` 填 `about` |
| HUD 與結算文字搬進資料檔 | 不做 | 提示的字早就在 `lines.json` |
| I4-death 的「Client 畫面交換拆檔」等 | 不做 | 和提示無關 |
| 過場 `seen late` 偶發失敗（觀察中） | 不做 | 原因在輸入的時序 |

## 9. 測試與突變

**既有判定**：預期一條都不改。只有取外形的寫法要換（`Get<ExtractPoint>()->shape` 改成 `Get<FixtureShape>()`，`ExtractionTests.cpp`、`ClientTests.cpp`、`SafehouseTests.cpp` 共 5 處），比對的內容不變。所以沒有要寫五點說明的測試。

**新增**：

1. 只有 `Container`、`Interactable` 與碰撞盒的實體：有提示，按 E 打得開。改動前的程式會失敗。
2. 同一個 frame 對商人按 E 又按 Tab：開的是背包。改動前後都要過，先在改動前的程式上跑一次。
3. 出發口的人數沒送來時按 E：沒有字，但在 Match 回覆前 Tab 不開背包。同上，改動前後都要過。
4. `DeployAction` 的單元測試：各自出發、一起出發、單人從多人局過來、人數沒送來。
5. 清單的先後：一個同時帶 `OnGround`、`Item` 與 `Container` 的實體，回答是地上物品的（有 `hold` 與名稱），不是 `ContainerFace` 的。對應一條突變：把兩個函式對調。同一個測試再守兩件：不是容器的物品帶了 `Container` 時說的是翻找；自己的玩家不在、答不出來時，不會由 `ContainerFace` 搶答。
6. 門從「沒在送」變回「在送」：經過 Match 真的停送再恢復，逐 frame 看提示，從標記消失的那個 frame 起一直有字。現有的測試是直接在 Sim World 插拔標記，狀態一直都在，看不到這件事。

**清單（2026-12-28 更新）**：動工時改寫了下面 39 條。#674 之後它們都不在長期清單裡，所以這個 PR 不改清單；下面的說明留作紀錄。

**突變**：改寫 39 條，都保留 id，不刪。換位置之後，每一條的 `find` 都恰好一次，改壞的程式也都過得了編譯器的語法檢查。

- 提示的：`pvp-door-prompt-flipped`、`pvp-door-prompt-not-received`、`pvp-prompt-kept-on-other-target`、`fc-card-kept-on-other-target`、`pvp-safe-prompt-no-count`、`pvp-safe-prompt-stale`、`pvp-depart-each-prompt-counts`、`mc-prompt-no-focus`、`pvp-stash-prompt-missing`、`pvp-chest-no-prompt`、`pvp-corpse-no-prompt`、`pvp-safe-fixtures-not-drawn`。
- 地上物品的：`fc-pickup-no-info`、`fc-pickup-info-without-action`、`fc-search-prompt-not-chosen`、`fc-ground-name-is-id`、`pu-prompt-fits-ignored`、`pvp-pack-full-prompt`、`pvp-open-prompt-no-room`。
- 按 E 的：`mc-talk-no-focus`、`mc-talk-any-fixture`、`mc-talk-skipped`、`pvp-depart-talk-after-departure`、`pvp-depart-stash-after-departure`、`pvp-extract-searched-kept`、`pvp-opened-tab-keeps`、`pvp-stash-opens-anywhere`、`pvp-invui-exit-no-gate`、`pvp-invui-exit-no-point`、`pvp-invui-exit-any-target`、`pvp-chest-e-opens-none`、`pvp-corpse-e-opens-none`、`pvp-open-ground-no-page`。
- 外形的：`pvp-chest-not-gathered`、`pvp-chest-not-standing`、`pvp-safe-merchant-id-unread`、`pvp-safe-fixture-color-in-digest`、`pvp-chest-digest-no-table`。
- **預期訊息要換的**：`pvp-door-state-not-pictured`。它拿掉快照裡門的狀態，現在由提示的判定抓到；之後提示不讀快照，改由同一個測試的「門打開了」那一條抓到。
- 寶箱與屍體的提示、開頁之後是同一行程式。四條突變用格子的種類（編號格或身體格）分開，各自仍只破壞一邊。

新寫 10 條（`pvp-face-*`），用來證明這份宣告的條款，**不進清單**：照 `card-flow.zh-Hant.md` 第 4.3 節（`v8-arch-gyo2-mutation-keep-few`，2026-12-28 起），放在主 checkout 的 `build/evidence/mutation-temporary/claude/pvp-action-face/mutations.json`，建置後在本機跑，結果列在 PR 的核准頁。這 10 條是：只看寶箱與屍體的 `ContainerFace`、清單先後對調、E 蓋過 Tab、人數沒送來時不算出口、單人的那行字沒換、Solo World 不知道是從多人局過來的、`hold` 永遠放不下、答不出來時讓給下一種、地上物品的數量沒寫、外形沒放上去。`UseFocus` 不看目標由 `mc-talk-no-focus` 與 `pvp-stash-opens-anywhere` 守著，不另外加。

第 6 條測試沒有對應的突變：它守的是沒有丟包時，狀態與標記在同一個 frame 回來，那是 net 模組的行為。這一批不改 `engine/**`，不加。有丟包的情況見第 12 節。

第 2、3 條測試在改動前的程式上跑過 3 次，都通過（2026-12-28，`7735a0b33`，第 2 批併入 master `368eb32c8` 後的 head）。

## 10. 估計、停止條件、檔位

| 項目 | 草稿的估計 | 實際（新增＋刪除） |
|---|---|---|
| 程式 | 約 760 | 1,067（新增 581、刪除 486） |
| 測試 | 約 220 | 186 |
| 突變清單 | 約 230 | 190（只有改寫的；新寫的不進清單） |
| 合計（不含這份宣告） | 約 1,210 | 1,443 |

疊在 `claude/pvp-stage-player-actions` 上、併入 #674 之後，清單的 190 行不見了，這一批是 1,307 行（新增 790、刪除 517）。

程式比估計多，主要是搬到新檔的部分新增與刪除各算一次。不到 2,000 行，一個 PR。

遇到下列任一項就停下回報：

- 要改 `engine/**`、連線內容、存檔或 scene 格式。
- 任何一張現有 scene 的 digest 變了。
- 合計超過 1,650 行（原本 1,500；主會話 2026-12-28 依兩份審查的結果同意提高）。
- 既有測試要改判定。
- 必須刪掉既有的突變。
- 玩家看得到或操作得到的差別（第 5 節）。門恢復送的時候提示閃一下也算，要列給主會話，不當成沒有變化。

| 工作 | 模型／檔位 |
|---|---|
| 實作 | Opus／high |
| 設計審查 | Opus／high |
| 純淨 Code Review | Opus／high（照這條線開卡時的指定） |
| 改判定的檢證 | 預期不需要；有的話 Opus／high |

段位是上段，理由見 J4。建置、本機檢查與突變的時段，動工後向主會話要。

## 11. 要使用者決定的

設計上沒有。動工前的核准由主會話問。

## 12. 還沒確認的

2026-12-28 併入 master `aa91864fa`（#675 為止）、疊在 `claude/pvp-stage-player-actions`（`300d49c01`）上之後，在 Mac 確認的：

- 建置沒有警告，既有測試與新增的 6 條都通過。
- 三張 scene 改前（`5aac476e8`）改後的 digest 相同：`pvp_arena` 是 3496465177748062968，`kiriyu_extraction_250m` 是 14171862086333304277，`safehouse_team` 是 7994957450198752724。`pvp_arena` 的值和草稿時不同，是因為 #670 在那張地圖加了怪物，不是這一批造成的。

Linux 與 Windows 由 CI 確認。其餘的：

- 門從「Match 沒在送」變回「在送」：沒有丟包時，狀態和標記在同一個 frame 回來，由第 9 節第 6 條確認。**有丟包時和以前不同**：`NotReceiving` 收到就拿掉，`DoorState` 會 rollback，收到的值先放著（`engine/modules/net/src/Replication.cpp:1903`），等那個 tick 的值收齊才寫進 World。值那一包丟了，提示會晚幾個 frame 才出現；以前會先用畫面留著的上一次狀態。現在的 Match 不會停送場景裡的門（`PvpWorld.cpp` 的 `ShowPlayers`），所以遊戲中碰不到。主會話 2026-12-28 接受，登記在批次表〈觀察中〉，觸發是「Match 會依距離停送場景物件的那一批」。
- 焦點和快照在同一個 frame 取得，目標不會在中間消失。消失時兩種做法都是沒有字。
- 空的 component（`StashChest`、`DeployGate`、`ExtractPoint` 沒有外形後就沒有欄位）沒有問題。`Interactable` 已經是空的。

## 13. 和核准的草稿不同的寫法

玩家看到的、操作的、測試守的都不變。

- `ActionFace`、`FaceOf`、`DeployAction` 放在公開的 `include/`，不在 `src/client/`：單元測試不引入 `src/client/` 的私有 header。
- 換目標時不再另外清空焦點卡。`PromptFocus` 每個 frame 都照目前的回答寫，沒有回答就寫空，結果相同。
- 焦點卡要登記在門的畫面之後，處理按 E 要登記在開選單之後、背包之前（同一個 frame 的先後照登記順序），所以分成 `BuildFocusPrompt` 與 `BuildFocusUse` 兩個函式。
- `MerchantVisit` 搬到 `src/client/MerchantVisit.hpp`，「World 沒登記這個型別就當作沒有」的兩個讀法搬到 `src/client/WorldReads.hpp`，因為現在有兩個檔以上要用。
- 審查之後，「是出口」併進 `Opens`（原本是另一個 bool，寫得出「是出口又是容器」），`pickup` 改成 `HoldToPickUp`（原本看不出它管的是分辨點按與長按）。
- **2026-12-28 疊在 `claude/pvp-stage-player-actions` 上**：它在寶箱、屍體、地上物品的提示各問一次 `JudgeAction`，不許做就不提示、長按不畫圓環。這裡改由 `ContainerFace` 與 `GroundFace` 問（共用 `WorldReads.hpp` 的 `MayDo`），不許做時回一份沒有 `line` 的 `ActionFace`。行為由它的測試守著（`[pvp-act-no-prompt]`、`[pvp-act-no-hold]`），判定沒有改。

## 14. 審查提了、這一批不做的

- 玩家穿著存檔物品的關卡裡，Match 不處理翻找與撿起，提示照樣說能做。這一批沒有改，由 `v8-product-pvp-stage-item-rules` 第 2 個 PR 改成不提示；這一批疊在它上面，見第 13 節最後一點。
- 7 個回答的函式集中到一個檔。第 2.2 節定的是放在各種物件自己的檔。
- 盒子畫面的重複、`Setup` 的參數過多，是既有的，和這一批無關。
