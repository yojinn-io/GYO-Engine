# AssetBuilder（`tools/asset_builder`）

更新：2026-12-17（AB-items 合併前核准 M-IT-1～4＝A：第 3 節 AB-DI6 的補充、AB-DI7 定稿）；2026-12-16（AB-items：清單的 `{id}` 樣板、產生紀錄與拿掉、`gyo.item_db` 轉換器，第 2.2、2.3、2.6、4、5 節）；2026-12-12（新頁，`v8-arch-gyo2-asset-builder` 的 AB-core；同日照第 8 步的設計審查與純淨 Code Review 修正：檔案清單、`check` 的資料、`ReplacesKeptFile`、沒有 `groups` 的聲音設定）。由來：事前宣告（冷庫 `docs/architecture/target/v2/asset-builder-declaration.zh-Hant.md`）修訂 1（使用者 2026-12-12 動工前核准：「AssetBuilder 照推薦，核准 AB-core 動工」，Q-AB-1＝A、Q-AB-2＝A、Q-AB-3＝D）。**Design Invariants 與 Replacement Criteria 的最終文字在合併前核准定**（下面是宣告第 8 節的草稿）。

Owner：AssetBuilder 卡（工具）。程式：`tools/asset_builder/`（核心靜態庫 `gyo_asset_builder_core`，執行檔 `gyo_asset_builder`，只有 `cli` 變體；`config/tools.csv` 的 `asset_builder`）。行為測試：`tests/asset_builder/`（ctest `gyo_asset_builder_tests`、`gyo_asset_builder.cli`；選了 `object_fps_pvp` 時另有 `gyo_asset_builder.alignment`）。使用說明：`tools/asset_builder/README.md`。

## 一個例子

作者在 model_viewer 改了釘槍換彈的聲音，存成 `weapons/nailer_v2/viewmodel/viewmodel.model_events.json`（model_viewer 的中間文件，路徑相對於文件，不知道 catalog id）。他跑 `gyo_asset_builder build --content assets/object_fps_pvp`：AssetBuilder 讀內容根旁的 `asset_build.json`，找到這份文件那一筆，把文件裡的模型與聲音路徑換成 catalog 的 id，查遊戲的規則（增益在 [0, 4]、`group` 必填且是 `audio/sfx.json` 有的、WAV 是 48 kHz PCM16、clip 在模型裡、事件在 clip 長度內），全部通過才寫 `viewmodel.anim_events.json` 與 `viewmodel.event_sounds.json`，catalog 沒有的輸出登記成 `text`。新的 WAV 還沒登記時，它拒絕並說出是哪個檔；作者先 `gyo_asset_builder import --content assets/object_fps_pvp --file ~/Downloads/gun_reload_v2.wav --path audio/gun_reload_v2.wav --id object_fps_pvp.audio.gun_reload_v2 --type sound`，再 `build`。遊戲照舊以 id 讀這兩份 JSON，不知道有 AssetBuilder。

## 1. 位置與依賴

```text
GYO::Base、GYO::Asset、GYO::Shell、GYO::Json（PUBLIC）
GYO::Audio、GYO::Model、GYO::IO、GYO::OS（PRIVATE） ◄── gyo_asset_builder_core ◄── gyo_asset_builder
                                                          │
GYO::Base、GYO::Asset、GYO::Json  ◄── gyo_asset_builder_registration（登記的計畫，不寫檔；別的工具可以單獨連結）
```

- 讀的檔：`content.json`、它列的 catalog、catalog 列的檔、`asset_build.json`、產生紀錄 `asset_build.outputs.json`、清單每一筆的 `source`（中間文件，不在 catalog，Q-AB-2）、轉換器參數指的檔（`sound_settings`、`weapons`、`character`），以及 `import` 的 `--file`（可在內容根外，只讀）。寫的檔：內容根裡的輸出與匯入的檔、catalog、產生紀錄；刪的檔：產生紀錄記著、`build` 不再產生的輸出。catalog 的格式與規則是 asset 的（`ReadContent`、`ParseCatalog`、`ResolveReferencePath`）；聲音與模型照遊戲的讀法查，用 audio 的 `WavLoader`、model 的 `FbxLoader`。
- **不連結任何遊戲**（AGENTS §1-7）。遊戲規則在轉換器裡寫一份，和遊戲的一致由對齊測試保證（第 4 節）。
- 命令經 `shell` 的操作表（`asset.import`、`asset.build`、`asset.check`、`asset.bake`）：每個操作登記一次，CLI 與測試都經它。
- catalog 的登記（`Registration`）從 audio_editor 搬來（宣告第 4.10 節）；audio_editor 不再碰內容根，只把剪好的 WAV 寫到作者選的檔。登記改 catalog 的資料（`PlannedCatalog`），有變的 catalog 由 asset 的 `WriteCatalog`（`CatalogLayout::Lines`）整份寫回；工具不自己掃描或編輯 JSON 文字（`v8-arch-gyo2-1213-508-catalog-write-a`，推翻 #428 Q4＝A 的「只插入那一行」）。

## 2. 用法與後果

### 2.1 `import`

- 把檔複製到內容根的那個路徑（已經是那個檔就不複製），登記或更新那個 id。新的 id 放進 `--catalog` 或 `content.json` 列的第一個 catalog；已登記的 id 留在原本的 catalog，只改 `path` 與 `settings`，其他欄位與保留成員照讀到的值。有變的 catalog 整份以 `Lines` 排版寫回（照 repo 的排版寫的檔只多或改那一行；手排的檔會改成 `Lines`）；沒變的 catalog 不寫，檔照原樣。
- `--type` 必填，不從副檔名猜。`sound` 必須是 48 kHz PCM16、`model` 必須照 `--settings` 讀得開（遊戲的讀法）；其他型別只照 catalog 的規則登記。
- 拒絕且什麼都不寫：id 不合 asset 的規則、id 已以別的型別登記、路徑已屬別的 id、catalog 規則拒絕的任何情況（`InvalidImport` 只用在讀法拒絕匯入的檔）；檔會蓋掉 `content.json`、`asset_build.json`、catalog 或別的資產的檔（`ReplacesKeptFile`，照檔案系統解析的結果比，所以別的拼法、連結也算）。
- **引用一起匯入**（子宣告 `asset-builder-case-voxel-declaration.zh-Hant.md` 3.3）：那個型別的 loader 在 `LoadContext` 以路徑宣告的引用（voxel 地圖的 region、模型 `textures` 開著時的貼圖），從匯入檔所在的資料夾找來源、複製到 loader 解出的內容路徑，和主檔一起登記在同一份 catalog；再照它自己的型別讀一次，它宣告的引用也照做，同一路徑只做一次。AssetBuilder 不懂各型別，只看 loader 的宣告。
  - id：那個路徑已經有同型別的條目就用它的 id，照那個條目（含 `settings`）讀；匯入來源旁邊沒有那個檔時讀內容根裡的，位元組相同就不複製；沒有條目就用 `<匯入的 id>.<相對於匯入檔資料夾的路徑，去掉最後的副檔名、/ 換成 .>`。
  - 拒絕且什麼都不寫：路徑上是別的型別的條目、做出的 id 已指著別的路徑或同一次匯入裡兩個檔做出同一個 id、會換掉已登記條目的檔（位元組不同）、引用檔它的 loader 讀不開。
  - 不拒絕、列在回覆的 `unresolved`：不是內容路徑的引用、來源沒有那個檔、做不出合法的 id。主檔照樣匯入（AGENTS §1-9：說出發生了什麼，處理交給作者）。
- **拼法**（子宣告 3.2）：`--path` 與每個引用的路徑，在寫之前用 OS 層的 `PathAsStored` 比對磁碟上存的拼法；內容路徑那一段逐位元組不同就拒絕（`CaseMismatch`，細節逐行「寫的 is stored as 存的」，一次列全部），不自動改正。內容根本身的拼法不比。

### 2.2 建置清單 `gyo.asset_build` v1

每個內容根一份 `asset_build.json`，放在 `content.json` 旁邊，**不列在 catalog**（組裝不部署、打包不帶）。每一筆 `builds[]` 有 `source`（中間文件的內容路徑）、`outputs`（角色 → `{id, path, format, version}`）、`params`（字串值）。不認得的欄位、重複的 `source`、輸出路徑或 id 重複、輸出路徑是某個 `source` 或 AssetBuilder 自己的檔（`content.json`、清單、產生紀錄），都拒絕並說出哪一筆哪個欄位。

**每筆一份的輸出**（AB-items）：轉換器宣告哪個角色是「每筆紀錄一份」（物品檔）；那個角色的 `id` 與 `path` 都寫 `{id}`，例 `"object_fps_pvp.item.{id}"`、`"items/{id}/item.json"`，每筆紀錄的 `id` 換進去。讀清單時只查形式（兩邊都有或都沒有 `{id}`，換進一個樣本後合 id 與路徑的規則）；`build` 時每個展開的輸出再照同樣的規則查，並和其他所有輸出比不重複，不合回 `InvalidManifest` 並說出是哪筆紀錄。清單版本不升（沒加欄位，只放寬 `id`、`path` 能寫什麼）。

**產生紀錄** `asset_build.outputs.json`（`gyo.asset_build_outputs` v1，Q-IT-1＝A）：放在清單旁邊、不列在 catalog，只有 AssetBuilder 寫。每個 `source` 一筆，照 `source` 排序（清單的順序是作者的，調換清單不改紀錄），記上次 `build` 產生的每個輸出的 `{id, path}`。作者不手改；讀不懂回 `InvalidManifest`。紀錄和作者手寫的清單分開，工具寫的只有工具寫（同 `Cargo.lock`、Godot 的 `.import`）。

### 2.3 `build` 與 `check`

- 轉換器照（中間文件的 `schema`＋`version`，每個輸出的角色、`format`＋`version`）完全吻合選出；沒有那個組合拒絕（`NoConverter`）。參數全部必填，轉換器不認得的拒絕。
- 清單的 `{id, path}` 和 catalog 對（先拿掉下面「不再產生」的項目再對）：兩邊都沒有 → 登記成 `text`（第一個 catalog）；catalog 裡那個 id 就指著那個路徑、型別是 `text` → 不動；id 指著紀錄記的舊路徑（下面的「搬移」）→ 原地改 `path`；id 指著別的路徑、路徑屬別的 id、或型別不是 `text`（搬移時也一樣）→ 拒絕（`CatalogMismatch`），不改 catalog 配合清單。
- 輸出也不可蓋掉 `content.json`、`asset_build.json`、catalog、清單的任何 `source`、或不是這個輸出自己的已登記檔（`ReplacesKeptFile`，比法同 `import`）。
- **拿掉不再產生的輸出**（AB-items，子宣告第 5.6 節）：紀錄記著、這次不再產生的輸出。範圍：`--source` 只管那一筆；全量 `build` 管每一筆，清單已經沒有的 `source` 也在內。範圍外的紀錄照原樣保留，它記的 id 與路徑仍被持有，這次的輸出不能用。
  - 同一個 id 在同一個路徑仍被產生（換了來源也算）→ 不動。
  - catalog 那個 id 正指著那個路徑：同一個 id 改到別的路徑產生 → 搬移，項目原地改 `path`，位置、所在的 catalog、`format`、`settings` 與其他成員照舊（和 `import` 更新已登記的 id 同一條路）；沒有輸出持有那個 id → 拿掉項目。`--source` 時，id 改由範圍外的 build 產生 → `InvalidManifest`，要作者跑全量 `build`（這次沒有輸出會在新路徑登記它）。搬走的項目讓出舊路徑，這次的別的輸出可以用。id 指著別的路徑、而這次沒有輸出持有那個 id → `CatalogMismatch`（作者改過，不替作者決定）。
  - 沒有輸出持有那個路徑 → 刪檔；那個路徑在 catalog 屬別的 id → `CatalogMismatch`；會刪到 AssetBuilder 保留的檔（來源、清單、catalog、別的資產的檔）→ `ReplacesKeptFile`。有輸出持有那個路徑 → 不刪，由新的輸出覆寫。
  - 結果：只改清單的 id 樣板或路徑樣板也能建（舊項目拿掉、新的登記、舊檔刪掉）。只靠紀錄，不從 id 樣板去猜哪些檔是自己的（總宣告第 4.8 節）。刪檔後留下的空資料夾不刪。
- **轉換讀到的檔不能是輸出**（AB-items 設計審查 S2，dev_log N11）：轉換器讀的檔（參數指的檔、`weapon` 等）若是清單某筆的輸出，或這次要刪的檔 → `InvalidManifest`，說出是哪個檔、屬哪個 id。轉換讀的是上次留下的內容，這樣做要跑兩次才會對，而且不會有任何提示；這裡讓它變成看得見的錯誤，不做 build 之間的排序或依賴圖。
- **全部先算、再寫**：每一筆都算完、所有檢查過才開始寫；位元組相同的輸出不重寫；寫的順序是輸出、然後 catalog（加、改、拿掉一次寫），再刪檔，每個檔原子替換；寫完讀回，必須等於預期；最後才寫紀錄（有變才寫，寫完也讀回）。寫入中途的 I/O 失敗回 `WriteFailed`，說出之前已寫與已刪了哪些，紀錄還是舊的；再跑一次 `build` 會補齊。
- 拼法：`build` 讀 `content.json`、catalog、`asset_build.json` 與轉換器讀的每個檔前、寫每個輸出前比對拼法；`check` 另外比對清單的每個 `source`、每個輸出（每筆一份的也全部展開）與 catalog 每個條目的路徑，一次列出全部不合的（`CaseMismatch`，同 `import`）。不分大小寫的磁碟上照字面找得到、別的平台找不到的名字，在這裡先擋下。
- `check` 照 `build` 算一次但不寫。不一致不是錯誤：回覆的資料是 `{"up_to_date", "missing", "different", "unregistered", "stale", "record_outdated"}`（`stale`：`build` 會拿掉的輸出；`record_outdated`：紀錄不是 `build` 會寫的，例如沒有紀錄），文字是「up to date」或逐行列出；`build` 的回覆多 `removed`（拿掉的輸出路徑）；CLI 看資料，不一致時回 4（同 voxel 的 `verify_map`）。catalog 指錯（id 指別的路徑、型別不是 `text`）和 `build` 一樣是 `CatalogMismatch` 錯誤，不在這三個清單裡（宣告第 4.5 節寫「缺或指錯」，見 dev_log 卡片判）。遊戲、建置、CI 都不跑 `check`。
- 結束碼：0 成功（`check`：一致）、2 用法錯、3 讀寫失敗或建置目錄沒有那個產品的內容（`NotConfigured`）、4 拒絕（`check`：有不一致）、5 `bake` 失敗（`BakeFailed`）。

### 2.4 `gyo.model_events` v1 → `gyo.anim_events` v2＋`gyo.event_sounds` v2

- 中間文件的規則是 model_viewer 的（T3 `tools-port-declaration` 第 7.7.3、7.7.4 節），AssetBuilder 讀時同樣查，不符回 `InvalidDocument`。
- 文件裡的路徑相對於文件，經 asset 的 `ResolveReferencePath` 解析，再到以讀到的 catalog 建的路徑索引（一次建好、所有 build 共用）找恰好一個項目；沒登記、兩個 id 都有這個檔、解析不了、型別不對（模型要 `model`、聲音要 `sound`）都回 `InvalidReference`，不猜。路徑合不合法只由 asset 的 `ContentPath` 判斷（宣告修訂 3），AssetBuilder 不另寫路徑規則；`preview_mesh` 也經同一個解析（不讀檔）。
- 同一份文件裡 `(model, clip)` 只列一次：`model` 比解析後的內容路徑（同一個檔的不同寫法算同一個），`clip` 比寫出的字串；重複回 `InvalidDocument`（宣告修訂 4，對齊 T3 修訂 5）。
- 模型照 catalog 項目的 `settings` 用 `FbxLoader` 讀；clip 要在模型裡，事件的秒數不可超過 clip 長度。聲音用 `WavLoader` 查格式。
- 遊戲的規則（`GameRule`）：增益照 float 讀在 [0, 4]；`group` 必填，不補預設；`params.sound_settings` 那個檔有 `groups` 時，`group` 必須是它的鍵之一；沒有 `groups` 時不查鍵（遊戲那時跳過所有事件聲音並警告，不拒絕，`ClientWorld.cpp` 的讀法）；`sync_seconds` 照 float 讀要有限。`sound_settings` 必須是內容路徑。
- 輸出的排版照出貨檔：頂層一個成員一行，一個事件、一個聲音一行；數字照中間文件的原文寫；空的寫成 `"clips": []`、`"events": {}`；`event_sounds` 的 `animation_events_asset_id` 是清單 `anim_events` 那個輸出的 id。

### 2.5 `bake`（子宣告 `asset-builder-bake-declaration.zh-Hant.md`）

- `gyo_asset_builder bake <建置目錄> [--product <產品>]`：讀建置層寫的 `<建置目錄>/content/<產品>/bake.json`，用 OS 層的 `Process::Run` 照原樣執行它的命令（內容目標 `gyo_<產品>--content`），再讀 `bake.json` 的 `report` 指的報告（兩份格式在 `asset.zh-Hant.md` 第 10 節）。處理是組裝與處理器做的；`bake` 只是入口與報告，不另做一套。
- 執行前先刪舊的 `report.json`：建置在組裝之前就失敗時（例：處理器本身編不過），上一次的報告不會被當成這一次的。
- 回覆：文字是處理、快取、原樣部署的每一項一行（`processed`／`cached`／`kept`，帶路徑、id，`processed` 與 `kept` 帶處理器名），原樣複製的只寫件數；資料是 `{"product", "entries", "output"}`，`entries` 照報告原樣，`output` 是建置的全部輸出。CLI 在做完時一次印出（`shell` 沒有進度回報，RC-BK1）。
- 錯誤：沒有 `bake.json`、版本不認得、命令不是字串陣列或沒有 `report`、沒給產品而建置目錄不是恰好一個產品 → `NotConfigured`；命令起不來、報告說組裝失敗（detail 帶那一項的路徑、id、處理器與處理器的輸出）、建置不是以 0 結束、沒有報告、或報告的 `result` 不是四種之一 → `BakeFailed`（detail 帶結束碼與建置的輸出）；舊報告刪不掉 → `WriteFailed`。
- 不在 `bake` 前自動跑 `build`（中間文件 → 遊戲資料）；兩者是不同的命令，要一起跑由作者或 Script 串。
- 沒給 `--product` 時，用 OS 層的 `ListDirectory` 找 `<建置目錄>/content/*/bake.json`：恰好一個就用它；沒有，或有多個（detail 列出可選的）→ `NotConfigured`（12-14 使用者選 A，HANDOFF `v8-arch-gyo2-1214-list-directory-a`）。

### 2.6 `gyo.item_db` v1 → `object_fps_pvp.items` v1＋`object_fps_pvp.item` v5（子宣告 `asset-builder-items-declaration.zh-Hant.md`）

- 中間文件的規則是物品編輯器的（#502 宣告第 16.2 節），AssetBuilder 讀時同樣查，不符回 `InvalidDocument`；寫成 `null` 的可省略成員當作沒寫（編輯器的讀法）。
- 輸出兩個角色：`list`（物品表 `items.json`，一份）與 `item`（`item.json`，每筆紀錄一份）。物品表列每個物品檔相對於表所在資料夾的路徑，順序照文件；物品檔不在表的資料夾底下回 `InvalidManifest`。
- `weapon` 經 asset 的 `ResolveReferencePath` 解析（同 AB-core；主會話 12-16 判）。解析不了（絕對路徑、`\`、超出內容根）或讀不到檔 → `InvalidReference`，帶紀錄 id 與原文：物品編輯器照原文保留的壞引用在這裡拒絕。解析出的檔換成相對於參數 `weapons`（武器表）所在資料夾的路徑，必須在武器表裡。
- 遊戲的規則（`GameRule`，子宣告第 5.3 節的表）：id 1～64 位元組、產生的 line id（`item.<id>.name`、`item.<id>.description`）最多 64 位元組、名稱與說明與槽與口徑的長度、`slots` 至少一個、`stack` 1～2³²−1、彈藥要有 `stack`、武器與容器不能有 `stack`、容器至少一格且格名不重複、`ground_size` 照 float 是有限正數、至少一筆物品、每個槽種類在參數 `character` 的 `equipment_slots` 或某個物品的 `container` 裡。顏色在文件規則 [0, 1]（double）已涵蓋遊戲的 float 檢查。
- 排版：物品檔一個成員一行（值在同一行）、物品表一個物品一行；`ground.size` 與 `look.color` 的數字照中間文件的原文寫。出貨檔是手排的，判定以遊戲讀出的值為準（對齊測試）。

## 3. Design Invariants（合併前核准定稿；核准頁冷庫 `docs/architecture/target/v2/asset-builder-merge-approval.zh-Hant.md` 第 1 節）

- **AB-DI1** 遊戲、它的建置與 CI 不呼叫 AssetBuilder；AssetBuilder 的產物是內容根裡一般的檔與 catalog 項目，手寫的同樣有效（AS-12）。
- **AB-DI2** AssetBuilder 不連結任何遊戲；遊戲規則的一致由只在選了遊戲時建的對齊測試保證。
- **AB-DI3** `build` 的檢查有一項不過就什麼都不寫；全部過了才寫，順序是產物、catalog、刪不再產生的產物、產生紀錄，每個檔原子替換，寫完讀回要等於預期。寫入中途的 I/O 失敗會留下已寫的部分（跨檔沒有交易），回報已寫了哪些，重跑會補齊。產物不蓋掉 `content.json`、`asset_build.json`、catalog、清單的來源與別的資產的檔。
- **AB-DI4** 中間文件的格式歸各工具；AssetBuilder 只讀，自己解析。
- **AB-DI5** 一個檔換位元組、和平台有關的轉換不在 AssetBuilder（歸組裝的處理器，AS-14）；AssetBuilder 最多驅動組裝（AB-bake），不另做一套。
- **AB-DI6** 清單與 catalog 對同一個輸出說法不同時拒絕，不改 catalog 去配合清單（AS-12：catalog 是 id↔path 的契約）。
- **AB-DI6 的補充**（AB-items；合併前核准 M-IT-1＝A，使用者 2026-12-17）：產生紀錄證明是 AssetBuilder 登記、這次不再產生的項目（id 仍指著紀錄記的路徑），先處理再和清單對：id 改到別的路徑產生的，原地改 `path`；不再產生的，拿掉。作者改過的項目（id 指著別的路徑、型別不同）照 AB-DI6 拒絕。
- **AB-DI7**（AB-items 設計審查 S3；合併前核准 M-IT-2＝A，使用者 2026-12-17）：AssetBuilder 只刪產生紀錄記著、這次不再產生的產物；紀錄只由 AssetBuilder 寫，和作者寫的清單分開；不從 id 或路徑的樣子推斷哪些檔是自己的。

守衛：`gyo_asset_builder_tests`（`AB-1`～`AB-6`、`AB-DI3` 的案例，`C2`～`E4` 等登記案例）、`gyo_asset_builder.cli`、`gyo_asset_builder.alignment`（選了 `object_fps_pvp` 時）；突變 `tests/asset_builder/mutations.json`。

## 4. 工具的對齊測試（宣告第 4.11 節、F-AB7）

工具和遊戲各寫一份同樣的規則時（工具不連遊戲，AB-DI2），一致靠對齊測試：

- 測試 target 只在那個遊戲在 `GYO_ACTIVE_GAMES` 時建，連遊戲的邏輯函式庫（`gyo_get_game_target(<game> logic …)`）；工具本身不連。不選遊戲時工具與它的其他測試照樣建得起來、全過（AGENTS §1-8）。
- 工具在 `config/tools.csv` 寫 `default=true`，L1 的 `AUTO` 才會同時有遊戲與工具，對齊測試在 L1 的兩個平台與選配的 macOS 都建、都跑。
- 正向：工具的產物用遊戲的讀法讀，等於出貨檔讀出的。反向：工具拒絕的每一種遊戲規則，把那個值強行寫進產物，遊戲的讀法也拒；邊界值兩邊都收。AB-core 是四條：增益 4.5、`sync_seconds` 1e300、沒有 `group`、不認得的 `group`（`tests/asset_builder/AlignmentTests.cpp`）。AB-items：物品編輯器的出貨 5 筆改寫（#502 的 fixture，複製到 `tests/asset_builder/fixtures/items.item_db.json`）產生的物品表與物品檔，用 `ParseItemList`、`ParseItem`、`ParseItemLook` 讀，等於出貨檔讀出的；反向是物品檔的每一條 `GameRule`（`tests/asset_builder/ItemAlignmentTests.cpp`）。武器不在表裡、槽沒有地方放兩條在遊戲的 `LoadItems` 裡、不是可呼叫的函式，只測 AssetBuilder 這邊。
- 寫法照 item_editor 的 `tests/item_editor/CMakeLists.txt`（#502）。這一條不登記到 `docs/cross-component-rules.md`（那一頁收 Engine 契約推出的規則；這是工具與遊戲之間的測試慣例）；圖書管理員判要登記時照他的判。

## 5. 範圍的界限

- AB-core 只有命令列，沒有視窗。
- 轉換器有 `gyo.model_events` v1 與 `gyo.item_db` v1（AB-items）。出貨資料改成「中間文件＋清單＋產物」是 AB-adopt，另批。
- 不做：清單的「新增一筆」命令、刪空資料夾、依平台的轉換、建置快取。
- `check` 不分辨「產物被手改」與「忘了 `build`」：兩者都是來源與產物對不上。

## 6. Replacement Criteria（草稿，合併前核准定稿）

| # | 條件 | 那時看 |
|---|---|---|
| RC-AB1 | 手改產物或忘了 `build` 造成的不一致反覆發生（審查與 `check` 命令抓不住）；或中間文件多到 repo 的重複成問題 | 產物改成建置時產生（Q-AB-1 的 B）：轉換器變組裝的處理器，要先改 #399 的契約（一對多、id） |
| RC-AB2 | 一個內容根的中間文件多到一份清單難以審查，或同一份清單常有多人衝突 | 清單拆成每個來源一個旁檔（Godot `.import`、Bevy `.meta`） |
| RC-AB3 | 某個轉換要依平台輸出，或重做的成本要進建置的快取 | 那個轉換寫成組裝的處理器（宣告第 4.1 節） |
| RC-AB4 | 轉換器重複的遊戲規則多到對齊測試追不上（每次遊戲改規則都要改兩處） | 轉換器改由遊戲提供（Q-AB-1 的 C），先問使用者 §1-7 的讀法 |
