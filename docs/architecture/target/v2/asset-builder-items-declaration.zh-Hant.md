<!-- batch: old-architecture-target-v2 -->
# 子宣告：AB-items（`v8-arch-gyo2-asset-builder`）

總宣告：[asset-builder-declaration.zh-Hant.md](asset-builder-declaration.zh-Hant.md) 第 4.4、4.8、4.11 節（使用者 12-12 核准）。這份只寫 AssetBuilder 讀物品編輯器的中間文件 `gyo.item_db`，產生遊戲的 `items/items.json` 與每個物品的 `item.json`，以及中間文件拿掉的紀錄怎麼從遊戲資料與 catalog 拿掉。

## 0. 現況

| 日期 | 狀態 |
| --- | --- |
| 2026-12-16 | 交主會話核對（`eabb9d08a`）。#502（物品編輯器，gyo2 `5c8065478`）與 #515（AB-bake，`f65644b00`）已合併，前置到齊（主會話轉，HANDOFF `v8-arch-gyo2-1216-merge-503-502-515`）。**上段**：清單 `gyo.asset_build` 加 `{id}` 樣板、一份新的資料格式（產生紀錄，Q-IT-1 待使用者定）、刪除 catalog 項目。第 5.4 節（讀 `weapon` 用哪個 Engine 函式）主會話判 `ResolveReferencePath`。對照遊戲原始碼時發現 #502 的檢查表漏了兩條（第 5.3 節「補」：至少一筆、line id 長度）。動工等核准 |
| 2026-12-16 | **Q-IT-1＝A＋動工前核准**（使用者「照建議，都核准」，主會話轉，HANDOFF `v8-arch-gyo2-1216-approve-521-522`）：AssetBuilder 另寫 `asset_build.outputs.json` 記上次產生的檔。範圍＝這份子宣告（`7f2dbcae7`；上段三項：清單加 `{id}` 樣板不升版、產生紀錄格式、刪 catalog 項目）；估 17.5～23 h，超過 30 h 停；Opus／high。S1 開始 |
| 2026-12-16 | S1～S5 實作完（`6438da8b7` 起）：本機 AssetBuilder 三個 ctest 過、對齊測試 4／4。和這份宣告不同的四處記在 dev_log「AB-items」節（`color` 的 float 檢查不做、`CheckReport.recordOutdated`、拿掉保留的檔回 `ReplacesKeptFile`、AB-DI3 文字）。待：darwin 突變、本機全量、設計審查、純淨 Code Review、L1、Linux 突變 |
| 2026-12-16 | 設計審查（blocker 0、should 4、nit 7）與純淨 Code Review（must 0、should 10、nit 12）處理完，逐條記在 dev_log「AB-items：兩份審查的處理」。行為的變化：只改樣板時舊項目先拿掉再登記（同 id 回原 catalog）；轉換讀到的檔是輸出時拒絕（N11，卡片判）；紀錄照 `source` 排序、寫完讀回。DI 的兩條草案（AB-DI6 補充、AB-DI7）交合併前核准 |
| 2026-12-16 | 第二輪純淨 Code Review（must 0）與檢證者（必改 1）處理完：路徑改了的項目改成就地更新（保留位置、catalog、格式、設定與其他欄位），不再先拿掉再登記；`--source` 時 id 搬到範圍外的 build 會拒絕（`InvalidManifest`，要跑全量 `build`）。darwin 突變 95/95 killed；本機全量 334/334、0 警告；L1 run 49792305159 三平台全過（`a0ea71fc8`）。待：Linux 突變（等主會話排時段） |
| 2026-12-17 | Linux 突變（catalogs，95 條，`049e8fddc`）VALID：86 killed、存活 1（`tools-ab-record-spelling-first`，Linux 上的等價突變，補標只在 darwin），8 條只在 macOS。S6 完，交合併前核准（第 10 節，M-IT-1～4 待使用者定） |
| 2026-12-17 | **合併前核准：M-IT-1～4 都選 A**（使用者 2026-12-17「#522 照建議，四項都選 A」，主會話轉，HANDOFF `v8-arch-gyo2-1217-522-mit-a`）。第 10 節無待使用者項；架構頁的 DI 草案定稿 |

## 1. 先用例子講

作者在物品編輯器把 `nail_ammo` 的 `stack` 從 60 改成 90，又刪掉 `rifle_ammo`，存檔。編輯器只寫 `assets/object_fps_pvp/items/items.item_db.json`，不碰遊戲的 `item.json`，也不碰 catalog。作者接著跑：

```sh
gyo_asset_builder build --content assets/object_fps_pvp --source items/items.item_db.json
```

AssetBuilder 讀中間文件，照遊戲的規則逐筆檢查（彈藥要有 `stack`、`stack` 在 1～2³²−1、每個槽種類有地方放……），全部過了才寫：

- `items/items.json`：清單少了 `rifle_ammo/item.json`。
- `items/nail_ammo/item.json`：`"stack": 90`。其他三筆和上次相同，不重寫。
- `items/rifle_ammo/item.json`：**刪掉**，catalog 的 `object_fps_pvp.item.rifle_ammo` 一起拿掉。AssetBuilder 知道這個檔是它上次產生的，因為上次寫了產生紀錄（第 5.6 節）；不是從 id 的樣子猜的。

若作者把彈藥的 `stack` 刪掉，`build` 什麼都不寫，回報 `items[1] (nail_ammo): ammo without stack`。

## 2. 依據

| # | 依據 | 誰定的 | 掛在它上面的 |
| --- | --- | --- | --- |
| P1 | 物品編輯器輸出自己的中間文件，轉成遊戲資料、id 化、catalog 登記是 AssetBuilder 的事 | 使用者 12-12（`-1212-502-item-editor-intermediate-doc`、`-1212-t3-tools-no-catalog-d1`） | 全部 |
| P2 | 中間格式 `gyo.item_db` 的 owner 是物品編輯器；AssetBuilder 是讀者。對應表由 #502 持有，AssetBuilder 開卡時抄過來（#502 F-8） | #502 第 16.1 節 P11、F-8 | 第 5.1～5.3 節 |
| P3 | 產物進 repo，AssetBuilder 不在建置裡；遊戲規則的檢查在 AssetBuilder，用對齊測試守 | 使用者 12-12 Q-AB-1＝A | 第 5.3、5.8 節 |
| P4 | 中間文件拿掉的紀錄：只刪清單記錄為「這一筆產生的」，不靠 id 樣板猜（Godot `dest_files` 的做法）；記錄放在清單裡還是別處，子宣告定 | 總宣告第 4.8 節（使用者 12-12 核准） | 第 5.6 節、Q-IT-1 |
| P5 | 一對多且數量跟著內容變的，清單的 `outputs` 用 `{id}` 樣板，細節由 AB-items 定 | 總宣告第 4.4 節 | 第 5.5 節 |
| P6 | 中間文件放 `assets/<遊戲>/`，物品的在 `items/` 底下、和 `items.json` 並排；實際把出貨資料換成中間文件是 AB-adopt | 使用者 12-12 Q-AB-2＝A（#502 F-9 已定） | 第 5.9 節 |
| P7 | AssetBuilder 的對齊測試只在選了遊戲時建、連 `object_fps_pvp_logic`、不登記 CCR | 12-12 已定（#502 F-6′，`-1212-approve-508-ab-core-start`） | 第 5.8 節 |
| P8 | 引用壞掉時編輯器照開、保留原文、照原文寫回；引用合不合法交 AssetBuilder 判 | #502 修訂 4、5（主會話 12-13 放行），研究卡第 6.1 節 | 第 5.4 節 |

## 3. 現況（照程式查）

- `Build.cpp:164-230` 的 `MakePlan`：每個轉換器的輸出角色是固定的（`Converter::outputs`），一個角色一個 `{id, path}`；清單的 id 要合 asset 的 id 規則（`Manifest.cpp`），所以 `{` 寫不進去。
- `Registration.cpp` 只會加或更新項目，沒有拿掉（總宣告第 4.6 節：「拿掉項目 AB-items 刪物品時才需要，那時加」）。
- 刪檔：`OS::Files::RemoveFile`（`Files.hpp:129`）有；刪資料夾沒有。
- 遊戲讀物品：`PvpWorld.cpp:1872-1925` 的 `LoadItems`：`items/items.json` 經 `ParseItemList`（`ItemDefinition.cpp:48-68`，至少一筆（`:62`）、路徑不重複、每條路徑過 `data::ContentPath`：不能有 `.`、`..`、`\`、`:`）→ 每個檔 `ParseItem`（`:70-117`）→ id 不重複 → `weapon` 要等於 `weapons/weapons.json` 列的某條路徑 → `LineWithTwoTexts` → 每個槽種類要在角色的 `equipment_slots` 或某個物品的 `container` 裡。客戶端另外用 `ParseItemLook`（`:119-136`，`ClientWorld.cpp:4281-4284`）。
- 遊戲把 `items/`、`weapons/` 兩個資料夾與 `characters/player/character.json` 寫死（`PvpWorld.cpp:1876`、`:1850`；`CharacterRig.cpp:347-351`）。
- #502 的 fixture：`tests/item_editor/fixtures/shipped/items/items.item_db.json`（出貨 5 筆改寫，`de5add956`）；`weapons/` 只放了 `nailer_v2/weapon.json`，故意缺 `patchwood_ak`。
- #502 第 16.4 節表上的遊戲行號是 12-12 的；這份照 `origin/gyo2` `697ab943e` 重查（第 5.3 節）。

## 4. 別家怎麼做（產生數量會變的輸出、記住產生了什麼）

| 誰 | 一個來源產生幾個檔 | 記在哪 | 來源或其中一項沒了 | 出處 |
| --- | --- | --- | --- | --- |
| Godot | 匯入器回傳主檔＋`gen_files`（額外產生的） | 來源旁的 `.import`，由編輯器寫：`[deps] files=`、`dest_files=`，作者不手改；進版本控制 | 來源刪了，`.import` 一起刪（`_delete_internal_files`） | `editor/file_system/editor_file_system.cpp:2996-3019`、`:1632-1639` |
| Unity | `AssetImportContext.AddObjectToAsset`：一個來源多個子物件，以識別字區分 | `Library/`（本機快取，不進版本控制）；`.meta` 只記來源的 GUID 與設定 | 重新匯入時沒再加的子物件就消失 | 〔知〕Unity Manual「Scripted Importers」 |
| Unreal DataTable | 一個資產多列，列名是鍵 | 資產本身 | 匯入時整表換掉 | 〔知〕 |
| Cargo | — | `Cargo.lock`：工具寫、進版本控制、作者不手改 | — | 〔知〕 |
| Bevy（設計審查 N7 補，12-16） | processor 一個來源一個處理後的檔，子資產以 label 放在同一個檔裡 | 每個資產一份 `.meta` 的 `processed_info`（含依賴的 hash） | 來源刪了，刪產物與 meta，並清掉空的上層資料夾；中途中斷靠交易紀錄復原 | `bevy/crates/bevy_asset/src/meta.rs:94-101`、`processor/mod.rs:676-693`、`:974-1000`、`:1255` 起、`processor/log.rs`（設計審查核對） |

本卡的情況：產物進 repo（P3），所以「產生了什麼」也要進 repo，換台機器、換個人跑 `build` 都要知道。Unity 的 `Library/` 不進版本控制，不合用；Godot 的 `.import`（工具寫、進版本控制、和作者寫的東西分開）最接近。

和 Bevy、Godot 的取捨（設計審查 N7，實作後補）：
- **不做交易紀錄**：改成「紀錄最後寫、重跑會補齊」。轉換是決定性的，所以重跑一定得到同樣的結果；比 Bevy 簡單。
- **不刪空資料夾**：git 不追蹤空資料夾，Engine 也沒有刪資料夾的函式。
- **比 Godot 多一步**：Godot 重新匯入時不刪這次少產生的 `gen_files`（`_reimport_file`，`editor_file_system.cpp` 2806-3020 沒有刪檔），只在來源刪掉時照 `.import` 刪（`:1631-1643`）。這裡每筆一份的輸出變少時也刪，因為產物進 repo，留著會被遊戲讀到。不是照 Godot 抄的。
- **依賴只擋不排**：Bevy 用依賴的 hash 決定重做（`processor/mod.rs:1133-1138`）。這裡只擋「轉換讀到的檔是某筆的輸出」（dev_log N11，卡片判），不做排序或依賴圖。

## 5. 設計

### 5.1 中間文件 `gyo.item_db` v1（抄自 #502 第 16.2 節；owner＝物品編輯器）

格式、欄位表、IR-1～IR-3 照 #502 第 16.2 節（`origin/gyo2` `697ab943e`）。下表是 AssetBuilder 讀的部分；`weapon` 一列已照修訂 3～5 改寫。

| 欄位 | 中間文件的規則 | AssetBuilder 讀時 |
| --- | --- | --- |
| `schema`、`version` | `"gyo.item_db"`、1；別的拒絕 | 同樣查（`InvalidDocument`） |
| `items[]` | 陣列，可空；順序＝作者排的 | 可空的文件讀得進，但輸出至少要一筆（第 5.3 節） |
| `items[].id` | 非空字串、文件內不重複 | 同樣查 |
| `items[].name` | 字串，必填 | — |
| `items[].description` | 可省略；字串 | — |
| `items[].slots` | 字串陣列，可空 | — |
| `items[].weapon` | 可省略；相對於文件的引用。編輯器不判合不合法，壞的照原文寫回（修訂 5，IE-11） | 第 5.4 節 |
| `items[].stack` | 可省略；非負整數 | — |
| `items[].caliber` | 可省略；字串 | — |
| `items[].container` | 可省略；陣列，每格只有 `name`、`kind` 兩個字串 | — |
| `items[].ground_size` | 三個數，必填 | — |
| `items[].color` | 可省略；三個數，各在 [0, 1] | 照 float 再查一次 |
| 不認得的欄位 | 拒絕 | 同樣拒絕 |

### 5.2 對應（抄自 #502 第 16.3 節，補兩處路徑的算法）

1. 讀中間文件，照第 5.3 節檢查；有一項不過就不輸出，說出哪筆紀錄、哪個欄位、為什麼。
2. 清單 `list` 角色的檔（`items/items.json`）＝ `{ "version": 1, "items": [<每筆 item 輸出相對於 list 所在資料夾的路徑>, …] }`，順序照 `items[]`。**補**：#502 寫死成 `<id>/item.json`；這裡從清單的兩個輸出路徑算（`items/{id}/item.json` 相對於 `items/` 就是 `<id>/item.json`）。算出的路徑要過遊戲的 `data::ContentPath`（不能有 `..`），所以 item 輸出必須在 list 所在資料夾底下，否則 `InvalidManifest`。
3. 每筆紀錄寫 `item` 角色的檔：`version` 4、`id`、`name: {line: "item.<id>.name", text}`、`description`（有才寫，line 同形）、`slots`、`weapon`、`stack`、`ammo: {caliber}`、`container`、`ground: {size}`、`look: {color}`（有 `color` 才寫 `look`）。成員照遊戲 `OnlyMembers` 的順序（`ItemDefinition.cpp:26`）。
4. **`weapon` 的換法（補）**：#502 寫「換成相對於 `weapons/` 的路徑」。這裡從清單的參數 `weapons`（`weapons/weapons.json` 的內容路徑）算：引用解析成內容路徑（第 5.4 節）→ 相對於 `weapons.json` 所在資料夾的路徑（例 `nailer_v2/weapon.json`）。不在那個資料夾底下 → `GameRule`（遊戲的 `ContentPath` 讀不了，而且一定不在列表裡）。
5. 中間文件拿掉的紀錄：那個 `item.json` 刪掉、catalog 項目拿掉（第 5.6 節）。
6. 數字照中間文件裡的原文寫（`Json::Writer::WriteValue`，和 AB-core 同一條，總宣告第 4.7 節）。
7. 排版：`Json::Writer` 的 `Layout`（照 AB-core 輸出的寫法）。出貨的 5 個 `item.json` 是手排的、不規則，AssetBuilder 不去重現；**判定以遊戲讀出的值為準**，不以位元組為準。AB-adopt 第一次產生時，出貨檔的排版會整份換掉，那時照實記。

### 5.3 檢查（抄自 #502 第 16.4 節的 AssetBuilder 欄；行號照 `697ab943e` 重查，補一列）

| 檢查 | 碼 | 遊戲的出處 |
| --- | --- | --- |
| `schema`、`version`、型別、不認得的欄位（左欄同樣查） | `InvalidDocument` | — |
| `id` 非空、文件內不重複 | `InvalidDocument` | `PvpWorld.cpp:1894` |
| `id` 1～64 位元組 | `GameRule` | `ItemDefinition.cpp:28` |
| 展開後的 id、路徑要合 asset 的 id 規則與內容路徑規則（第 5.5 節） | `InvalidManifest`（帶紀錄） | — |
| 名稱 1～128、說明 1～1024、槽與口徑 1～32 位元組；`slots` 至少一個 | `GameRule` | `ItemDefinition.cpp:77-86`、`:96`（上限常數在 `ItemDefinition.hpp:88-93`） |
| **補：產生的 line id（`item.<id>.name`、`item.<id>.description`）1～64 位元組**。#502 的表漏了：id 可到 64 位元組，但 `item.` 加 `.description` 佔 17 位元組，id 超過 47 位元組時遊戲拒那個 line | `GameRule` | `ItemDefinition.cpp:43`（`kMaxLineBytes`，`ItemDefinition.hpp:91`） |
| `stack` 1～2³²−1 | `GameRule` | `ItemDefinition.cpp:90` |
| 彈藥要有 `stack`；武器、容器不能有 `stack`；`container` 至少一格 | `GameRule` | `ItemDefinition.cpp:99-104` |
| 容器的格名不重複、格名與種類 1～32 位元組 | `GameRule` | `EquipmentSlotsJson.cpp:22`、`:26`（`ItemDefinition.cpp:102` 呼叫） |
| `ground_size` 三個正數（照 float 判） | `GameRule` | `ItemDefinition.cpp:108-110` |
| `color` 三個、各在 [0, 1]（照 float 判） | `GameRule` | `ItemDefinition.cpp:129-131` |
| `weapon` 解析得了、檔在（第 5.4 節） | `InvalidReference` | — |
| `weapon` 列在 `weapons.json` 裡 | `GameRule` | `PvpWorld.cpp:1896-1899` |
| 每個槽種類有地方放：角色的 `equipment_slots` 或某個物品的 `container` | `GameRule` | `PvpWorld.cpp:1907-1916` |
| **補：至少一筆物品**（`items[]` 空的文件，編輯器收；遊戲的列表拒） | `GameRule` | `ItemDefinition.cpp:62` |

- `LineWithTwoTexts`（`PvpWorld.cpp:1903`）不另查：line id 由 AssetBuilder 照不重複的 id 產生，不會撞（#502 IR-3）。
- 讀遊戲的兩個檔（清單的參數）：`weapons`（`weapons/weapons.json`：`{version: 1, weapons: [路徑…]}`）、`character`（`characters/player/character.json` 的 `equipment_slots`，只讀這個成員）。這是 AssetBuilder 持有的遊戲知識（P3），用對齊測試守（第 5.8 節）。參數寫成別的檔時照錯的檔查，同 AB-core 的 `sound_settings`（不在 AssetBuilder 寫死遊戲的路徑）。

### 5.4 `weapon` 的解析與壞引用（**已定：`ResolveReferencePath`**，主會話 12-16 判）

**照 AB-core 用 `ConvertInput::Path`，也就是 asset 的 `ResolveReferencePath`，以中間文件的內容路徑為 parent。**

主會話開卡時轉的寫「讀 `weapon` 用 Engine IO 的 `ResolveNativeReference`」；#502 第 18.4 節寫的是「AssetBuilder 照舊用 `ResolveReferencePath` 解析」。**主會話 12-16 更正**：那是把 #502 修訂 4、5 裡物品編輯器自己讀 `weapon` 的寫法（`tools/item_editor/src/ItemDatabase.cpp:69`）錯轉成 AssetBuilder 的；AssetBuilder 只在內容根裡運作，要拒走出內容根的引用，和 AB-core（`Converter.cpp:39`）、遊戲的 loader（`LoadContext.cpp:19`）一致。兩個函式的差別：

| | `Asset::ResolveReferencePath(parent, ref)` | `IO::FS::ResolveNativeReference(document, ref)` |
| --- | --- | --- |
| 輸入輸出 | 內容路徑 → 內容路徑 | 宿主路徑 → 宿主路徑 |
| 絕對路徑、`\` | 拒（空） | 拒（`InvalidPath`），磁碟代號也拒 |
| `..` 超過 | **內容根**就拒 | 檔案系統的根才拒（`PathEscapesRoot`）；「是不是內容」明寫不判 |
| 誰在用 | 遊戲的 loader（`LoadContext::ReferencePath`）、AB-core 的 `model`、`sound`、`preview_mesh` | 物品編輯器、model_viewer（宿主路徑上的文件） |

AssetBuilder 只在內容根裡運作（總宣告修訂 3：路徑只照 `ContentPath`），要拒的正是「走出內容根」的引用，這只有 `ResolveReferencePath` 判得了。兩者對編輯器寫得出的正常引用（文件與武器檔在同一棵樹）解出同一個檔。所以研究卡第 6.1 節「判斷的歸屬」交給 AssetBuilder 的那部分，用的是 `ResolveReferencePath`。

**壞引用**（#502 修訂 5：編輯器照原文保留絕對路徑、`\`、磁碟代號、超過根的引用）：AssetBuilder 解析不了 → `InvalidReference`，detail 帶紀錄的位置與 id、欄位、原文，例 `items/items.item_db.json: items[0] (nailer_v2).weapon: /Users/me/w.json`。解析得了但檔不在 → 同碼，說「沒有這個檔」。這就是 #502 F-7 補的「引用者壞掉的時機變成 AssetBuilder 匯入後」。

### 5.5 清單 `gyo.asset_build` v1：`{id}` 樣板

```json
{
  "source": "items/items.item_db.json",
  "outputs": {
    "list": { "id": "object_fps_pvp.items", "path": "items/items.json", "format": "object_fps_pvp.items", "version": 1 },
    "item": { "id": "object_fps_pvp.item.{id}", "path": "items/{id}/item.json", "format": "object_fps_pvp.item", "version": 4 }
  },
  "params": { "weapons": "weapons/weapons.json", "character": "characters/player/character.json" }
}
```

- **轉換器宣告哪個角色是「每筆一份」**（`OutputFormat` 加一個旗標）。那個角色的 `id`、`path` 都必須含 `{id}`（各一次以上）；其他角色不能含 `{`。不合 → `InvalidManifest`。
- **展開**：`{id}` 換成紀錄的 `id`，展開後再照現有規則查（asset id、內容路徑、所有輸出彼此不重複、不是任何 `source`）。展開不合法 → `InvalidManifest`，帶是哪筆紀錄。清單本身讀得進、但某份文件的某筆 id 展開後不合法，是那份文件的事：仍帶那筆紀錄報錯。
- **`format` 的名字**：`items.json`、`item.json` 沒有 `schema` 欄位，名字由轉換器定：`object_fps_pvp.items` v1、`object_fps_pvp.item` v4（版本照遊戲的 `version`）。物品是 `object_fps_pvp` 的格式，第二個遊戲要別的格式就是另一個轉換器（`Converter.hpp` 開頭的規則）。
- **版本不升（卡片判）**：沒加欄位，只放寬 `id`、`path` 的值能寫什麼；repo 裡只有驗收例（`build/acceptance/asset_builder/asset_build.json`）用 v1，它照舊讀得進。和 #502 修訂 3「沒有出貨的文件，不升」同一個判準。

### 5.6 產生紀錄與刪除（新格式；**Q-IT-1**）

**推薦 A：AssetBuilder 寫一份產生紀錄 `asset_build.outputs.json`，放在清單旁邊**（每個內容根一份，不列在 catalog，不部署）。

```json
{
  "schema": "gyo.asset_build_outputs",
  "version": 1,
  "builds": [
    {
      "source": "items/items.item_db.json",
      "outputs": [
        { "id": "object_fps_pvp.items", "path": "items/items.json" },
        { "id": "object_fps_pvp.item.nailer_v2", "path": "items/nailer_v2/item.json" }
      ]
    }
  ]
}
```

- **誰寫**：只有 AssetBuilder。作者不手改（像 `Cargo.lock`、Godot 的 `.import`）；手改了照樣讀，讀不懂 → `InvalidManifest`，不猜。
- **記什麼**：每個 `source` 上次 `build` 成功時產生的每個輸出的 `{id, path}`，所有轉換器都記（model_events 的兩個固定輸出也記，規則只有一套）。
- **`build` 時**：這次算出的輸出，和紀錄裡同一個 `source` 的比，紀錄有、這次沒有的就是要拿掉的。全量 `build` 時，紀錄裡有、清單裡已經沒有的 `source`，它的輸出全拿掉（Godot 刪來源時刪 `.import` 的同一條）；`--source` 只看那一個。
- **拿掉一個輸出**：catalog 裡那個 id 仍指著那個路徑 → 拿掉項目、刪檔。catalog 已經沒有那個 id、檔還在 → 只刪檔（上次中途失敗留下的）。catalog 裡那個 id 指著別的路徑，或那個路徑屬別的 id → `CatalogMismatch`，不動（作者改過，不替作者決定）。刪檔後留下的空資料夾不刪：Engine 沒有刪資料夾的函式，git 也不追蹤空資料夾；不為此加 OS 介面。
- **順序**（延續總宣告第 4.5 節「全部先算、再寫」）：全部檢查過 → 寫遊戲資料 → 寫 catalog（加、改、拿掉一次寫）→ 刪檔 → 最後寫紀錄。中途失敗時紀錄還是舊的，下一次 `build` 照舊紀錄再拿掉一次；已經拿掉的那幾步照上一點的規則走。
- **`check`**：多列一類「會拿掉的」（紀錄有、這次沒有）；有就回 4，同其他不一致。
- `KeptFiles`：紀錄檔和清單一樣，輸出不能蓋掉它（`ReplacesKeptFile`）。

比過的見第 7 節 Q-IT-1。

### 5.7 命令的變化

- `asset.build`、`asset.check` 的參數不變。`BuildReport` 加 `removed`（拿掉的 id 與路徑），`CheckReport` 加 `stale`；CLI 與操作表的回傳多這兩項。
- 錯誤碼不加：用既有的 `InvalidDocument`、`InvalidReference`、`GameRule`、`InvalidManifest`、`CatalogMismatch`、`WriteFailed`。
- `Registration` 加「拿掉項目」：`PlanCatalogEdits` 收要拿掉的 id，算出改後的 catalog，照舊用 `Asset::WriteCatalog(…, Lines)` 整份寫回（總宣告修訂 5）。

### 5.8 對齊測試（P7；接手 #502 IE-6′）

照 AB-core 的形（總宣告第 4.11 節）：`object_fps_pvp` 在 `GYO_ACTIVE_GAMES` 時才建、連 `object_fps_pvp_logic`。

- **正向（IE-6′ 接成測試）**：#502 的 fixture（出貨 5 筆改寫，從 `tests/item_editor/fixtures/shipped/` 複製並註明來源，補上 `patchwood_ak` 的武器檔、`weapons.json`、`character.json` 與 catalog）→ `build` → 產生的 `items.json` 用 `ParseItemList`、每個 `item.json` 用 `ParseItem`、`ParseItemLook` 讀，和出貨 `assets/object_fps_pvp/items/` 讀出的值相等。
- **反向**：AssetBuilder 拒絕的每一種遊戲規則（第 5.3 節表的 `GameRule` 列），把那個值強行寫進 `item.json`／`items.json`，遊戲的讀法也拒。跨檔的兩條（`weapon` 不在列表、槽沒地方放）在 `LoadItems` 裡、不是可呼叫的函式，只測 AssetBuilder 這邊，行號寫在測試裡。

### 5.9 #502 F-6′、F-9

- **F-6′**：12-12 已定（P7），照做，不登記 CCR。
- **F-9**：12-12 已定（P6）。這張子宣告只動 fixture；把出貨的 `items/*/item.json` 換成「中間文件＋清單＋產物」是 AB-adopt。在那之前，出貨的 `item.json` 仍由作者手改，不會有兩個出處。

### 5.10 不做

- 搬出貨資料（AB-adopt）。
- 刪空資料夾（第 5.6 節）。
- 兩個物品共用一條 line id（#502 IR-3；要時升 `gyo.item_db` 版本）。
- 產物的排版逐位元組對齊出貨檔（第 5.2 節第 7 點）。
- 角色檔、武器檔的其他成員的檢查（遊戲的事；AssetBuilder 只讀它要的成員）。

## 6. 判定、測試、突變

| # | 判定 | 測試 |
| --- | --- | --- |
| IT-1 | fixture 的 5 筆 `build` 出的 `items.json`、`item.json`，遊戲讀出的值和出貨檔相同 | 對齊測試（第 5.8 節正向） |
| IT-2 | 第 5.3 節表的每一列各有拒絕的子案例；拒絕時什麼都不寫（遊戲資料、catalog、紀錄都不動） | `ItemDbTests.cpp` |
| IT-3 | 遊戲也拒 AssetBuilder 拒的值 | 對齊測試（反向） |
| IT-4 | 壞引用（絕對、`\`、磁碟代號、超過內容根）與檔不在 → `InvalidReference`，detail 帶紀錄 id 與原文 | `ItemDbTests.cpp` |
| IT-5 | `{id}` 樣板：只有「每筆一份」的角色能用、展開後照現有規則查、碰撞帶紀錄 | `ManifestTests.cpp` |
| IT-6 | 拿掉一筆：檔刪、catalog 項目拿掉、紀錄更新；作者改過 catalog → `CatalogMismatch` 不動；上次中途失敗留下的檔照紀錄刪；清單拿掉整個 `source` 時全拿掉；`--source` 只看那一個 | `BuildTests.cpp` |
| IT-7 | `check` 列出會拿掉的、回 4；不寫 | `BuildTests.cpp`、CLI |
| IT-8 | AB-core 的 model_events 照舊，第一次 `build` 多寫一份紀錄 | 既有測試＋紀錄的子案例 |

- **突變**（約 12 條）：拿掉一條遊戲規則（`stack`、彈藥、容器、`ground_size`、`color`、槽、列表、至少一筆、line id 長度各一條）、紀錄不寫、拿掉時不查 catalog、展開不查、`weapon` 換法退回 `<id>`。每批只跑相關的（D184），PR 合併前 Linux 背景完整跑一次。
- **既有判定的變更**：清單讀法放寬（`{id}`）。守的是「清單的 id 都合 asset id」；放寬後「展開後才合」由 IT-5 守，改判定的檢證照五點寫進 dev_log。

## 7. 待使用者定

### Q-IT-1　「上次產生了哪些檔」記在哪裡？——**已定：A**（使用者 12-16「照建議，都核准」，HANDOFF `v8-arch-gyo2-1216-approve-521-522`）

| | **A（推薦）：AssetBuilder 寫的另一份檔** `asset_build.outputs.json` | B：寫回清單 `asset_build.json`（每個 build 加 `generated`） | C：不記，照 `{id}` 樣板去對 catalog |
| --- | --- | --- | --- |
| 誰寫 | 只有工具 | 作者寫清單、工具也寫同一份 | — |
| 作者手改清單時 | 不受影響 | 工具寫回時整份重排，作者的排版、順序可能被改；兩方改同一檔 | — |
| 會不會刪錯 | 只刪自己記的 | 同 A | 作者手加、剛好合樣板的 `item.json` 會被當成產生的刪掉 |
| 新格式 | 多一份（版本、測試） | 清單升 v2 | 不加 |
| 別家 | Godot `.import` 的 `dest_files`、`Cargo.lock` | Godot 的 `.import` 也把作者的匯入參數和 `dest_files` 放在同一份（但那份是編輯器寫的，作者經介面改） | — |
| 和已核准的 | 合總宣告第 4.8 節 | 合 | **違反**第 4.8 節（「不靠 id 樣板去猜」），列出只為比較 |

推薦 A：清單是作者手寫的（總宣告第 4.4 節），工具寫回會和作者搶同一份檔；分開後，作者的檔只有作者寫，工具的檔只有工具寫。代價是多一份資料格式。

## 8. 分批、模型／ギア、估時、停止條件

```text
v8-arch-gyo2-asset-builder AB-items（新 PR）
├─ S1 清單的 {id} 樣板 ················ 轉換器的「每筆一份」角色、展開、查核、測試 ····················· Opus／high
├─ S2 產生紀錄與拿掉 ·················· 紀錄的讀寫、拿掉的判斷、Registration 拿掉項目、check、測試 ········ Opus／high
├─ S3 item_db 轉換器 ·················· 讀文件、第 5.3 節的檢查、weapons／character 參數、對應與排版 ······ Opus／high
├─ S4 對齊測試 ························ fixture、正向、反向 ···························································· Opus／high
├─ S5 突變、文件、dev_log ············ 第 6 節的突變、asset-builder 架構頁、總宣告現況 ······················· Opus／medium
└─ S6 審查與驗證 ······················ 設計審查、純淨 Code Review、本機全量、L1、Linux 相關突變 ············ Opus／high
```

| 步 | 段 | 估時 |
| --- | --- | --- |
| S1 | 上段（清單格式） | 2.5～3.5 h |
| S2 | 上段（新資料格式、刪 catalog 項目） | 4～5 h |
| S3 | 上段（遊戲資料格式的產生） | 4～5 h |
| S4 | 上段 | 2.5～3.5 h |
| S5 | 下段 | 1.5～2 h |
| S6 | — | 3～4 h（含等 CI 與 Linux） |
| **計** | | **17.5～23 h**（中間值 20 h） |

- **停止條件**：超過 **30 h**（中間值的 1.5 倍）；單一問題超過 2 小時；要新增 Engine 公開介面；#502 的對應表在實作中要改（`gyo.item_db` 升版）。
- **上段**：資料格式（清單的樣板、產生紀錄）、刪 catalog 項目。**模型／ギア**：實作者、設計審查、純淨 Code Review 都是 Opus／high（Fable 慎用，主會話 12-16）；純淨審查與實作者同模型時報告寫明。
- **PR**：另開一個 PR（`claude/gyo2-ab-items`），總宣告第 0 節 AB-bake 的狀態更新一起放（AB-bake 合併後的殘留）。

## 9. 交主會話的事

1. ~~第 5.4 節~~：已定 `ResolveReferencePath`（主會話 12-16，更正開卡時的轉述）。
2. Q-IT-1 交使用者（資料格式，上段）。
3. 動工前核准：範圍＝這份子宣告；估 20 h，超過 30 h 停。
4. AB-adopt 照總宣告排在 AB-items 之後；AB-items 合併後再交它的子宣告。

## 10. 合併前核准（無待使用者項）

PR [yojinn-io/GYO-Engine#522](https://github.com/yojinn-io/GYO-Engine/pull/522)（開向 `gyo2`）。驗證見第 0 節最後兩列。以下都是 Design Invariants 的文字或行為判定，卡片不自己定稿。**四項都已定：A**（使用者 2026-12-17「#522 照建議，四項都選 A」，主會話轉，HANDOFF `v8-arch-gyo2-1217-522-mit-a`）。架構頁第 2.3、3 節的草案已照 A 定稿。

### M-IT-1　AB-DI6 的補充：照產生紀錄搬移、拿掉 catalog 項目（架構頁第 3 節）——**已定：A**（使用者 2026-12-17「#522 照建議，四項都選 A」，主會話轉，HANDOFF `v8-arch-gyo2-1217-522-mit-a`）

- A（推薦）：照草案定稿。紀錄證明是 AssetBuilder 登記、這次不再產生的項目先處理再和清單對：改了路徑的原地改 `path`（保留位置、catalog、格式、設定與其他欄位），不再產生的拿掉。作者改過的照 AB-DI6 拒絕。
- B：不要補充，回到 AB-DI6 原文：清單改了路徑或 id，一律 `CatalogMismatch`，作者手改 catalog。
- 行為與放寬／收緊的對照：dev_log「改判定的檢證」第三、四項。

### M-IT-2　AB-DI7：只刪紀錄記著的產物（架構頁第 3 節）——**已定：A**（使用者 2026-12-17「#522 照建議，四項都選 A」，主會話轉，HANDOFF `v8-arch-gyo2-1217-522-mit-a`）

- A（推薦）：照草案定稿。只刪產生紀錄記著、這次不再產生的產物；紀錄只由 AssetBuilder 寫，和清單分開；不從 id 或路徑的樣子推斷哪些檔是自己的。
- B：不刪檔，只報告（`check` 列出 `stale`），由作者刪。

### M-IT-3　AB-DI3 的寫入順序加兩步——**已定：A**（使用者 2026-12-17「#522 照建議，四項都選 A」，主會話轉，HANDOFF `v8-arch-gyo2-1217-522-mit-a`）

- A（推薦）：定稿為「產物、catalog、刪不再產生的產物、產生紀錄」。紀錄最後寫並讀回，中途失敗時紀錄仍是上一次的，重跑會補齊。
- B：另定順序（請說明）。

### M-IT-4　卡片判的兩個拒絕——**已定：A**（使用者 2026-12-17「#522 照建議，四項都選 A」，主會話轉，HANDOFF `v8-arch-gyo2-1217-522-mit-a`）

1. N11：轉換器讀的檔是某個 build 要產生或拿掉的檔 → `InvalidManifest`（架構頁第 2.3 節）。理由：那樣讀到的是上次留下的內容，要跑兩次才對、而且沒有提示；這裡只讓它變成看得見的錯誤，不做 build 之間的排序或依賴圖。
2. `--source` 只建部分 build 時，id 搬到這次範圍外的 build → `InvalidManifest`，要作者跑全量 `build`（dev_log「改判定的檢證」第三項的收緊）。理由：範圍外的 build 不轉換，無法同時改 catalog 與刪舊檔；檢證者發現原本會刪掉舊檔、catalog 卻仍指著它。

- A（推薦）：兩個都照現在的做法。
- B：逐條改（請說明哪一條、改成什麼）。

### 不需要你核准、事後報告的

- 和子宣告不同的四處（dev_log「和子宣告不同的地方」）：`color` 的 float 檢查不做、`CheckReport.recordOutdated`、紀錄指到保留的檔回 `ReplacesKeptFile`、AB-DI3 的文字（即 M-IT-3）。
- 第二輪純淨審查不改的幾條（dev_log「第二輪純淨 Code Review」）：`--source` 時範圍外、從沒建過的 build 不比對；把路徑函式移進 Engine 留到後續。
- 後續：`PathFromFolderOf`／ContentPath 的函式移進 Engine、converter 註冊改成注入；`render_mutations.json` 4 條過時的 find（不是這張卡的）。
