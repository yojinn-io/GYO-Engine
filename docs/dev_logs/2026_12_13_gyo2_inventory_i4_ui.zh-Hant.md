# 2026-12-13 背包畫面：Tab 開頁、三欄、結果文字、翻找欄、tooltip、放到指定格（`v8-arch-gyo2-inventory-i4-ui`）

Owner：Object_FPS_PVP（GYO2 主會話開的 I4-ui 任務卡）。分支 `claude/gyo2-inventory-i4-ui-c8c61e`（開向 `gyo2`，draft PR #474）。模型／檔位：實作 Opus／high（實際 Opus 5.5）。宣告：[inventory-i4-ui-declaration.zh-Hant.md](../architecture/target/v2/inventory-i4-ui-declaration.zh-Hant.md)（修訂 12）。

## 為什麼

背包 I4 統合宣告第 3.2 節的 I4-ui 列（Client 的背包畫面），加研究 #471 Q4 A 的一層 hover tooltip。使用者在本卡定的：Q1＝A（拖放與「游標下的格」交給獨立的 picking Module）、Q2＝A（倉庫頁本批一起改成同一套拖放）、Q3＝B（背包開著時停掉所有遊戲輸入）、Q4＝A（原話「A，不送」：`Revealed` 不送到 Client，codec 一起刪）。動工：主會話 12-13 通知前置都合進 gyo2，「請照核准的宣告開始」。

## 經過

- merge `origin/gyo2`（`7d10420df`）後動工。
- 第一段（不依賴 picking）：步驟 1、2、4a、5、6a 一起做完再編譯（頁、binding、純函式互相引用）。commit `1fdbacbde`。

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

## 驗證（第一段）

- 本機 macOS x86_64，`test` preset：logic 133／133、world 325／325（1 skip）、client 224／224。
- 相關突變（D184：新加的、find 在改動範圍、殺它的案例改過）34／34 killed。順帶修的：
  - 五條既有突變的 find 跟著程式改（`ClosesOnDeparture` 加了 Inventory、`PlacedItem` 的寫法、焦點卡條件加了頁）。
  - `pvp-character-not-shown` 的 cases 是 `client:*`，被「案例改過」順帶選到；殺它的判定不在改過的案例，不在範圍，拿掉（整套 > 300 s 逾時）。
  - `pvp-i4u-stash-slot` 第一次 wrong_failure：`CheckRefused` 把 `const char*` 的說明直接串進 doctest 的 `_MESSAGE`，印成「1」；helper 先轉 `std::string`。既有突變只比對 tag，不受影響。
  - 新增 `pvp-i4u-stash-slot-drops-contents`（放到指定格時容器內的件留下），測試補「背包放進 backpack 格、內容跟著」。
- 協議 hash 的改前改後值：待核心 PvP 改前改後一起量（第 7 步）。
