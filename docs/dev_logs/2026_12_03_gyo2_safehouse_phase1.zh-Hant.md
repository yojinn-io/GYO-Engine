# 2026-12-03 安全屋第一期（`v8-product-expedition` 等）

Owner：任務卡（主會話開）。分支 `claude/gyo2-safehouse-phase1-e785a1`（開向 `gyo2`）。作者 Opus 5.5／high。宣告：[safehouse-phase1-declaration.zh-Hant.md](../architecture/target/v2/safehouse-phase1-declaration.zh-Hant.md)。

## 前提

1. 動工前核准：「#414 第一期核准」（HANDOFF `v8-arch-gyo2-approve-414-phase1`）。範圍照 #414（head `ce824fe24`）第 7.3 節：本卡 E1、T、S1、S4；S3 交原商人卡。
2. 開工時 `gyo2` 是 `05ec2ede5`（本分支的起點）。
3. 算力：Mac（Intel，`test` preset）；L1 三平台由 CI 跑。

## E1 遠征（`v8-product-expedition`）

### 做了什麼

- **格式**（`world/Expeditions.hpp/.cpp`）：`expeditions/expeditions.json` 列檔；每個遠征 `{version 1, id, name, legs:[{arena, mode}], after_last: first|leave}`，`mode` 是模式 id 或 `room`。`ParseExpeditionList`、`ParseExpedition`（純讀）、`ResolveExpedition`（對已安裝的 arena 與模式：arena 要已安裝；模式要已安裝或 `room`；固定模式要 `Plays` 那張 arena）。
- **內容**：`GameContent` 加 `expeditions`、`FindExpedition`、`FirstLeg(expedition, roomMode)`、`Offers(roomMode, expedition)`；`LoadGameContent` 在模式之後讀遠征（兩個同 id、讀不了、解不了都失敗，錯誤寫出檔名），最後檢查每個模式至少有一個遠征可選。
- **資料**：六張 arena 各一個一段的遠征（id、名字與 arena 相同，順序照 `maps/arenas.json`；卡片自判 E1-J1），`asset_catalog.json` 加七條。
- **Client**：`MapChoice{id, name, arena, mode}`；`ModeChoice::maps` 改成遠征（`Offers` 的那些，附第一段）；大廳、房間、單人房顯示遠征的名字（`MapText`）；建房送遠征 id；房間開始與單人開始照第一段給 `ScreenChange{map＝arena, mode, expedition}`（`GameOf`）；`GameOrigin` 帶遠征，單人房回來時照遠征選回。
- **Match**：`--expedition ID` 取代 `--arena`（E1-J3），`--mode` 是房間的模式；玩 `FirstLeg`；不能玩時退出碼 2。啟動的 log 寫 arena、模式與遠征。
- **服務**：rooms 的地圖清單讀 `expeditions/expeditions.json`；matches 帶 `--expedition`。外部協議形狀不變（`map` 欄的值是遠征 id）。
- **重複的程式收斂**：「純檔名」的檢查原本在 `Arena.cpp` 與 `Modes.cpp` 各一份，遠征會是第三份，收成 `data::PlainFileName`。
- **文件**：遊戲流程宣告修訂 10（3.3／3.4）、Gateway 交接說明的 `map` 欄與 `--content`。

### 和宣告不同的地方（實作時的判斷）

- 加了 E1-b′：以前 arena 清單空＝全部，地圖清單不會空；換成遠征後可能空。先寫成「每個模式都要有遠征」，審查 S2 指出這會讓只給段用的模式做不出來，改成「至少一個模式有遠征可選」＋Client 略過沒有遠征的模式。

- 突變 `pvp-exp-match-arena-first` 第一次存活：command 型突變沒寫 `target`，runner 沒有重建 Match。補 `target: gyo_object_fps_pvp-match`（照既有 `pvp-gw-match-bad-key`）後殺掉。`pvp-exp-arena-unchecked`、`-mode-unchecked` 第一次的替換對 `const` 迭代器賦值、編不過，改寫替換後殺掉。

### 驗證（Mac Intel，`test` preset）

- 建置：`gyo_object_fps_pvp_world_tests`、`_client_tests`、`_logic_tests`、`_core_script`、Match、Client、services，編譯警告 0（連結器只有第三方 dxc 的重複函式庫提示）。
- CTest `-R object_fps_pvp -LE network`：14/14 通過（world、logic、client 四份、core script、main、main_connect、match_mode_unknown、retired_names、Go vet／test）。
- network 標籤（只在本機）：`object_fps_pvp.match_process`、`object_fps_pvp.gateway_client` 2/2 通過（含新的 `TestTheRealMatchPlaysTheExpeditionsFirstLeg`、`TestTheRealMatchRefusesAnExpeditionItCannotPlay`）。
- 新案例：world `world: expeditions*` 6 案 126 個斷言、client `client: expeditions*` 2 案 159 個斷言，全過。
- **行為不變**：既有的大廳、房間、單人房測試（`[pvp-solo-map]`、`[pvp-gw-map]`、`[pvp-room-map]` 等以 `arenas[i].id` 寫的判定）沒有改，照過。
- 突變（D184，只跑相關的）：新的 `pvp-exp-*` 20 個＋find 在改動範圍的既有 11 個（其中 8 個的 find 跟著改寫更新），**31/31 killed**。

### 純粹 Code Review 之後

- Fable／high，blocker 0、should 7、nit 6；處理表在宣告第 1.6 節。採用 S1、S2、S4、S7、N2、N4 與 N6 的測試名；S3、S5、S6 不採用（理由在表裡）。
- 修正後：CTest `-R object_fps_pvp`（含 network）18/18；`world: expeditions*` 6 案、`client: expeditions*` 3 案全過。
- 突變重跑：`pvp-exp-*` 21 個＋既有 12 個（多了 `pvp-arena-not-again`：它的 find 隨 `ScreenChange::arena` 改名而變）**33/33 killed**。`pvp-exp-mode-skipped` 變異後是單人房／大廳索引空清單而崩潰（SIGSEGV），expect 也收「test case CRASHED」。
- L1：`d321de24d`（workflow_dispatch，run 46932316427）`L1 / linux-x64`、`windows-x64`、`macos-arm64` 三個 job 都是 success（審查修正前 `d3c28b408` 那一次已取消、不算）。
