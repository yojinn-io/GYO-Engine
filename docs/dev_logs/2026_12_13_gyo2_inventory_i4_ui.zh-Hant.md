<!-- batch: 2026_12_13_gyo2_inventory_i4_ui -->
# 2026-12-13 背包畫面：Tab 開頁、三欄、結果文字、翻找欄、tooltip、放到指定格（`v8-arch-gyo2-inventory-i4-ui`）

Owner：Object_FPS_PVP（GYO2 主會話開的 I4-ui 任務卡）。分支 `claude/gyo2-inventory-i4-ui-c8c61e`（開向 `gyo2`，draft PR #474）。模型／檔位：實作 Opus／high（實際 Opus 5.5）。宣告：[inventory-i4-ui-declaration.zh-Hant.md](../architecture/target/v2/inventory-i4-ui-declaration.zh-Hant.md)（修訂 12）。

## 為什麼

背包 I4 統合宣告第 3.2 節的 I4-ui 列（Client 的背包畫面），加研究 #471 Q4 A 的一層 hover tooltip。使用者在本卡定的：Q1＝A（拖放與「游標下的格」交給獨立的 picking Module）、Q2＝A（倉庫頁本批一起改成同一套拖放）、Q3＝B（背包開著時停掉所有遊戲輸入）、Q4＝A（原話「A，不送」：`Revealed` 不送到 Client，codec 一起刪）。動工：主會話 12-13 通知前置都合進 gyo2，「請照核准的宣告開始」。

## 經過

- merge `origin/gyo2`（`7d10420df`）後動工。
- 第一段（不依賴 picking）：步驟 1、2、4a、5、6a 一起做完再編譯（頁、binding、純函式互相引用）。commit `1fdbacbde`。
- 第二段（依賴 picking）：步驟 3（拖放、Shift 數量框、拖出去丟、拖著的框）、4b（tooltip 接上 hover）、6b（倉庫頁換成同一個元件）。
- 12-13 主會話轉使用者決定（HANDOFF `v8-arch-gyo2-1213-ui-runtime-color-a`）：tooltip 的小色塊選 A，等「gyo.ui 執行期顏色」卡合併後接上；本卡先不畫，宣告第 4.5 節那一列已註明。

## 做了什麼（第一段）

### 步驟 1 頁與輸入

- `GamePage::Inventory`；`ClosesOnDeparture` 加 Inventory（出發時和商人、倉庫頁一樣關掉）。
- Tab 不再屬於 controls：拿掉 `ControlsFrame::tab` 與 `Controls::Apply` 的那段（Tab 不動指標）。`ClientControls`（搬到 `client/ControlsState.hpp`）加 `tabPressed`。
- 新檔 `client/InventoryScreen.{hpp,cpp}`：`OpenInventory`（Playing、沒出發、自己活著、Tab → Inventory）、`EnterInventory`（放 canvas `inventory`）、Exit 收掉、`ShowInventory`（Tab／Esc／自己死了 → Playing；每幀照畫面更新 binding，值變了才寫）。關頁回 Playing，由既有的 `EnterPlaying` 要回指標。
- overlay 的共用部分（`OverlayDocument`、`PutOverlay`、`TakeOverlay`）從 `ClientWorld.cpp` 搬到 `client/Overlay.hpp`。

### 步驟 2 畫面

- `InventorySnapshot`（`include/object_fps_pvp/client/InventoryView.hpp`）隨 `WorldSnapshot` 從 Sim（或 Solo）World 交到 Frame World：自己的格、穿戴的容器（每個一區，樹多深就幾區）、翻找的 holder 與它底下的件、最近一筆結果、每件是否等結果（`ClientItemRequests::pending`）。Sim 端 `InventoryOf`，Frame 端存成 `ShownInventory`。
- `pvp_game.json` 升到 version 4（`visible`），加 canvas `inventory`：三個 `fixed_step_list`（`inv_own`、`inv_worn`、`inv_search`），列用 `visible: {item_field}` 疊出「標題／空格／有物／等結果」；另有 `inv_no_pack`、`inv_searching`、`inv_search_running`、`inv_search_percent`、`inv_result`。
- `ui/lines.json` 加 26 條：`refusal.item.*` 12 條（含 I4-search 的 `not_revealed`）、`item.left`、`slot.*` 13 條。`UiLines` 的 `slot.<名>` 是開放的一族（I6 加格只補 line）：名字只收 `[a-z0-9_]`、沒有佔位符、重複是錯；`LeftOutSlotLines` 對照角色與所有容器的格名，沒寫的在 Client 載入時記警告。
- 拒絕原因照 `ItemRefusal` 的順序對到 `refusal.item.*`（`RefusalLine`，`static_assert` 兩邊個數相同）。
- 背包開著時焦點卡不顯示（`ShowFocusCard` 的條件加「頁不是 Inventory」）。

### 步驟 4a tooltip 純函式

`present/InventoryTooltip.{hpp,cpp}`：`FollowHover`（同一格、移動不超過 5 px 才繼續計時）、`TooltipShows`（延遲，預設 0.5 s）、`PlaceTooltip`（右下 → 翻左／上 → 貼邊）、`TooltipOf`（`ItemLabel`、說明、`ItemLook` 的色塊）。

### 步驟 5 翻找欄與 Q4

- 右欄只在 `Searching.holder != 0` 時出現；進度 `SearchProgress`＝clamp((t − (next − per)) ÷ per, 0, 1)，`next == 0` 不顯示。t 用 `SearchClock`：有對時估計（Match）時 `remoteTick − rttTicks / 2`，沒有（Local）時 World 自己的 tick。
- Q4：刪掉 `net.Replicate<Revealed>`、`RevealedCodec`、`ShowPrivate<Revealed>`。權威端的 `Revealed` 照舊。

### 步驟 6a 放到指定格

`TakeOutTo`／`TakeOutToSave`（`client/Stash`）與 `CarriedPlacer::PlaceIn`：倉庫的件整個放進玩家選的格（holder 用 carried 清單的索引路徑表示），放不放得下用 `world::CheckPlace`（和 World 的搬移同一個檢查）。拒絕的新原因：`NoSuchSlot`、`WrongKind`、`TooDeep`、`SlotTaken`。

## 和宣告不同的地方

1. **headless 的頁面測試放在 `ClientTests.cpp`**（harness 在那裡），純函式測試放新的 `client/InventoryScreenTests.cpp`。宣告寫的是全部放新檔。
2. **Solo 的翻找欄用 `Revealed` 過濾**：宣告第 4.6 節寫「不讀 `Revealed`」，前提是 Client 只收得到翻出的件。Solo World 是權威、整棵樹都在，所以有 `Revealed` 的 World（Solo）照它過濾，Match Client 沒有 `Revealed`（Q4），照收到的件畫。
3. **`[pvp-pause-tab]` 改判定**（宣告第 6 節沒列）：`ClientTests` 的暫停案例最後一段原本是「Tab 交出指標 → 暫停」，改成「Tab 開背包、再按 Tab 關」。改判定的檢證：(1) 原本守的性質：遊戲中交出指標就暫停；(2) 緩的面：Tab 不再交出指標；(3) 緊的面：Tab 開背包、關了指標交回；(4) 交出指標就暫停的性質由同案例的 `[pvp-pause-focus]`（失焦）與 Esc 的案例繼續守；(5) 證據：這是 Q3／宣告第 4.1 節「Tab 不再放開游標」的直接後果。
4. **突變 `pvp-pause-tab-ignored` 退役**：它拿掉 `pauseAsked` 的「本來有指標、現在沒有」一項，由 `[pvp-pause-tab]` 殺。Tab 不再交出指標後沒有測試殺得了它。這一項現在只剩「Playing 時有 box 拿走指標」這種情形，是否還該存在，列為後續。
5. **突變 `i4q-revealed-item-first` 退役**：它守的是 wire 的排序（先 holder 後 item），codec 刪掉後這個性質不存在了。
6. **`ClientStatus::cardAction`**：為了在 headless 測試看到焦點卡是否顯示，`StatusOf` 多帶出焦點卡動作行的文字（和 `hudStatus` 同一種做法）。

## 做了什麼（第二段）

### 步驟 3 拖放

- 手勢來自 picking 的事件（`PickingMessage`）：`DragStarted` 在有件的格上開始一次拖（帶 Shift 就記成要拆），`Dropped` 記下放開處的列與清單，`DragEnded` 依 `DropOf` 決定請求。列與清單由 UI 實體沿 `ChildOf` 往上找（`UiNode::listItem` 與 `fixed_step_list` 的 binding）。
- `DropOf`（純函式）：放到另一格＝`Move`；Shift 拖、疊數 ≥ 2＝先開數量框，確定後 `Split`；放到所有清單外＝`Drop`；放回原格、標題列、列與列之間＝什麼都不做。能不能動照權威的回覆（拒絕的 line 顯示在結果文字）。
- 數量框：slider 0～1，`CountAt`／`FractionOf` 換到 1～（疊數 − 1），開框時一半。Esc 或「取消」只關框；確定把 op 送出。
- op 從 Frame World 經 `ClientExchange::AskItemOps` 交到 Sim（或 Solo）World 的 `ClientItemRequests::asked`，`SendItemRequests` 和 I4-move 的丟棄同一條路送出。不預測：等結果的件留在原格、標成等待。
- 拖著的件跟著指標（`inv_drag`，不可點選）；指標座標經 `CanvasPoint` 換到 design canvas。

### 步驟 4b tooltip 接上 hover

- `PointerWentOver`／`PointerWentOut` 追蹤指標下的列；`FollowHover` 用真實時間計時（暫停不停）。顯示時用 `TooltipOf` 組字（名字一行、說明下一行），`PlaceTooltip` 用 `inv_tip` 排版後的大小翻邊。
- 設定放新檔 `ui/inventory.json`（version 1：`delay_seconds`、`rearm_pixels`、`offset_pixels`，都不可為負）。檔案沒有或讀不進來時不顯示 tooltip，Client 記一行警告。

### 步驟 6b 倉庫頁

- 倉庫頁改用背包的 canvas `inventory`：左、中欄是存檔「身上」的樹（`CarriedPlacer` 的編號：先序 + 1），右欄是倉庫（一區，每件一列）。標題用 `inv_stash` 的 `select` 切換（「持ち物／自分／調べている物」↔「倉庫／身に着けている物／倉庫」），字仍在 UI 文件裡。canvas `stash`、▲▼、預ける／取り出す／戻る的 7 個 action 與 `carried`、`stash` 兩個 binding 刪掉。
- 放開時的意思由純函式 `StashDropOf` 決定：身上的件放到倉庫欄（列上或列之間）＝收起；倉庫的件放到身上的格＝放到指定格（`TakeOutTo`）；身上的件放到身上另一格＝存檔裡搬。其餘什麼都不做（安全屋沒有地面可丟）。
- 存檔操作加兩個：`PutAway` 照路徑收起（容器裡的件也能收）、`MoveCarried`（取出後用 `CarriedPlacer::PlaceIn` 放進去；holder 的索引照搬動前的清單，取出後同一層排在它後面的要減一；放進自己或自己裡面的件拒絕）。各有 `…InSave` 版本，寫一次存檔。
- 倉庫頁的程式從 `ClientWorld.cpp` 搬到 `InventoryScreen.cpp`，`ClientWorld.cpp` 只留「E 開倉庫」。存檔路徑與「這場拿走身上的件」由 `BuildInventoryScreen` 的參數 `StashSave` 帶進來。`LogSaveFailure` 搬到 `client/Save`（兩邊都用）。
- 拖放的 System 用模板 `DragOnPage<Shown>` 兩頁共用；放開的結果留在手勢裡，由各頁的 System 解讀（背包頁 `AskItemOps`、倉庫頁 `MoveInStash`）。

## 和宣告不同的地方（第二段）

7. **`pvp_game.json` 升到 version 5**：`pickable` 要 v5（拖著的框、tooltip 不能擋住下面的格）。
8. **數量框的 slider 用 0～1 再換算**：gyo.ui 的 slider 範圍寫死在文件裡，數量的上限每次不同，所以由 `CountAt`／`FractionOf` 換。
9. **`DropOf` 的細節**（宣告第 4.3 節沒寫到的）：放到標題列、列與列之間不動；只有放到所有清單外才丟。
10. **tooltip 的內容合成一個 text**（名字＋換行＋說明），沒有分兩個元素；字色與名字的分開等色塊一起做。
11. **色塊等「gyo.ui 執行期顏色」卡**（使用者決定 A，見「經過」）。
12. **測試的 Shift**：headless 的鍵盤事件要帶 modifiers 才像真的平台（SDL 在 Shift 本身的按下事件上也帶 Shift 位元）；`DragFromTo` 照這樣送。
13. **倉庫頁的操作**：
    - 關頁只有 Esc（原本的「戻る」按鈕跟著畫面拿掉；Tab 不關，和原本一樣）。
    - 倉庫 → 身上只有「放到指定格」，原本按鈕的「照撿取規則自動放」（`TakeOut`）不再從頁面觸發（存檔操作留著）。
    - 倉庫頁沒有數量框（存檔的搬動是整件）。
    - 拒絕的文字照原本的 `StashRefusalText`（用物品 id，例如「「nail_ammo」はその枠に入りません」），沒改成名字。
14. **倉庫頁測試改判定**（宣告第 6 節「▲▼ 的 action 拿掉，若有測 action id 的案例照五點寫」）：`ClientTests` 的倉庫頁案例從按鈕改成拖放。
    - (1) 原本守的性質：頁面讀存檔、每次搬動寫一次、拒絕不寫、讀不進來的存檔不寫、拿走身上的場地不動、多人時只改自己的存檔、搬動照檔案現況。
    - (2) 緩的面：▲▼ 選列（`[st-page-pick]`）沒有了；「取り出す」照規則自動放（填滿 pocket_1 再放 pocket_2）改成放到指定格；「戻る」按鈕沒有了。
    - (3) 緊的面：拖到指定格、身上的件在格之間搬、背包裡的件照路徑收起（新案例 `[st-page-carried-move]`），拖到清單外不動。
    - (4) 其餘性質由同名 tag 的案例繼續守（`[st-page-open]`、`[st-page-move]`、`[st-page-refused]`、`[st-page-close]`、`[st-page-unreadable]`、`[st-page-behind]`、`[st-page-carried-stage]`、`[st-page-multi]`）；自動放的規則由 `StashTests` 的 `TakeOut` 案例守。
    - (5) 證據：Q2 定案 A（HANDOFF `v8-arch-gyo2-1210-474-i4-ui-q2-a-stash-drag`）、宣告第 4.7 節。
15. **突變 `pvp-stash-pick-ignored` 退役**：它守 ▲▼ 選列，▲▼ 拿掉後性質不存在。

## 第 7 步 審查與修正

兩個審查都只讀程式、不建置：

- 設計審查：Opus／high，general-purpose，給宣告、dev_log 與 diff。
- 純淨 Code Review：Opus／high，`pure-code-reviewer`，只給 git 範圍 `42be5a1eb..HEAD`。主會話指定這一批用 Opus：遊戲層 UI 不用 Fable，和實作同一個模型。

### 照改的

- **設計審查 B1（blocker）：拖出去再放回原來的元素上，物品會被丟到地上。**
  - picking 不會對被拖的元素本身發 `Dropped`（`engine/modules/picking/src/StepPicking.cpp:57` 的 `IsDragPair`）。遊戲把「沒收到 `Dropped`」當成「不在任何清單上」。
  - 改成讀 `PointerReleased`：它發給放開那一刻游標下的元素，被拖的元素也包括在內。
  - 新測試 `[pvp-i4u-on-page]`。
- **設計審查 S1：在畫面裡、但不在清單上的地方放開（標題、欄與欄之間），也會被丟掉。**
  - 改成：放開在背包頁的任何元素上（`UiNode::root == kOverlay`）都什麼都不做，只有放到頁外才丟。
  - 宣告第 4.3 節寫「三欄以外」，偏離第 9 條寫的是「所有清單外」，現在改成「頁外」。
- **設計審查 S2：列號是拿這一幀的新樹去解，但畫面上排的是上一幀的列。**
  - 改成：每次寫 binding 時把各清單的列存進 `InventoryGesture::rows`，放開時用這份來解。
  - 這個情形要在同一幀換樹，headless 測試很難做出來，沒有測試。
- **設計審查 nit 1：拖曳中按 Esc，連頁面一起關掉。**
  - 原因：按 Esc 的那一幀，picking 會先送出 `DragEnded{cancelled}`。頁面讀 Esc 時拖曳已經不在，就照「沒在拖」把頁關了（debug 輸出確認過；engine 這邊為什麼取消，還沒查）。
  - 改成：關頁的判斷拆成 `CloseInventory`／`CloseStash` 兩個 System，排在 picking 事件之前，用這一幀開始時的狀態判斷。
  - 新測試 `[pvp-i4u-drag-esc]`。
- **設計審查 nit 2／純淨審查 N7：tooltip 顯示的是游標停下那一刻的件。** 改成每幀從 `rows` 取格裡現在的件。
- **設計審查 nit 3／純淨審查 S1：倉庫頁的文字。**
  - 結果文字裡的格名改用 `slot.*` 的標籤（例如「→ ポケット 3」）。
  - 格的拒絕（`NoSuchSlot`、`WrongKind`、`Cycle`、`TooDeep`、`SlotTaken`）改用 `refusal.item.*` 的行，和背包頁一樣。
  - 存檔自己的拒絕（`NoEntry`、`UnknownItem` 等）照舊寫死，列為後續。
- **純淨審查 S2：`StashSave` 和 `GameOrigin` 是同一組值。**
  - 把 `GameOrigin` 從 `ClientWorld.cpp` 搬到 `client/GameOrigin.hpp`，倉庫頁直接讀它；`StashSave`／`StashPlace` 拿掉。
- **純淨審查 S3：「角色本身」靠 id 超出範圍來表示。**
  - 改成明確判斷 `id == CarriedPlacer::kRoot`；其他超出範圍的 id 什麼都不做。
- **純淨審查 S5：放進自己裡面被壓成 `NoSuchSlot`。** `StashRefusalCode` 加 `Cycle`。
- **純淨審查 S6：`RefusalLine` 用算術對應。** 改成 switch。
- **設計審查 S3：翻找欄缺端到端測試。** 新增兩個案例：
  - Match：右欄只出現翻出的件（`[pvp-i4u-search-revealed]`）；自己的件拖到右欄的格，Match 把它放進正在搜的背包（`[pvp-i4u-search-move]`）；搜停了，右欄收起（`[pvp-i4u-search-column]`）。
  - Solo：右欄照 `Revealed` 過濾（`[pvp-i4u-solo-revealed]`）。
- **設計審查 S5 的後半：單機開背包不暫停，沒有測試守。** Solo 案例最後補 `[pvp-i4u-solo-not-paused]`。
- **純淨審查 S7：可見性靠「World 裡有沒有 `Revealed`」決定，Client 會不會在本地寫入它？**
  - 查過：連線時 `SearchItems` 只在 server 跑（`world/Search.cpp:171` 的 `FixedSystem(..., networked)` 加 `N::OnServer()`，`world/GameSystems.cpp:20`）。Client 的 Sim World 不會寫 `Revealed`，所以不改。

### 交主會話（屬於 Engine，已登記進批次表〈後續小事〉，gyo2 `337f0a491`）

- picking 的 `IsDragPair` 對被拖的元素本身不發 drop 事件，和 Bevy 不同（`bevy_picking/src/events.rs:951-961`、`:1127-1139`）。
- `CanvasPoint` 在遊戲裡重算視窗座標到 canvas 座標，應由 `world_ui` 提供（設計審查 S4、純淨審查 S8 的一部分）。
- 按 Esc 的那一幀 picking 會自己取消拖曳，原因未查。

### 列為後續（寫進合併前核准頁的待開卡清單）

- 純淨審查：
  - S4：第三欄的名字（`searched`、`inv_search`）在倉庫頁被拿來放倉庫。
  - S8：tooltip 計時、列的反查等通用的 UI 機制寫在遊戲層。
  - N1、N2：每幀或每份 snapshot 重算的成本。
  - N4：`swatch` 還沒用到，等色塊的卡。
  - N5：`Takeable` 用 variant，應改成 Result。
  - N6：`slotOf` 有兩段重複的迴圈。
  - N8：`slot.` 前綴的攔截會遮住以 `slot.` 開頭的其他行。
  - N9：存檔被外部改過時，路徑可能指到別的件。
  - N10：binding 名字散在兩處。
- 設計審查：
  - nit 5：`pauseAsked` 的 `before && !Captured()` 還該不該存在（同偏離第 4 條）。
  - nit 6：送出請求到標成「等結果」之間有 1～2 幀空檔。
- 倉庫頁存檔自己的拒絕文字（`NoEntry` 等）仍寫死。

### 改判定

- 倉庫頁的文字：測試期待值改成格的標籤與 `refusal.item.*`，判定照上面的修正跟著改。
  - 原本守的性質「結果文字說明搬去哪、為什麼不動」不變。
- `StashTests`「放進自己」的拒絕碼從 `NoSuchSlot` 改成 `Cycle`。這是本批新加、還沒合併的案例。
- `[pvp-i4u-drop]`：「放到清單外」改成「放到頁外」，放到標題改成什麼都不做（`[pvp-i4u-on-page]`）。依據是宣告第 4.3 節「三欄以外」。

## 驗證（第一段）

- 本機 macOS x86_64，`test` preset：logic 133／133、world 325／325（1 skip）、client 224／224。
- 相關突變（D184：新加的、find 在改動範圍、殺它的案例改過）34／34 killed。順帶修的：
  - 五條既有突變的 find 跟著程式改（`ClosesOnDeparture` 加了 Inventory、`PlacedItem` 的寫法、焦點卡條件加了頁）。
  - `pvp-character-not-shown` 的 cases 是 `client:*`，被「案例改過」順帶選到；殺它的判定不在改過的案例，不在範圍，拿掉（整套 > 300 s 逾時）。
  - `pvp-i4u-stash-slot` 第一次 wrong_failure：`CheckRefused` 把 `const char*` 的說明直接串進 doctest 的 `_MESSAGE`，印成「1」；helper 先轉 `std::string`。既有突變只比對 tag，不受影響。
  - 新增 `pvp-i4u-stash-slot-drops-contents`（放到指定格時容器內的件留下），測試補「背包放進 backpack 格、內容跟著」。
- 協議 hash 的改前改後值：見「驗證（審查修正後）」。

## 驗證（第二段）

- 本機 macOS x86_64，`test` preset：logic 134／134、world 325／325（1 skip）、client 232／232。
- 相關突變（D184：新加的、find 在改動範圍、殺它的案例改過）54／54 killed。
  - 新增 10 條：`pvp-i4u-move-slot-off`、`-split-whole`、`-drop-inside`、`-predict`、`-split-count-ignored`、`-stash-drop-away`、`-stash-move-index`、`-stash-move-into-itself`、`-stash-path-top`、`-stash-takeout-anywhere`。
  - find 跟著程式改的 6 條：`pvp-stash-put-keeps-carried`、`pvp-stash-list-stale`、`pvp-stash-takes-carried-edits`、`fc-stash-row-is-id`（後三條從 `ClientWorld.cpp` 搬到 `InventoryScreen.cpp`）、`pvp-i4u-no-return`、`pvp-i4u-death-stays`（數量框開著時 Esc 只關框，條件多了一個分支）。
  - `-stash-move-into-itself` 要一個「放進自己後，旁邊剛好有能收它的容器」的情形才殺得到，`StashTests` 補了「背包裡兩個小袋，把第一個放進自己」。
- 第一段的 L1（dispatch run 49121769465）：linux-x64、windows-x64、macos-arm64 都通過。
- 第二段的 L1、改前改後與審查見後面各節。

## 驗證（審查修正後，`71161cbc9`）

- 本機 macOS x86_64，`test` preset：logic 134／134、world 325／325（1 skip）、client 233／233。之後補的 Solo 案例單獨跑也通過。
- 相關突變 61／61 killed：第二段的 54 條，加上新加的 7 條（`pvp-i4u-released-on-self`、`-on-page-drops`、`-drag-esc-closes`、`-stash-cycle-said`、`-solo-shows-unrevealed`、`-search-holder`、`-solo-inventory-pauses`）。另有 3 條的 find 跟著程式改：`pvp-stash-takes-carried-edits`、`pvp-i4u-stash-path-top`、`pvp-i4u-stash-takeout-anywhere`。
- 核心 PvP 改前改後（base `42be5a1eb`、head `71161cbc9`）：
  - 協議 hash：`9b164f167dd51f9c` → `047ba0d6ec420899`。登記少了 match 和 client 各一行 `c Revealed v1`（Q4）。
  - 不同的 digest 只有 Client World 的：`net` 行的 c1／c2 共 453 行，`rest net cN` 共 906 行。Client 不再有 `Revealed`，digest 就跟著變。
  - Match 的 digest、`res`、`coverage`、`own`、`land`、`fall`、`lone`、`local`、`input` 都逐行相同。
  - 證據：主 checkout 的 `build/evidence/v8-arch-gyo2-inventory-i4-ui/ab/core_ab.md`。

## 驗證（L1 與完整突變，`06053ecf2`）

- L1 三平台：審查修正後的第一次（run 49724645080，`4ff0f3d57`）linux-x64 被警告門檻擋下，測試本身全部通過。
  - 原因：gcc-14 的 `-Wmissing-field-initializers`。`EnterInventory`、`EnterStash` 用 designated initializer 重設 `InventoryGesture`，跳過了中間的成員。
  - 第一次修正（`cea20e1fd`）只避開 `drag`，又被擋（run 49734927635）。gcc 對每個跳過的成員都報，門檻每行只列第一條。
  - 第二次修正（`06053ecf2`）改成預設建構後逐欄賦值 `rows`、`pointer`、`ops`。在 Linux 主機的 toolchain 映像上用 gcc-14.2 編譯最小重現，確認舊寫法報警告、新寫法不報（主 checkout `build/evidence/v8-arch-gyo2-inventory-i4-ui/l1-fix2-gcc-repro.cpp`）。
  - run 49745062582：linux-x64、windows-x64、macos-arm64 與 CI gate 都通過。
- 完整突變重跑（Linux 主機 `gyo-linux`，`container_run.py`，名稱 `i4u-06053ecf2`）：
  - 範圍 changed-files `337f0a491..06053ecf2`，504 條（object_fps_pvp 503、performance_overlay 1）。
  - seed 4 CPU／8 GiB，2 段各 2 CPU／4 GiB。工具鏈 g++-14.2、cmake 3.31.6。
  - 結果 VALID：killed 503、survived 0、wrong_failure 0、stale 0、no_case 1。
  - no_case 是 `pvp-focus-loss-kept`：第一段（`1fdbacbde`）把 `ControlsTests` 的「Tab takes and gives back the pointer…」改名成「Escape and losing the focus give the pointer back」，突變的 `cases`／`expect` 沒跟著改。當時的相關突變沒選到它，完整重跑才抓到。改指新案例名後在本機單跑：killed。
  - 證據：主 checkout `build/evidence/i4u-06053ecf2/`（summary、各段 log），啟動、等待、收集、清理的 log 在 `build/evidence/v8-arch-gyo2-inventory-i4-ui/mut-full-*.log`。容器與 volume 已清掉。

## 跟上 gyo2（`151e7ac3b`，merge `1c640ff95`）

- gyo2 合併了 #505（Kernel 追從）、#521（滑鼠靈敏度）、player-bundle（測試 helper 集中到 `PlayedMatch`）等，其中 #521 也改了 object_fps_pvp 的 Controls、ClientWorld、設定頁。
- 衝突與處理：
  - `mutations.json`：兩邊都在檔尾加了突變，兩邊都留。合併後 1148 條，沒有重複的 id，每條 `find` 都只對到一處。
  - `ControlsTests` 的靈敏度案例（#521）用 `frame.tab` 取指標；本線已把 Tab 從操作拿掉（宣告第 4.1 節），編譯失敗。改成和其他案例一樣用點擊取指標。
- 本機 macOS x86_64，`test` preset：logic 135／135、world 325／325（1 skip）、client 236／236。
- 相關突變 33／33 killed（清單在主 checkout `build/evidence/v8-arch-gyo2-inventory-i4-ui/mut-merge-ids.txt`）：
  - gyo2 新加的 `pvp-ms-*` 10 條。
  - `find` 落在合併帶進來的行上：`pvp-take-not-spent`。
  - 本線的突變中，殺它的案例所在檔案被 gyo2 改過的 22 條。
- 這次合併的 L1（run 49843009880）：linux-x64、windows-x64 通過；macos-arm64 沒分配到 runner（「not acquired by Runner」）被取消。重跑途中 #504 合進 gyo2，改在下一次合併後重派。

## 跟上 gyo2：#504 翻找認屍體（merge `db6b179f2`，接 gyo2 `6cc71af3b`）

- 主會話通知 #504 先合、由本卡解衝突（#504 宣告修訂 3 的先後：後合的一方解）。
- 衝突與處理：
  - `ClientWorld.cpp`：屍體的 snapshot 與套用改用 #504 的 `CorpsesOf`／`ApplyCorpses`（`CorpseView`），背包的 `InventoryOf`、`ShownInventory` 兩行留下。
  - `mutations.json`：兩邊在檔尾加的突變按 id 合，接上 `pvp-i4cs-*` 8 條；gyo2 改過的 5 條照 gyo2。合併後 1156 條，`find` 各只對到一處。
  - `UiLines` 的表自動合流：`UiLine::Searching`（#504）和本線的 `refusal.item.*`、`item.left`、`slot.*` 在 enum 與表裡順序一致。
- 翻找欄接上屍體（`f7d088611`）：宣告第 4.4 節、第 187 行（屍體的格清單照死者的角色資料，等 I4-death）；#504 宣告第 2、85 行（畫面上怎麼畫屬於 I4-ui，#504 提供 `CorpseSlots`）。
  - `InventoryOf`：搜的對象是屍體時用 `ItemTree::OfCorpse`（格清單經 `CorpseSlots`）；屍體不是 item，不畫欄頭。
  - Match 案例「a corpse searched shows its character's slots…」（`[pvp-i4u-search-corpse]`）：屍體的「ポケット 1」放釘子 ×25，翻出後背包的翻找欄有「メイン武器」「ポケット 1｜釘 ×25」「バックパック」。
  - 突變 `pvp-i4u-search-corpse-left-out`。第一次 wrong_failure：沒有欄時，失敗在等釘子出現的 `REQUIRE`，那裡沒帶標籤；補上標籤後 killed。
- 本機 macOS x86_64，`test` preset：logic 135／135、world 334／334（1 skip）、client 238／238。
- 相關突變 30／30 killed（第一次 29／30，上面的 wrong_failure 修正後單跑 killed）。選法：新加或 gyo2 改過的突變；`find` 落在合併改動行上的；殺它的案例被改動行碰到的。清單在主 checkout `build/evidence/v8-arch-gyo2-inventory-i4-ui/mut-merge504-ids.txt`。
- 突變的選法和主會話轉來的 12-17 新原則（只跑改動行上的、新加或改過的、殺它的案例被改過的三種，不再完整重跑）相同，所以不再排 Linux 主機。
- L1（run 49875859387，head `47063f40c`）：linux-x64、windows-x64、macos-arm64 與 CI gate 都通過。
- merge-tree：對 gyo2 `baf39ec2e` 沒有衝突；`6cc71af3b` 之後 gyo2 只多了文件，沒有再合併。

## 跟上 gyo2：#512 物品套用 executor 重構（merge `8e5be71cf`，接 gyo2 `9e303c809`）

- 主會話通知 #512 已合（`b40ebad0e`），由本卡 merge 解衝突。
- 文字上沒有衝突。建置時只有一處對不上：#512 B1 拿掉了 `CheckPlace` 的 rules 參數，本線新加的 `CarriedPlacer::PlaceIn` 照新簽名改（同一個 merge commit）。
- 原本排在 #512 之後要做的「`PlaceIn` 加 `refusal.item.taken_this_step`」不做了：#512 最後（B6）沒有留下 `TakenThisStep` 這個拒絕，改成 `MoveItems` 發 `TakenOffGround`、`SearchItems` 讀它停止搜索，`PlaceProblem` 沒有新值。
- 本機 macOS x86_64，`test` preset：logic 135／135、world 339／339（1 skip）、client 238／238。
- 相關突變 71／71 killed，照 12-17 的三種挑（以合併前 `e15e8533d` 為基準）：`find` 落在合併改動行上的 50 條、新加或改過的 52 條、殺它的案例被改到的 55 條（26 個案例），聯集 71 條。清單與 log 在主 checkout `build/evidence/v8-arch-gyo2-inventory-i4-ui/mut-merge512-ids.txt`、`mut-merge512.log`。
- L1（run 49921447057，head `49043f1dd`）：linux-x64、windows-x64、macos-arm64 與 CI gate 都通過。

## 合併前核准與跟上 gyo2：#524、#520（merge `ea13b23ac`，接 gyo2 `8e6946bed`）

- 使用者 2026-12-17 核准合併前核准頁第 3～5 節：「#474 背包 I4-ui 的合併前核准，OK全部核准」（主會話轉達；HANDOFF `v8-arch-gyo2-1217-approve-474`）。核准頁改成「無待使用者項」。色塊那一列主會話已登記進〈後續小事〉（gyo2 `25265bd11`）。
- 合進 #524（picking P5・P6）與 #520（開始 → 載入畫面）。文字上沒有衝突；改到的程式碼有 Engine 的 world_picking、world_ui、render，以及本層的 client（`RoomScreen`、`Screens`、`ClientWorld` 等）與 `ClientTests.cpp`。
- 發現並修正：上一次合 #512（`8e5be71cf`）後，本層有兩條突變的 `find` 對不到：
  - `pvp-stash-placer-drops-contents`：本線為了和 `PlaceIn` 區分而加長的 `find`，因 #512 改了 `Place` 的縮排而對不到。
  - `pvp-i4u-stash-slot`：`CheckPlace` 的參數照 #512 改了，突變沒跟著改。
  - 上一輪的挑選腳本遇到對不到的 `find` 會略過，所以兩條沒進那次的 71 條。兩條的 `find` 和 `replace` 已照現在的程式改（同一個 merge commit），挑選腳本也改成：任何一條的 `find` 不是剛好對到一處就報錯。
- 本機 macOS x86_64，`test` preset：logic 135／135、world 339／339（1 skip）、client 248／248。
- 相關突變 25／25 killed，照 12-17 的三種挑（以合併前 `91c747423` 為基準，只挑本層目錄 `games/object_fps_pvp/docs/mutations.json`）：改動行上的 16 條、新加或改過的 24 條（含上面修好的兩條）、殺它的案例被改到的 13 條（12 個案例），聯集 25 條。Engine 的 world_picking 等目錄屬於 Engine 層，由 #524 自己跑過，本卡不跑。清單與 log 在主 checkout `build/evidence/v8-arch-gyo2-inventory-i4-ui/mut-merge524-ids.txt`、`mut-merge524.log`。
- 上面那次的 L1（run 49954684925，head `2fe0b3da9`）：三平台與 CI gate 都通過。看結果時 gyo2 又合了 #522、#523，其中 #523 改到本層的 `ClientWorld.cpp`（本線也改過），所以再合一次。

## 跟上 gyo2：#522、#523（merge `47835298b`，接 gyo2 `64eb3e2a5`）

- #522（AB-items）與 #523（loader 的引用宣告）。文字上沒有衝突。本層被改到的只有 client 的 `ClientWorld.cpp`（`TrackReadiness` 的註解與依賴）、`DepartureView`，和背包無關。
- 本機 macOS x86_64，`test` preset：logic 135／135、world 339／339（1 skip）、client 248／248。
- 相關突變 0 條，不跑：以 `2fe0b3da9` 為基準，本層目錄的突變沒有落在改動行上的、沒有新加或改過的、`tests/object_fps_pvp` 沒有被改到。1192 條的 `find` 都各只對到一處。清單在主 checkout `build/evidence/v8-arch-gyo2-inventory-i4-ui/mut-merge523-ids.txt`（空）。
- L1（run 49966948597，head `6f2fc058d`）：linux-x64、windows-x64、macos-arm64 與 CI gate 都通過。
- 之後 gyo2 合了 #525（渲染 G 段，`ac1767ecd`）：只改 Engine 的 render／camera_render／mesh_render／timeline_render／world_render 與 sdl_gpu，沒有碰 object_fps_pvp，也沒有碰本線改過的檔案；merge-tree 乾淨，不再合併。
