<!-- batch: 2026_12_05_gyo2_merchant -->
# 2026-12-05 安全屋的商人（`v8-arch-gyo2-merchant`）

Owner：「任務卡」商人（主會話開）。分支 `claude/gyo2-merchant`（PR #411，開向 `gyo2`，draft）。作者 Opus 5.5／high。宣告：[merchant-declaration.zh-Hant.md](../architecture/target/v2/merchant-declaration.zh-Hant.md)（修訂 3）；實作和設計不同的地方記在宣告第 13 節。

## 前提

1. 使用者在主會話核准修訂 3（「#411 修訂 3 核准，#427 核准」，HANDOFF `v8-arch-gyo2-1204-approve-411-427`）：B3（全部放得進「身上」才給，商人不碰倉庫）、E1（固定的交流頁）、第 7.3 節的 5 條卡片判斷。
2. 實作等安全屋 S1（#441）合併進 gyo2（merge commit `3575639d1`）後開始；開始前 fetch、一般 merge 進本分支。

## 做了什麼

### 資料（`assets/object_fps_pvp/merchants/`）

- `merchants.json` 列 `outfitter/merchant.json`；商人 `outfitter`：名字「商人」、`greeting`（`outfitter.greeting`）、`no_room`（`outfitter.no_room`）、一個交易 `nailer_kit`「ネイラー一式（無料）」＝`nailer_v2` 12 發＋`nail_ammo` 60 兩盒。兩個檔登記進 `asset_catalog.json`（`text`）。
- 房間畫面（`pvp_room.json` 的 `room`、`solo_room`）拿掉商人的「準備中」面板（三個元素各兩處）。

### Client

- `client/Merchants.hpp`／`.cpp`：`ParseMerchant`、`LoadMerchants`（錯誤帶檔名與位置，例 `offers[0].items[1].item`）；交易的每件用 `world::ReadItemContent`（從 `ReadPickupPoint` 抽出、兩邊共用，訊息不變）。`GiveOffer`：照 `PlanPickup` 一件一件算（每件看得到前面已給的），全部放得進才回傳新的「身上」；有一件放不下就回 `refused`（第幾件、`NoSlot`／`NoRoom`／剩一部分）、什麼都不給。存檔裡不認得的件：格名認得的佔格、不併疊；格名不認得的不佔格；都原樣留著。
- 內容載入：`ClientContent` 與 `Loaded` 加 `merchants`；`client_main` 的載入讀商人資料，讀不了就整個載入失敗（和其他內容一樣）。
- 頁面（`Pages.hpp`）：`GamePage` 加 `Talk`、`Shop`。`pvp_game.json` 加 canvas `talk`（說話者、招呼、「取引する」「さようなら」）與 `shop`（標題、交易列表、結果行、▲▼、「受け取る」「戻る」）和 6 個動作、4 個 binding。
- `FixtureView`：`PromptMerchants`：焦點是商人時提示「[E] 話しかける」。
- `ClientWorld`：`OpenTalk`（Playing，按 E、焦點是商人）→ `Talk`；`TalkActions`；`ShopActions`：「受け取る」＝`ReadSave` → `GiveOffer` → 給了才 `WriteSave` 一次，放不下就顯示 `no_room.text`、不寫；讀不了的存檔不寫、顯示原因。「さようなら」與 Esc 回 `Playing` 並讓遊戲拿回指標（`resume`）。兩頁都不停 `Solo` World、不經 Match。

### 文件

- 統合宣告（`inventory-integration-declaration.zh-Hant.md`）修訂 14：S9、第 2.2 節商人那一列、第 4 節最後一列、第 6 節商人那一條，照商人宣告第 8.2 節。
- 遊戲流程宣告修訂 15：3.3 拿掉房間的商人面板、3.7 加 `Talk`／`Shop`。scene 格式：`merchant` 欄補「對到 `merchants/merchants.json` 的 `id`，對不到時交流頁寫原因」。
- 商人宣告第 13 節：實作時的記錄。

## 改判定

沒有既有測試改判定。既有的改動：

- ClientTests 的 `Setup`、`GatedLoad`、`NetworkClient` 多給 `merchants`（輸入資料；`NetworkClient` 的聚合初始化不補會出 `-Wmissing-field-initializers`）。
- 突變 `pu-point-content-unchecked` 的 `find` 跟著抽出的 `ReadItemContent` 改字面（意思不變）。

## 新的守衛

- `tests/object_fps_pvp/client/MerchantTests.cpp`：`[mc-load-shipped]`、`[mc-load-errors]`、`[mc-scene-merchants]`、`[mc-give-empty]`、`[mc-give-repeat]`、`[mc-give-merge]`、`[mc-give-slot-kind]`、`[mc-give-no-room]`、`[mc-give-unknown]`、`[mc-give-to-save]`（審查後）。
- ClientTests：`[mc-focus-prompt]`、`[mc-talk-solo]`、`[mc-shop-solo]`（單人安全屋）、`[mc-save-unreadable]`、`[mc-shop-unknown-merchant]`、`[mc-shop-offers]`、`[mc-shop-carried-stage]`（後兩個審查後）、`[mc-shop-multi]`（記憶體連線的 Match，標籤 `cpu`）。
- 突變 23 條（`mc-`，`games/object_fps_pvp/docs/mutations.json`；審查後加 3 條）。

## 審查

- 設計審查（Opus／high，給宣告、AGENTS 與 commit 範圍）：沒有 blocker；3 條 should（▲▼ 換選沒有測試、`[mc-shop-multi]` 比第 10.1 節弱、`[mc-load-errors]` 少幾種錯誤）與幾條 nit。
- 純淨 Code Review（Fable／high，只給範圍）：沒有 blocker；重點是收「身上」的場地與商人的兩組寫入者、`ShopActions` 一個 System 做太多、重複的讀檔與常數。
- 處理與沒採的，見宣告第 13 節第 8 點。收「身上」的場地不給，是卡片判斷、要使用者確認。

## 判定的結果

- 本機 macOS x86_64（Apple clang，preset `test`）：完整建置，本專案的程式 0 個警告（另有 4 個 `ld: warning: ignoring duplicate libraries`，是第三方 dxc 的連結，和本批無關）；`ctest -L 'cpu|shader'` 293／293（審查修正後再跑一次也是 293／293；之後只改了 `[mc-talk-solo]` 的倉庫箱一段，該案例單獨重跑通過）。gcc-14、MSVC 交給 L1。
- 相關突變（D184）：29／29 killed（審查修正後的範圍）。選法：`mc-` 23 條、`find` 改過的 `pu-point-content-unchecked`，加上 `find` 落在本批改動行（前後 3 行）內的既有 5 條（`pvp-pause-*` 4 條、`pvp-splash-not-filled`）。經過：
  - 第一次（20＋6 條）`mc-load-*` 6 條是 `wrong_failure`：測試有失敗，但 doctest 的 `CAPTURE` 把 `const char*` 的標籤印成 `1`，輸出裡沒有 `mc-load-errors`；標籤改成 `std::string` 後 killed（判定不變，只改標籤的印法）。
  - 審查後 `mc-talk-any-fixture` 第一次存活：倉庫箱只有 0.8 m 高，平視時不在焦點裡，「看著倉庫箱按 E」其實沒有看著它；測試先要求焦點是倉庫箱（往下看 0.7 rad）後 killed。
- L1 第一次（run 47496495289，head `99f88ab74`）：linux-x64、macos-arm64 成功；windows-x64 建置失敗：`ClientWorld.cpp : fatal error C1128: number of sections exceeded object file format limit: compile with /bigobj`（商人頁的 System 與模板讓這個檔超過 MSVC 的節數上限）。照 `PvpWorld.cpp` 已有的作法（`games/object_fps_pvp/CMakeLists.txt` 的 world 函式庫），Client 函式庫在 MSVC 加 `/bigobj`。把商人頁拆成自己的檔是另一條路（純淨 Code Review 也提過檔案過大），要把 overlay 的共用函式移出匿名 namespace，列在宣告第 13 節第 8 點的「沒採的」。
- L1 第二次（run 47500025519，head `9afe5240a`）：linux-x64、windows-x64、macos-arm64 三個都成功，CI gate 成功。
