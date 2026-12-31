<!-- batch: old-architecture-target-v2 -->
# 事前宣告：AssetBuilder（`v8-arch-gyo2-asset-builder`）

「任務卡」AssetBuilder，2026-12-12。作者 Opus 5.5／high。只寫宣告；**動工前核准**由使用者在主會話說，核准前不寫程式。

**開卡**：使用者 2026-12-12「AssetBuilder：現在開卡（A）」（HANDOFF `v8-arch-gyo2-1212-open-asset-builder`）。

**依據**：HANDOFF `-1212-t3-tools-no-catalog-d1`、`-1212-t3-model-viewer-intermediate-doc`、`-1212-502-item-editor-intermediate-doc`、`-1212-approve-t3-start`；工具移植宣告 `tools-port-declaration.zh-Hant.md`（PR #501 分支 `claude/gyo2-tools-model-viewer` `23b6c23c3`）第 7.7.3、7.7.4 節；物品編輯器宣告 `item-editor-declaration.zh-Hant.md`（PR #502 分支 `claude/gyo2-item-editor` `b8837041a`，**修訂 2 未核准**）第 16.2～16.4、16.8 節；asset 處理 #399（`asset-processing-declaration.zh-Hant.md`、`asset.zh-Hant.md` 第 3、10 節、AS-12、AS-14、AP-B、RC-AP1～7）。基底 `origin/gyo2` `b58c44658`。

**用詞**：「**卡片判**」＝這張卡照命名規範、別家原始碼、已定的原則自己判的，不是使用者的話，可推翻。「中間文件」＝工具自己的輸出格式（`gyo.model_events`、`gyo.item_db`）。「遊戲資料」＝遊戲讀的檔（`gyo.anim_events` v2、`gyo.event_sounds` v2、`items.json` v1、`item.json` v4）。「組裝」＝#399 的 `build/assemble_runtime.py`。

---

## 0. 現況

（本節是這張卡的持續記錄；每步開始、里程碑、停下時更新。）

| 步 | 狀態 | 備註 |
|---|---|---|
| 宣告 | **2026-12-12 動工前核准**（使用者本人在主會話：「AssetBuilder 照推薦，核准 AB-core 動工」，HANDOFF `v8-arch-gyo2-1212-approve-508-ab-core-start`，gyo2 `f7be99ae7`；核准的版本 `b0526e977`） | 初版 `9e0f33f13`；修訂 1 `c4f2b2869`（敵對式檢查 12 項，第 14 節）；Q-AB-1＝A、Q-AB-2＝A、Q-AB-3＝D（第 11 節）；AB-core 估時 26～34 h，超過 45 h 停 |
| AB-core | **已合併**（#508 → gyo2 `ca9631c08`，使用者說「合併」） | 照第 7 節的步驟。第 1～6 步的程式與測試完成（本機 macOS arm64：`gyo_asset_builder_tests` 49 案例、`gyo_audio_editor_tests` 35 案例、兩個 cli 測試、audio_editor gui 測試全過）。順序調整：第 2 步（搬 `Registration`）與第 6 步（audio_editor 拿掉登記）放在同一個 commit，讓每個 commit 都建得起來。突變：asset_builder 30／30、audio_editor 範圍 A 15／15 killed。修訂 2（第 15 節）對齊 T3 修訂 4（主會話 12-12 核過，合併前核准時一起確認）。第 7 步對齊測試（本機 2 案例過，臨時突變 3／3）與 AB-9（不選遊戲，本機過）完成。第 8 步設計審查（Opus／high，blocker 0）與純淨 Code Review（Fable／high，16 項）的處理完成（dev_log〈第 8 步〉；改判定 5 處；突變重跑 asset 33／33、audio 38／38 killed）。L1 第二次（`a248cf5c3`）三平台過。12-13 修訂 3（第 16 節：路徑只照 `ContentPath`）完成，相關突變 15／15。12-13 T3 修訂 5 核准後做修訂 4（第 17 節：`(model, clip)` 比解析後的路徑）。最後的 HEAD `d6abd6e54`：L1 三平台過、Linux 完整重跑 63／63 killed。**交合併前核准**（[核准頁](asset-builder-merge-approval.zh-Hant.md)）；**修訂 5（第 18 節，12-13 使用者選 A）：catalog 改由 Engine 的 `WriteCatalog` 寫，完成**：本機全量 `ctest -L "cpu|shader"` 328／328、相關突變 108／108；L1 `4751678f6` 三平台過；Linux 相關突變 137／137。**交合併前核准**（[核准頁](asset-builder-merge-approval.zh-Hant.md)） |
| AB-case-voxel | **已合併**（#513 → gyo2 `0db8a1e21`；合併前 HEAD `4438bfa21`：本機全量 328／328、L1 三平台過、Linux 相關突變 60／60） | 工具交互模式 A 底下屬於 AssetBuilder 的四件事：OS 層 `PathAsStored`、`CaseMismatch`、連同 loader 宣告的引用一起 `import`（voxel 地圖走 (i)）、拿掉 `voxel.catalog`。見[子宣告](asset-builder-case-voxel-declaration.zh-Hant.md)第 0 節；PR #513 |
| AB-bake | **已合併**（#515 → gyo2 `f65644b00`，使用者說「合併」；HANDOFF `v8-arch-gyo2-1216-merge-503-502-515`） | [子宣告](asset-builder-bake-declaration.zh-Hant.md)：Engine OS 層 `Process::Run`、`Files::ListDirectory`，建置層 `bake.json`／`report.json`，AssetBuilder `bake`。L1 三平台過、Linux 相關突變 69／69 |
| AB-items | **已合併**（#522 `417439b37`，2026-12-17，`-1217-merge-522`）；當初：子宣告交主會話核對（12-16）；清單加 `{id}` 樣板、產生紀錄（Q-IT-1 待使用者定）、刪 catalog 項目；第 5.4 節交主會話判 | [子宣告](asset-builder-items-declaration.zh-Hant.md)；分支 `claude/gyo2-ab-items` |

---

## 1. 先用例子講

**例 1：釘槍換裝彈的聲音**。作者在 model_viewer 開 `weapons/nailer_v2/viewmodel/viewmodel.model_events.json`，把 `magazine_in` 的聲音改選成 `audio/gun_reload_v2.wav`、增益 0.9，存檔。model_viewer 只寫這一份中間文件（路徑寫成相對於文件），不知道 catalog id。作者接著跑：

```sh
gyo_asset_builder build --content assets/object_fps_pvp
```

AssetBuilder 讀內容根的建置清單 `asset_build.json`，找到這份中間文件的那一筆：輸出兩份遊戲資料（`viewmodel.anim_events.json` 的 id 是 `object_fps_pvp.anim_events.nailer_v2.viewmodel`、`viewmodel.event_sounds.json` 的 id 是 `object_fps_pvp.event_sounds.nailer_v2.viewmodel`）。它把 `../../../audio/gun_reload_v2.wav` 換成 catalog 裡的 id；這個檔還沒登記 → 拒絕，說「`audio/gun_reload_v2.wav` 沒有登記；先 `import`」。作者跑：

```sh
gyo_asset_builder import --content assets/object_fps_pvp --file ~/Downloads/gun_reload_v2.wav \
    --path audio/gun_reload_v2.wav --id object_fps_pvp.audio.gun_reload_v2 --type sound
```

再 `build`：增益 0.9 在遊戲的 [0, 4] 內、`group` 是 `audio/sfx.json` 有的 `effects`、WAV 是遊戲的格式（48 kHz PCM16）、`Armature|Reload` 在模型裡而且事件在 clip 長度內——全部通過才寫兩份遊戲資料，catalog 裡這兩個 id 已經指著同一個路徑，不必改。遊戲照舊以 id 載入（`nailer_v2_viewmodel.json:6-7` 寫的就是這兩個 id），不知道有 AssetBuilder。

**例 2：有人手改了產生的檔**。`git` 上有人直接改了 `viewmodel.event_sounds.json` 的增益。`gyo_asset_builder check --content assets/object_fps_pvp` 照中間文件重算一次、和磁碟比，說「`viewmodel.event_sounds.json` 和它的來源 `viewmodel.model_events.json` 不一致」，回非 0。遊戲照樣跑得起來（它讀的就是那份檔），只是來源與產物對不上，這是 AssetBuilder 告訴外面的事，不替外面決定要不要擋。建置與 CI 不跑 `check`（手改產物是誤用，AGENTS §3 不加防誤用的守衛）；作者與審查者需要時自己跑。

**例 3：audio_editor**。今天它「Export and register」一步把 WAV 寫進內容根並登記。之後它只把剪好的 WAV 寫到作者選的檔；進遊戲是 `import`（例 1 的第二個命令）。

---

## 2. 使用者原話與前提

**原話**（三列 HANDOFF，2026-12-12）：

- `-1212-t3-tools-no-catalog-d1`：「工具都是獨立的，輸入、輸出都是，和Engine也沒有關係。唯一和這個有關的就是AssetBuilder工具，這個工具提供導入和的導入和資產的二進制化builder（現在還沒有）。」→「是，D1，下一件」。
- `-1212-t3-model-viewer-intermediate-doc`：「不讀，讓model_viewer，自己生成一個中間文檔。給AssetsBuilder自己解析成遊戲用的資料」。
- `-1212-502-item-editor-intermediate-doc`：「和model_viewer的實現一樣。讓這個編輯器自己做一個中間文檔，匯入交給AssetsBuilder」。

| # | 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|---|
| P1 | 工具各自獨立，只管自己的輸入輸出；只有 AssetBuilder 碰 catalog | 使用者 12-12（D1） | 第 4.6、4.10 節 |
| P2 | 中間文件由各工具自己定（owner＝工具），AssetBuilder 是讀者，**自己解析**（不連工具的函式庫） | 使用者 12-12（「給AssetsBuilder自己解析」）；T3 第 7.7.3 節、#502 P11 | 第 4.7、4.8 節 |
| P3 | AssetBuilder 的職責：導入、二進制化 build、catalog 登記、把中間文件轉成遊戲資料（id 化、遊戲格式） | 使用者 12-12（D1 原話）；feature-lines 工具線 | 第 4.1 節、Q-AB-3 |
| P4 | Tool 和 Game 只用資料形式交接，Game 不靠 Tool 也能動；Product 刪一個，其他照成立 | AGENTS §1-7、§1-8 | 第 4.2 節、Q-AB-1 |
| P5 | Engine 不承擔工具職能；工具經資料契約交接、自己持有知識＋對齊測試 | 使用者（記憶 `engine-not-tool-duties`；工具宣告 P6） | 第 4.3、4.11 節 |
| P6 | catalog 是 asset 擁有的 Data Contract；手寫、Script、工具寫的一樣有效；asset 函式庫提供讀、寫、驗證，工具的登記政策歸工具 | AS-12（使用者 2026-11-23 合併前核准） | 第 4.6 節 |
| P7 | 組裝時的處理（一個來源檔→處理器→部署在同一路徑）已在 #399；處理器由擁有格式的單位登記 | AS-14、AP-B（使用者 2026-11-30） | 第 4.1、4.12 節 |
| P8 | 工具的對齊測試可以連結格式 owner（遊戲）的函式庫，只在那個遊戲被選進建置時建 | 使用者 12-12 對 #502 Q2 選 A（前提後來因修訂 2 移走，模式本身沒被否決）；主會話 12-12 判不違反 §1-7 | 第 4.11 節 |
| P9 | 遊戲的資料格式不在這張卡改；發現不夠用就停下回報 | 主會話 brief | 第 7 節停止條件 |

---

## 3. 別家怎麼做（原始碼；`~/Code/GitHome`）

| | Godot（`godot`） | Bevy（`bevy`） | Unity |
|---|---|---|---|
| 匯入的單位 | `ResourceImporter::import(source, save_path, options, r_platform_variants, r_gen_files…)`（`core/io/resource_importer.h:157`）；**一個來源可產生多個檔**（`r_gen_files`） | `Process::process(context, settings, writer)`：一個來源寫**一個** writer，回輸出 loader 的 settings（`crates/bevy_asset/src/processor/process.rs:31-49`） | `ScriptedImporter.OnImportAsset(ctx)`；一個來源可寫多個 artifact（`Unity.Scenes.Editor/SubSceneImporter.cs:18-20`、`:76`、`:94` 的 `GetOutputArtifactFilePath`） |
| 一對多的例子 | CSV 翻譯：一份 CSV → 每個語系一個 `.translation`，**寫在來源旁邊、專案樹裡**（`editor/import/resource_importer_csv_translation.cpp:252-263`），id 由來源 uid 與語系算出 | 沒有（子資產用 label 掛在同一個輸出裡） | SubScene：一個場景 → 每個 section 一個 artifact |
| 記錄「產生了哪些」 | `.import`（進版本控制）的 `[remap]` 與 `[deps]` 的 `dest_files`（`editor/file_system/editor_file_system.cpp:2688-2729`）；輸出的 md5 變了就重匯入（`:741-745`） | `.meta` 的 `ProcessedInfo`（雜湊＋處理依賴，`crates/bevy_asset/src/meta.rs:94-101`） | `.meta`＋Library 的 artifact 資料庫（閉源） |
| 來源要怎麼處理由誰說 | `.import` 的 `importer=` 與 `[params]` | `.meta` 的 `AssetAction::{Load, Process, Ignore}`（`meta.rs:70-86`） | `.meta` 的 importer 設定 |
| 產物放哪 | 一般在 `.godot/imported/`（不進版本控制）；一對多的 CSV 例外，寫在專案樹 | `imported_assets/Default`（`crates/bevy_asset/src/lib.rs:351`，不進版本控制） | `Library/`（不進版本控制） |
| 匯入程式是誰的 | 引擎或專案的 `EditorImportPlugin`（只在編輯器） | 擁有那個 asset 型別的 plugin | 專案的 Editor 組件（可直接引用 runtime 型別） |
| 引用怎麼換 | 載入時經 `.import` 把來源路徑轉到產物 | 作者照來源路徑載入 | GUID |

- Unity 的 `AssetDatabase`、`AssetPostprocessor` 本身在 `UnityEditor` 裡、閉源，讀不到；上表 Unity 欄只有鏡像的 Entities（`com.unity.entities`）看得到的部分：`ScriptedImporter` 的版本號寫在屬性裡（`SubSceneImporter.cs:18`）、`ctx.DependsOnSourceAsset` 宣告來源依賴（`Unity.Scenes.Editor.Tests/TestImporterWithSourceDependency.cs`）。
- **三家共通**：作者只碰來源；「怎麼處理」記在來源旁的設定；產物是匯入的結果，作者不直接改；以雜湊判斷要不要重做。
- **GYO 的 asset 已經有 Bevy 式的「以路徑引用」**：`ResolveReferencePath` 照引用它的檔所在的資料夾解析、不能超出內容根（`engine/modules/asset/include/engine/asset/ContentPath.hpp:34-41`），`ContentPathIndex::IdsAt` 把內容路徑反查成 id，沒有是 `UnlistedReference`、多個是 `AmbiguousReference`（`LoadContext.hpp:24-28`、`:70-76`）。AssetBuilder 的「路徑換 id」沿用這兩個，不另寫一份（第 4.7 節）。
- **#399 已經照 Bevy／Godot 做了「一個來源檔→一個部署檔」**（`asset-processing-declaration.zh-Hant.md` 第 2 節）。這張卡缺的是三家都有、#399 沒有的那一塊：**一個來源產生多個遊戲資料、而且要 id**（Godot 的 CSV、Unity 的 SubScene）。

**能沿用多少、要改裝多少**（卡片判）：

| 取 | 不取 | 理由 |
|---|---|---|
| 「怎麼處理」記在一份設定裡（Godot `.import`、Bevy `.meta`）→ 建置清單 `asset_build.json`（第 4.4 節） | 每個來源一個旁檔 | catalog 已是「每個內容根一份清單」的形；中間文件的數量少（一把武器一份、整個物品庫一份），一份清單好審查。旁檔在檔多時才划算（RC-AB2） |
| 記錄產生了哪些（Godot `dest_files`）→ 清單裡的 `outputs` | 輸出的 md5 記錄 | 判「過時」改成每次重算後比位元組（`check`，第 4.5 節）：中間文件小、重算便宜；省掉一份要維護的雜湊紀錄 |
| 一對多寫在來源旁、進版本控制（Godot CSV 的做法） | Godot／Bevy／Unity 的「產物放快取、不進版本控制」 | §1-7：Game 不靠 Tool 也能動。產物不進 repo，遊戲（含它的測試）就得先跑 AssetBuilder（Q-AB-1） |
| 匯入程式持有輸出格式的知識（三家都是匯入程式直接用 runtime 型別） | 匯入程式連結 runtime（遊戲）的程式 | §1-7 與 P5：工具自己持有知識，只有對齊測試連遊戲（第 4.3、4.11 節）。**這是和三家最大的不同**，膠水＝一份重複的遊戲規則＋對齊測試 |

---

## 4. 設計

### 4.1 誰做什麼（和 #399 會不會變成兩套）

| | 工具（model_viewer、物品編輯器、audio_editor…） | **AssetBuilder** | 組裝（#399） | 遊戲 |
|---|---|---|---|---|
| 讀 | 自己的檔、作者選的檔 | 中間文件、catalog、被引用的檔（FBX、WAV）、遊戲的設定檔（例 `audio/sfx.json`） | 來源 catalog、來源檔 | 部署的 catalog 與檔 |
| 寫 | 自己的輸出（中間文件、剪好的 WAV） | 遊戲資料（在內容根、進 repo）、來源 catalog | stage（建置目錄，不進 repo） | — |
| 什麼時候 | 作者編輯時 | 作者執行命令時（不在建置裡） | 每次建置 | 執行期 |
| 一次處理 | 一份文件 | 一份中間文件 → 多份遊戲資料＋多個 catalog 項目 | 一個 catalog 項目的來源檔 → 同一路徑的一個部署檔 | — |
| 和平台有關 | 否 | **否** | 是（SPIR-V／DXIL、KTX2） | — |
| 知道 id | 否 | 是（路徑 → id、產生的 id） | 只轉發 id，不產生 | 是 |

- **界線**（卡片判）：要 **id**、要**產生或改 catalog 項目**、**一對多** → AssetBuilder；**一個檔換位元組**、**和平台有關**、**不進 repo** → 組裝的處理器。兩者串起來：AssetBuilder 產生的遊戲資料是一般的 catalog 項目，組裝照它的（type、format）處理或原樣部署（今天的 JSON 都是原樣）；AssetBuilder 登記一個 PNG 時寫的 `settings`（例 cvtt 的 `compress`）就是組裝處理器讀的那一份。
- **不是兩套**：AssetBuilder 不跑處理器、不寫 stage；組裝不讀中間文件、不寫來源 catalog。兩邊都用 asset 的 catalog 規則（AS-12）。
- 什麼時候要越界（RC，第 8 節）：某個轉換要依平台輸出，或要在每次建置重做 → 那個轉換寫成組裝的處理器；組裝的處理要用 id → RC-AP1。

### 4.2 產物進 repo，AssetBuilder 不在建置裡（Q-AB-1，推薦 A）

AssetBuilder 產生的遊戲資料寫在內容根（`assets/<遊戲>/`），**提交進 repo**；建置與遊戲都不呼叫 AssetBuilder。

- 遊戲、它的測試、Match 與 Client 都照舊讀 `assets/<遊戲>/` 的檔，刪掉 `tools/` 照樣建得起來、跑得起來（§1-7）。
- 代價：同一份資料在 repo 裡有來源（中間文件）與產物兩份，手改產物或改了中間文件忘了 `build`，兩份就對不上。緩解只有三樣：清單寫明哪些檔是產生的、`check` 命令說出哪裡不一致（例 2）、PR 審查。**不在建置或 CI 跑 `check`**：那是擋誤用的守衛（AGENTS §3），也會讓建置呼叫 AssetBuilder（違反 AB-DI1）。不一致反覆發生時看 RC-AB1。
- 規則的 digest（`ContentHash`）照部署的位元組算，不變。

比過的見第 11 節 Q-AB-1。

### 4.3 轉換的知識放在 AssetBuilder（卡片判，第 11 節 Q-AB-1 的一部分）

中間文件 → 遊戲資料的對應、遊戲的規則檢查（第 4.7、4.8 節的右欄）寫在 AssetBuilder 裡。**轉換器以（中間文件的 `schema`＋`version`，每個輸出的格式名＋版本）選**：輸出格式是某個遊戲的（例：`gyo.event_sounds` v2 的值域與 group 規則是 `object_fps_pvp` 的，`SoundCues.cpp:27` 的 `kEventSoundsVersion`），第二個遊戲拿同一種中間文件、要不同的輸出格式時，加一個轉換器就好，不必動既有的。清單的每個輸出寫明它的格式與版本（第 4.4 節）；沒有那個組合的轉換器 → 拒絕。轉換器不連結遊戲的程式；它和遊戲規則一致，由只在選了遊戲時才建的對齊測試保證（第 4.11 節）。

- **工具帶著產品的知識**：AssetBuilder 是 release 的工具，裡面會有 `object_fps_pvp` 專屬的轉換器（輸出格式、值域）。這是「工具自己持有知識」（P5）的直接後果；Engine 不帶（§1-6 只管 Engine）。代價與另一條路（轉換器由遊戲提供）見 Q-AB-1 的 C 與 RC-AB4。

- 刪掉 `object_fps_pvp`：AssetBuilder 照樣建得起來、它的單元測試照樣過（用自己的 fixture）；對齊測試不建（§1-8）。
- 轉換器裡的遊戲慣例（例：物品的輸出路徑 `items/<id>/item.json`、group 從哪個檔讀）**不寫死在程式**，寫在建置清單的參數裡（第 4.4 節）；程式只持有遊戲格式本身（欄位、值域）。

### 4.4 建置清單 `gyo.asset_build` v1（新格式，上段；owner＝AssetBuilder）

每個內容根一份，檔名 `asset_build.json`，放在 `content.json` 旁邊。**不列在 catalog**，所以組裝不部署、打包不帶（`build/assemble_runtime.py:86-96` 只部署 catalog 列的檔）。

```json
{
  "schema": "gyo.asset_build",
  "version": 1,
  "builds": [
    {
      "source": "weapons/nailer_v2/viewmodel/viewmodel.model_events.json",
      "outputs": {
        "anim_events": { "id": "object_fps_pvp.anim_events.nailer_v2.viewmodel", "path": "weapons/nailer_v2/viewmodel/viewmodel.anim_events.json",
                         "format": "gyo.anim_events", "version": 2 },
        "event_sounds": { "id": "object_fps_pvp.event_sounds.nailer_v2.viewmodel", "path": "weapons/nailer_v2/viewmodel/viewmodel.event_sounds.json",
                          "format": "gyo.event_sounds", "version": 2 }
      },
      "params": { "sound_settings": "audio/sfx.json" }
    }
  ]
}
```

| 欄位 | 規則 |
|---|---|
| `schema`、`version` | `"gyo.asset_build"`、整數 1；別的拒絕 |
| `builds[]` | 陣列；`source` 不重複 |
| `source` | 內容路徑（asset 的 `IsRelativeContentPath`） |
| `outputs` | 物件；鍵是轉換器定的角色（`model_events`：`anim_events`、`event_sounds`；`item_db`：AB-items 定），每個角色 `{id, path, format, version}` 都必填；id 合 asset 的 id 規則；所有 `builds` 的輸出路徑、id 彼此不重複，也不能是任何 `source`。轉換器照（`source` 文件的 `schema`＋`version`，各輸出的 `format`＋`version`）選，沒有那個組合 → 拒絕（第 4.3 節） |
| `params` | 物件；鍵由轉換器定；轉換器不認得的鍵拒絕 |
| 不認得的欄位 | 拒絕（加欄位就升版本；和兩份中間文件同一條） |

- **和 catalog 的關係**（卡片判，AS-12：catalog 是 id↔path 的契約）：清單的 `{id, path}` 只是「這一筆要產生哪個 id、寫在哪」的宣告，`build` 拿它和 catalog 對：兩邊都沒有 → 登記；catalog 裡那個 id 就指著那個路徑 → 不動；**catalog 裡那個 id 指著別的路徑，或那個路徑屬別的 id → 拒絕**，說出兩邊各寫什麼，不悄悄改 catalog（改了會留下沒人指的舊檔）。作者要搬路徑或改 id，先改 catalog（手改或 `import`），再改清單。
- 誰寫：AB-core 由作者手寫（例子就是全部）；之後要不要加「新增一筆」的命令，看用量（第 12 節）。
- 一對多且數量跟著內容變的（物品：一筆紀錄一份 `item.json`），`outputs` 用 `{id}` 樣板寫路徑與 id（例 `items/{id}/item.json`、`object_fps_pvp.item.{id}`），細節在 AB-items 的子宣告定。

### 4.5 命令（經 `shell` 的操作表；CLI 先，沒有視窗）

照 #497 的形：每個操作登記一次（名、參數、回傳 `Result`），CLI 與測試都經它；之後接 MCP 也是同一張表。

| 操作 | CLI | 做什麼 |
|---|---|---|
| `asset.import` | `import --content <根> --file <檔> --path <內容路徑> --id <id> --type <type> [--catalog <catalog>] [--settings <JSON>]` | 把檔複製到內容根的那個路徑（已經在那裡就不複製），登記或更新那個 id（第 4.6 節） |
| `asset.build` | `build --content <根> [--source <內容路徑>]` | 清單的每一筆（或那一筆）：讀中間文件 → 檢查 → 換 id → 產生遊戲資料 → 寫檔與 catalog |
| `asset.check` | `check --content <根> [--source <內容路徑>]` | 同 `build` 但不寫：列出哪些輸出和重算的不同、哪些 catalog 項目缺或指錯；有就回非 0 |

- **全部先算、再寫**（卡片判）：`build` 先把清單裡每一筆算完、所有檢查過，才開始寫；任何一筆不過就什麼都不寫，說出哪份文件、哪個欄位、為什麼（同 #399 的「全部成功才寫 stage」）。寫的順序是遊戲資料、然後 catalog（同 audio_editor `ExportSound` 今天的順序，`tools/audio_editor/src/SoundExport.cpp:111-120`），每個檔原子替換；寫完用 asset 的 `ReadContent` 讀回，必須等於預期。整批不是一次換（同 #399，跨檔沒有交易）：**檢查不過**時什麼都不寫；**寫入中途的 I/O 失敗**會留下已寫的部分，說出已寫了哪些，再跑一次 `build` 會補齊（AB-DI3 照這個分法寫）。
- 位元組相同的檔不重寫（同 #399 的 stage）。
- 結束碼照 audio_editor（0 成功／2 用法錯／3 讀寫失敗／4 拒絕；`check` 有不一致回 4）。

### 4.6 catalog 的寫入（audio_editor 的登記搬過來）

`tools/audio_editor` 的登記（`Registration.hpp/.cpp`：`PlanRegistration`、`PlannedCatalog`、`EditCatalogText`）**整份搬到 AssetBuilder**（`git mv`，保留歷史），測試 `RegistrationTests.cpp` 一起搬；`tests/audio_editor/mutations.json` 裡和登記、匯出有關的 13 個突變，11 個跟著搬、2 個留在 audio_editor（第 6 節）。

- 規則照舊（id 已屬別的型別、路徑已被別的 id 用、指定的 catalog 不是那個 id 所在的 → 拒絕）。~~#428 Q4＝A：只插入或改那一行，其他位元組照作者寫的~~：**修訂 5 推翻**，改成 asset 的 `WriteCatalog` 整份寫回（第 18 節）。
- 加的：一次編輯多個項目（`build` 一次登記兩個或更多輸出）；`import` 的 `--settings`（新項目寫、既有項目照給的換）。
- `import` 對有 Engine loader 可查的型別**照遊戲的讀法查檔**：`sound` 用 `GYO::Audio` 的 `WavLoader`（48 kHz PCM16）、`model` 用 `GYO::Model` 的 `FbxLoader`（照給的 `settings` 讀得開）；查不過就拒絕、什麼都不寫。其他型別（`text`、`image`…）只照 catalog 規則登記，不查內容（卡片判：AB-core 只帶 `build` 本來就要連的兩個 Module，不為了 `import` 多連；要加時看用量）。
- 不加的（AB-core）：拿掉項目（AB-items 刪物品時才需要，那時加）。
- **AssetBuilder 自己不推型別**：`--type` 必填。`build` 產生的遊戲資料一律登記成 `text`（遊戲以 `Text` 讀這些 JSON，catalog 現況如此）。轉換器要求被引用的檔是某個型別（`model`、`sound`），查的是 catalog 已登記的型別，不從副檔名猜。

### 4.7 `gyo.model_events` → `gyo.anim_events` v2＋`gyo.event_sounds` v2（AB-core）

對應表照 T3 第 7.7.3 節（owner＝model_viewer；以 #501 的那一節為準，下面是 `23b6c23c3` 的抄本；T3 修訂 4 的對齊見第 15 節）：

| 中間文件 | 遊戲資料 |
|---|---|
| `schema`、`version` | 輸出 `gyo.anim_events` v2 與 `gyo.event_sounds` v2 各一份；路徑與 id 照清單的 `outputs` |
| `preview_mesh` | 不對應，忽略 |
| `clips[]`（順序原樣） | `anim_events.clips[]` |
| `clips[].model`（相對於文件的路徑） | `model_asset_id`：asset 的 `ResolveReferencePath`（以中間文件的內容路徑為 parent）→ `ContentPathIndex::IdsAt` → 恰好一個 id，型別要是 `model` |
| `clips[].clip`、`events[]` | 原樣；`seconds` 照 double 寫 |
| `sounds`（鍵原樣） | `event_sounds.events` |
| `sounds.*.sound` | `sound_asset_id`：同上，型別要是 `sound` |
| `sounds.*.sync_seconds`、`gain`、`group` | 原樣；省略的 `sync_seconds` 照樣省略 |
| （無） | `event_sounds.animation_events_asset_id` ＝ 清單 `outputs.anim_events.id` |

檢查（T3 第 7.7.4 節的右欄；左欄 AssetBuilder 讀文件時同樣查）：

| 檢查 | 做法 | 遊戲的出處 |
|---|---|---|
| 引用解析得了、檔在、已登記、型別對；沒登記（`UnlistedReference`）或同一個路徑被兩個 id 登記（`AmbiguousReference`）→ 拒絕（不猜） | **沿用** asset 的 `ResolveReferencePath` 與 `ContentPathIndex` 的語意（第 3 節）：AssetBuilder 只在讀到的 catalog 上建一個 `IdsAt` 的實作；解析規則（相對於文件、不出內容根、`\` 拒絕）不另寫 | `ClientWorld.cpp:4026-4079` 以 id 載入 |
| 模型開得了、clip 在模型裡、事件在 clip 長度內 | 連 `GYO::Model` 的 `FbxLoader`，照 catalog 項目的 `settings` 讀 | — |
| 聲音檔是遊戲的格式（48 kHz PCM16） | 連 `GYO::Audio` 的 `WavLoader`（audio_editor 已連） | `WavLoader` |
| `gain` 在 [0, 4] | | `SoundCues.cpp:144` |
| `group` 必填，**而且是 `params.sound_settings` 那個檔的 `groups` 裡有的**（M-3 的答：查；遊戲遇到不在的 group 會拒絕那個事件聲音） | 讀那個檔的 `groups` 鍵。遊戲把這個檔寫死成 `audio/sfx.json`（`ClientWorld.cpp:4252`）；參數寫成別的檔是清單的設定錯誤，AssetBuilder 會照錯的檔查——清單的參數是作者的資料，AssetBuilder 不知道遊戲寫死了什麼（卡片判：不為此在 AssetBuilder 寫死遊戲的路徑，L-3） | `SoundCues.cpp:36-40`、`:145`；`ClientWorld.cpp:4252` |
| 省略的 `group` 拒絕，**不補預設**（卡片判：補值等於工具替遊戲定 group） | | 同上 |
| 事件名的長度與字元集 | **不查**（卡片判：遊戲不查；AssetBuilder 只對齊遊戲的規則，不比遊戲嚴） | — |

- 輸出的排版：一個頂層成員一行、一個事件一行（出貨檔的排版，`viewmodel.anim_events.json`、`viewmodel.event_sounds.json`）。**數字照中間文件裡的原文寫**，不重新格式化（`json` Module 的 `Writer::WriteValue` 照原文字寫數字；例：中間文件寫 `1.0` 就輸出 `1.0`）。所以產物和出貨檔逐位元組相不相同，取決於中間文件裡數字怎麼寫（那是 model_viewer 的排版）；AB-adopt 照實量、照實記，**判定以遊戲讀出的值為準**，不以位元組為準。

### 4.8 `gyo.item_db` → `items.json` v1＋`item.json` v4（AB-items，等 #502 修訂 2 核准）

對應表與檢查照 #502 第 16.3、16.4 節（**修訂 2 未核准，格式可能變**；核准後以 #502 那兩節為準，AB-items 的子宣告從那裡抄）。現在先定 AssetBuilder 這邊的形：

- 一份文件 → `items.json` 一份＋每筆紀錄一份 `item.json`；清單 `outputs` 用 `{id}` 樣板（第 4.4 節）。
- 中間文件拿掉的紀錄：AssetBuilder 刪那個輸出檔、拿掉它的 catalog 項目——**只刪清單記錄為「這一筆產生的」**（Godot `dest_files` 的做法），不靠 id 樣板去猜哪些是它產生的。記錄放在清單裡還是別處，子宣告定。
- 遊戲規則（`ItemDefinition.cpp`、`PvpWorld.cpp:1859-1882` 的跨檔規則）的檢查在 AssetBuilder；`weapons.json`、角色檔的路徑寫在清單的 `params`。
- 對齊測試用遊戲的 `ParseItem`／`ParseItemLook` 讀回（第 4.11 節）；#502 的 IE-6′ 證據在這時接手成測試（#502 F-8）。

### 4.9 中間文件放哪（#502 F-9、T3 第 7.7.3 節「放在哪裡」；Q-AB-2，推薦 A）

**A：放在它產生的遊戲資料旁邊**（`assets/<遊戲>/…`，例 `weapons/nailer_v2/viewmodel/viewmodel.model_events.json`、`items/items.item_db.json`）。

- 引用的 FBX、WAV 本來就在附近，相對路徑短；Godot CSV 的翻譯檔也寫在來源旁邊（第 3 節）。
- 不進包：只有 catalog 列的檔部署（第 4.4 節）。內容根今天已有 3 個不在 catalog 的檔（`LICENSES/` 兩份、`maps/.gitattributes`），不是新例。
- AssetBuilder 只照清單的 `source` 找中間文件，不掃資料夾；所以放在哪都讀得到，這一題定的是 **repo 的慣例**。
- #502 F-9 擔心的「兩個出處」：清單記了哪些檔是產生的，`check` 抓手改；AB-adopt 之前不在 `assets/` 放中間文件（#502 已這樣寫）。

比過的見第 11 節 Q-AB-2。

### 4.10 audio_editor 的寫 catalog：搬過去（卡片判）

D1 給了兩個方向（搬過去／拿掉）。判：**登記的程式搬到 AssetBuilder**（第 4.6 節），**audio_editor 不再寫內容根與 catalog**。

| audio_editor 今天 | 之後 |
|---|---|
| `convert <src> --content <根> --id <id> --path <內容路徑> [--catalog]`：寫進內容根並登記 | `convert <src> --output <檔>`：只寫剪好的 WAV（48 kHz PCM16）到作者給的檔 |
| GUI「Export and register」：內容根、catalog、id、路徑 | GUI「Export」：選輸出的檔（檔案對話框） |
| 專案檔 v2：`source`、`content`、`catalog`、`id`、`path`、trim、gain | 專案檔 v3：`source`、`output`、trim、gain。讀到 v2：`output`＝`content` 接 `path`，丟掉 `catalog`、`id`，告訴作者一次；存時寫 v3（卡片判：作者手上的 v2 專案檔不必重做；Godot `handle_compatibility_options` 的想法，`core/io/resource_importer.h:154`） |
| `ExportSound` 拒絕覆寫來源、catalog、別的已登記的檔 | 拒絕覆寫來源；「別的資產的檔」不再知道（不讀 catalog），由 `import` 查 |

- 理由：登記的程式已經有測試與突變守著、照 asset 的規則寫，AssetBuilder 需要的正是它；拿掉再重寫一份是浪費。
- 進遊戲的路從「一步」變「兩步」（audio_editor 的 Export ＋ AssetBuilder 的 `import`），這是 D1「工具只管自己的輸入輸出」的代價；README 兩邊各寫一句。
- `config/tools.csv` 的 audio_editor 說明改掉「and sound registration」。

### 4.11 對齊測試（#502 F-6′）

**判：連遊戲的函式庫，只在選了那個遊戲時建**（P8 的模式；卡片判）。

- `tests/asset_builder/` 的對齊 target 只在 `object_fps_pvp` 在 `GYO_ACTIVE_GAMES` 時建，連 `object_fps_pvp_logic`（`games/object_fps_pvp/CMakeLists.txt:32`；`SoundCues.cpp`、`ItemDefinition.cpp` 都在這個函式庫，`:47`、`:56`，它只連 `GYO::Math`、`GYO::Json`）。AssetBuilder 本身不連（§1-7）。寫法照 #502 `eda3cbb8e` 的 `tests/item_editor/CMakeLists.txt`。
- **L1 會不會建到**：L1 用 `ci-*` preset，`GYO_GAMES`、`GYO_TOOLS` 都是 `AUTO`（`CMakePresets.json:20`、`:39`；`.github/workflows/cross-platform.yml:119`）。`AUTO` 只帶 `config/tools.csv` 裡 `default=true` 的工具，所以 AssetBuilder 那一列寫 `default=true`；這樣 L1 同時有遊戲與 AssetBuilder，對齊 target 在三平台都建、都跑。
- AB-core 的對齊：(a) T3 的 nailer_v2 改寫例（從 #501 的 fixture 複製、註明來源）對一份複製的內容根 `build`，產生的 `event_sounds` 每個事件用遊戲的 `ParseEventSound` 讀，等於出貨檔讀出的；`anim_events` 遊戲的讀法寫在 `ClientWorld.cpp` 裡、不是可呼叫的函式（T3 第 5.3 節），所以比的是和出貨檔讀成 JSON 後相等。(b) 反向：AssetBuilder 拒絕的每一種遊戲規則（`gain` 超過 4、`group` 不在），把那個值強行寫進 `event_sounds`，遊戲的 `ParseEventSound` 也拒。
- **登不登記到 `docs/cross-component-rules.md`**：判**不登記**。那一頁收的是「Engine 或 plugins 契約直接推出、多個組件要遵守的規則」（該頁開頭），這條是工具與遊戲之間的建置與測試慣例，不是 Engine 契約的後果。建議寫在 AssetBuilder 的架構頁（AB-core 合併時新增，第 5 節）；工具宣告 P6 的條款照主會話 12-12「先不寫」。圖書管理員若判要登記，照他的判。

### 4.12 「二進制化」（Q-AB-3，推薦 D）

使用者的原話是「這個工具提供導入和資產的二進制化builder（現在還沒有）」：二進制化是**指給 AssetBuilder 的功能**，「現在還沒有」說的是 AssetBuilder 這個工具還不存在。今天的事實：把來源轉成執行期格式（shader → SPIR-V／DXIL、PNG → KTX2）的機制已在 #399 的組裝（AS-14），和平台有關、每次建置做，處理器由擁有格式的單位登記（AP-B）；作者要觸發它只能跑建置的內容目標（`gyo_<產品>--content`，`asset.zh-Hant.md` 第 10 節）。

**推薦 D：AssetBuilder 當作者的入口，驅動同一個組裝**——加一個 `bake` 操作，在已設定的建置目錄跑那個產品的內容目標，回報每一項是處理、原樣部署還是命中快取、失敗在哪一項。轉換本身仍是組裝與處理器的，**不另做一套**（AB-DI5）；AssetBuilder 給的是「導入、轉成遊戲資料、二進制化」都從同一個工具進。代價：`bake` 要一個設定好的建置目錄（處理器是建置出來的程式），AssetBuilder 要知道內容目標的名字（建置層的慣例，寫在清單的參數或命令列，不寫死）。這是 AB-core 之後的一批（AB-bake），不在第一批。

其他讀法見第 11 節 Q-AB-3（A：不做、只寫對 `settings`；B：二進位封包；C：JSON 轉二進位格式）。B、C 是新功能、會改部署與 asset 的讀法，這張卡不做，另開卡（第 12 節）。

### 4.13 T4 ui_editor 容得下

不替 T4 定（使用者沒說 ui_editor 也走中間文件）。這個設計對 T4 需要的只有：轉換器以（中間文件的格式、輸出的格式）選、清單的 `outputs` 角色由轉換器定——加一種中間文件＝加一個轉換器與它的清單寫法，清單格式、`build`、`check`、catalog 寫入都不動。ui_editor 若直接讀寫遊戲的 UI 檔、不經 AssetBuilder，這裡也不必改。

---

## 5. 分批

```text
v8-arch-gyo2-asset-builder
├─ AB-core  Opus／high｜工具骨架、catalog 登記搬家、import、建置清單、build／check、model_events 轉換、audio_editor 拿掉登記   ← 已合併（#508）
├─ AB-case-voxel Opus／high｜OS 層實際檔名、CaseMismatch、引用一起 import、拿掉 voxel.catalog（工具交互模式 A）        ← 已合併（#513）
├─ AB-items Opus／high｜item_db 轉換（輸出的刪除、ParseItem 對齊）                                                         ← 已合併（#522 `417439b37`）＋ 當初子宣告交核對（asset-builder-items-declaration）
├─ AB-adopt Opus／high｜把出貨資料改成「中間文件＋清單＋產物」                                                              ← #501、#502 合併後
└─ AB-bake  Opus／high｜bake：驅動組裝的內容目標（Q-AB-3 選 D 時）                                                         ← 已合併（#515）
```

| 批 | 範圍 | 上段／下段 | 實作／設計審查／純淨 Code Review | PR |
|---|---|---|---|---|
| AB-core | 第 4.4～4.7、4.10、4.11 節；架構頁 `asset-builder.zh-Hant.md`（新，DI 與 RC）；dev_log | **上段**：新資料格式（`gyo.asset_build`）、catalog 寫入規則、Tool↔Game 的資料契約 | Opus／high；Opus／high；**Fable／high**（`.claude/agents/pure-code-reviewer.md`） | 這張卡的 PR（宣告＋AB-core） |
| AB-items | 第 4.8 節 | 上段（同上，加刪除 catalog 項目） | 同上 | 另一個 PR（#502 修訂 2 核准後先交子宣告與重估） |
| AB-adopt | nailer_v2、patchwood_ak 的 `model_events`、物品的 `item_db` 放進 `assets/object_fps_pvp/`（Q-AB-2 的位置）、清單、`build`、遊戲讀出相同（建置與 CI 不跑 `check`，第 4.2 節） | 上段：改出貨資料的出處 | 同上 | 和 AB-items 同一個 PR（`fewer-prs`） |
| AB-bake | 第 4.12 節 D | 下段（不改契約，呼叫既有的內容目標）；拿不準時依 navigator 算上段 | 同上 | 另一個 PR 或併 AB-items 那個，子宣告時定 |

- AB-core 的工具：`tools/asset_builder/`，執行檔 `gyo_asset_builder`，只有 `cli` 變體；`config/tools.csv` 加一列，`enabled=true`、`default=true`（L1 的 `AUTO` 才建得到，第 4.11 節）、`release=true`（卡片判：照 #428 Q3＝A「工具都 release」；只有命令列，沒有 SDL／ImGui 要打包）。
- AB-core 不碰 `assets/`（不放中間文件、不放清單）：測試用自己的 fixture 內容根。

---

## 6. 判定、測試、突變（AB-core）

| # | 判定 | 怎麼量 |
|---|---|---|
| AB-1 | 清單：第 4.4 節每條拒絕都拒、說出哪一筆哪個欄位；合規的讀得進 | 單元測試 |
| AB-2 | `import`：複製並登記；檔已在那個路徑時不複製；覆寫來源、`content.json`、catalog、別的已登記的檔 → 拒絕、什麼都不寫；`sound` 不是 48 kHz PCM16、`model` 照 `settings` 開不了 → 拒絕、什麼都不寫 | 單元測試（`ExportTests` 的同類案例搬過來改寫） |
| AB-3 | 登記：搬過來的 `RegistrationTests` 全過；一次編輯多個項目時，其他位元組照原樣 | 單元測試 |
| AB-4 | `build`：model_events 改寫例 → 兩份輸出逐欄等於第 4.7 節的對應；catalog 缺的輸出項目登記成 `text` | 單元測試 |
| AB-5 | `build` 的每條拒絕（第 4.7 節檢查表每一列；第 4.4 節「清單和 catalog 對不上」兩種）都拒，**而且任何一筆拒絕時磁碟上的檔與 catalog 位元組不變**（全部先算、再寫） | 單元測試 |
| AB-6 | `check`：一致時回 0；改一個輸出的一個值、刪一個 catalog 項目、改中間文件，各回 4 並說出哪個檔 | 單元測試 |
| AB-7 | 對齊：第 4.11 節 (a)(b) | 條件式 target `gyo_asset_builder.alignment` |
| AB-8 | audio_editor：`convert --output` 只寫那個檔（內容根與 catalog 位元組不變）；讀 v2 專案檔得到第 4.10 節的 v3；既有的轉檔、剪裁、增益測試照過 | audio_editor 既有測試改寫 |
| AB-9 | AssetBuilder 不連結任何遊戲；不選遊戲時它與它的單元測試建得起來、全過 | **本機**（L1 的 preset 都選了遊戲，沒有這種建置）：`cmake --preset dev -DGYO_GAMES= -DGYO_TOOLS=asset_builder -DBUILD_TESTING=ON`（audio_editor README 的同一寫法）＋ ctest，記錄放證據目錄；另用 `-DGYO_GAMES=` 時對齊 target 不存在 |

- **改判定的檢證**：AB-8 改了 audio_editor 的既有判定（「寫進內容根並登記」→「只寫輸出檔」）。守的性質：「工具寫的檔讀得回、別的檔不被碰」；緩的面：audio_editor 不再保證「遊戲載得到」（它不再登記，也不再查內容根）；緩掉的性質由 AssetBuilder 繼續守：`import` 照遊戲的讀法查 `sound` 的格式（AB-2，`WavLoader`）並登記（AB-3）——audio_editor 今天保證的是「它寫的 WAV 是 48 kHz PCM16 而且登記了」，這兩件都移到 `import`。證據：搬家前後 `RegistrationTests` 與搬家突變的結果對照，放 `build/evidence/v8-arch-gyo2-asset-builder/`。
- **突變**（D184 範圍 A）：
  - 搬家：`tools-audio-catalog-reformat`、`-dup-id-accepted`、`-update-drops-fields`、`-new-in-wrong-catalog`、`-type-change-accepted`、`-shared-path-accepted`、`-other-catalog-accepted`、`-id-form`、`-crlf-ignored`（`Registration.cpp`）與 `-overwrite-catalog`、`-overwrite-other-asset`（`SoundExport.cpp` → `import`）改名 `tools-ab-…`、改 `file`，重跑一次；`-overwrite-source`、`-not-wav-accepted` 留在 audio_editor，改寫後重跑（登記與匯出相關共 13 個：搬 11、留 2）。
  - 第 6 步拿掉內容根後 `find` 落在被刪或改寫的程式的 4 個：`tools-audio-project-in-content`（專案存進內容根；v3 沒有內容根 → **撤掉**）、`tools-audio-project-version`（改成 v3 與讀 v2 的版本判斷 → **改寫後重跑**）、`tools-audio-open-project-rewrites`（開專案時照內容根改寫 → 改成「讀 v2 換成 v3 時標為未存」→ **改寫後重跑**）、`audio-content-root-unread-succeeds`（`SetContentRoot` 拿掉 → **撤掉**）。撤掉的在 `mutations.json` 刪除並在 dev_log 寫理由。
  - 新：`tools-ab-manifest-version`、`-manifest-unknown-field-kept`、`-output-collides`、`-unregistered-ref-accepted`、`-ref-wrong-type`、`-index-not-from-catalog`（反查用的索引不是讀到的 catalog；解析規則沿用 asset，只測接線）、`-manifest-catalog-mismatch-updated`（清單和 catalog 對不上卻改了 catalog）、`-import-format-unchecked`、`-clip-missing-accepted`、`-event-past-clip`、`-sound-format-unchecked`、`-gain-range`、`-group-missing-filled`、`-group-unknown-accepted`、`-partial-write`（拒絕前已寫了一份）、`-catalog-before-outputs`、`-check-stale-passes`、`-anim-id-not-from-manifest`。
  - audio_editor 其餘 30 個突變的 `find` 不在改動範圍，不重跑。

---

## 7. 估時、步驟、停止條件（AB-core）

```text
AB-core
├─ 第 1 步  high｜骨架：tools/asset_builder、project.json、tools.csv、shell 操作表、CLI、README                    3 h
├─ 第 2 步  high｜catalog 登記搬家（git mv、多項目一次編輯、--settings）＋突變搬家                                   2.5 h
├─ 第 3 步  high｜import                                                                                         2 h
├─ 第 4 步  high｜建置清單、build／check 的骨幹（全部先算、依序原子寫、讀回驗證、位元組相同不重寫）                   5 h
├─ 第 5 步  high｜model_events 轉換＋檢查（FbxLoader、WavLoader、sfx.json 的 groups）                              5 h
├─ 第 6 步  high｜audio_editor 拿掉登記（convert、GUI、專案檔 v3＋讀 v2）、〈後續小事〉(3)(4)                       4 h
├─ 第 7 步  high｜對齊 target（條件式、改寫例、雙向拒絕）                                                           2.5 h
└─ 第 8 步  high｜架構頁、突變、設計審查（Opus）、純淨 Code Review（Fable）、修正、L1 三平台、dev_log                6 h
```

- **估時 26～34 h，中間值 30 h**。
- **停止條件**：超過 **45 h**（30 h 的 1.5 倍）或單一問題超過 2 小時；要改 Engine 的公開介面（`asset`、`model`、`audio`、`shell`）才做得到；遊戲的資料格式表達不了第 4.7 節的對應（P9）；T3 的 `gyo.model_events` 在 #501 實作中改了格式 → 照改，影響超過 2 h 就停下回報；要動 `assets/` 才做得到 AB-core 的判定。
- 時間盒子的計時從動工前核准開始；宣告與敵對式檢查不算在內。

---

## 8. Design Invariants 與 Replacement Criteria（草稿；合併前核准時定稿，寫進架構頁）

- **AB-DI1** 遊戲、它的建置與 CI 不呼叫 AssetBuilder；AssetBuilder 的產物是內容根裡一般的檔與 catalog 項目，手寫的同樣有效（AS-12）。
- **AB-DI2** AssetBuilder 不連結任何遊戲；遊戲規則的一致由只在選了遊戲時建的對齊測試保證。
- **AB-DI3** `build` 的檢查有一項不過就什麼都不寫；全部過了才寫，順序是產物、catalog，每個檔原子替換。寫入中途的 I/O 失敗會留下已寫的部分（跨檔沒有交易），回報已寫了哪些，重跑會補齊。
- **AB-DI4** 中間文件的格式歸各工具；AssetBuilder 只讀，自己解析。
- **AB-DI5** 一個檔換位元組、和平台有關的轉換不在 AssetBuilder（歸組裝的處理器，AS-14）；AssetBuilder 最多驅動組裝（AB-bake），不另做一套。
- **AB-DI6** 清單與 catalog 對同一個輸出說法不同時拒絕，不改 catalog 去配合清單（AS-12：catalog 是 id↔path 的契約）。

| # | 條件 | 那時看 |
|---|---|---|
| RC-AB1 | 手改產物或忘了 `build` 造成的不一致反覆發生（審查與 `check` 命令抓不住）；或中間文件多到 repo 的重複成問題 | 產物改成建置時產生（Q-AB-1 的 B）：轉換器變組裝的處理器，要先改 #399 的契約（一對多、id） |
| RC-AB2 | 一個內容根的中間文件多到一份清單難以審查，或同一份清單常有多人衝突 | 清單拆成每個來源一個旁檔（Godot `.import`、Bevy `.meta`） |
| RC-AB3 | 某個轉換要依平台輸出，或重做的成本要進建置的快取 | 那個轉換寫成組裝的處理器（第 4.1 節） |
| RC-AB4 | 轉換器重複的遊戲規則多到對齊測試追不上（每次遊戲改規則都要改兩處） | 轉換器改由遊戲提供（Q-AB-1 的 C），先問使用者 §1-7 的讀法 |

---

## 9. 〈後續小事〉逐列判（`rebuild-batch-plan.zh-Hant.md`，行號照 `b58c44658`）

| 行 | 列 | 判 | 理由 |
|---|---|---|---|
| 344 | ~~catalog 工具~~（D1 改前提）：audio_editor 的寫 catalog 搬過去或拿掉；ui_editor「讀 catalog」T4 問 | **這次做**前半（第 4.10 節：搬過去）；後半不做 | ui_editor 讀不讀 catalog 是 T4 開工前問使用者的（D1「未涵蓋」）；這張卡的設計不需要它（第 4.13 節） |
| 255 | asset 處理 #399（已合併） | **不做**，只寫分工（第 4.1 節） | 那一列的「之後貼圖壓縮、模型轉檔用同一套」照舊歸組裝；AssetBuilder 不另做（Q-AB-3） |
| 277 | asset 在建置側的鏡像（`content_contract.py`）和 C++ 契約不一致（`shader_bundles`） | **不做** | AssetBuilder 是 C++、只用 asset 的 C++ 函式庫讀寫 catalog，不碰 Python 的鏡像；那一列的 owner 是 asset、時機是「搬產品、打包回來前」。另：#399 已把 `shader_bundles` 改成不認得的頂層鍵（`asset.zh-Hant.md` 第 3 節、`tests/common/fixtures/asset_contract/cases.json:15`），這一列可能已經過時——請主會話核對 |
| 185 | shell #497 審查 (3) audio `Editor` 失敗同時寫 `Status()` 又回 `Result`；(4) `set_gain` 超界由 shell 拒收、`set_trim` 超界夾回 | **這次做**（觸發：「下一次動 `tools/audio_editor/src/` 的批」，AB-core 第 6 步會動） | (3) 照 §1-9：錯誤只經 `Result` 回，`Status()` 只顯示最後一次操作的結果、由呼叫端寫（卡片判）；(4) 兩個都拒收（照 shell 宣告的值域），GUI 的滑桿自己夾（卡片判）。約 1 h，已算進第 6 步 |
| 185 | 同列 (1)(2)(6)（voxel）、(5)（shell 內部） | 不做 | 觸發是動 `tools/voxel_map_editor/src/`、`engine/modules/shell/`，AB-core 不動 |
| 184 | shell #497 待開卡 (1) `CallCommandLine`：兩個工具 `Main.cpp` 的 `Command()` 合一 | **不做**，觸發了也不做 | 觸發條件之一「下一次動 `tools/*/src/Main.cpp`」會被 AB-core 碰到（audio_editor 的說明文字）。不做的理由：它要先定結束碼的共用形、改 `engine/modules/shell` 的公開介面，會連帶觸發同列 (3) 與 185 列 (5)（「下一次動 `engine/modules/shell/`」），範圍外擴；而且 model_viewer（#501 未合併）也會有一份，等 #501 合併再一次合四個工具比較乾淨（它的另一個觸發條件「#497 與 #501 都合併後」）。AB-core 的 `Main.cpp` 照 audio_editor 現在的形寫，之後合併是機械的。**請主會話在那一列補：AssetBuilder 是第三份** |

---

## 10. 卡片判（可推翻）

| # | 判了什麼 | 根據 |
|---|---|---|
| L-1 | 建置清單一個內容根一份，不用旁檔 | 第 3 節；RC-AB2 |
| L-2 | `check` 每次重算比位元組，不記雜湊 | 第 3 節 |
| L-3 | 遊戲慣例（輸出路徑、id、設定檔的位置）寫在清單，不寫死 | 第 4.3 節；記憶 `engine-not-rigid-for-authors`、批次表固定項 6「預設值放在資料」 |
| L-4 | `--type` 必填，AssetBuilder 不從副檔名猜型別；產生的 JSON 登記成 `text` | 第 4.6 節 |
| L-5 | 引用沒登記就拒絕，不自動登記（自動登記要 id 的命名規則，待開卡） | 第 4.7 節；第 12 節 |
| L-6 | `group` 查 `sfx.json`；省略不補；事件名不查 | 第 4.7 節（M-3 與 T3 第 7.7.4 節最後一列的答） |
| L-7 | audio_editor 的登記**搬過去**，不是拿掉；專案檔升 v3、讀 v2 | 第 4.10 節 |
| L-8 | 對齊測試連遊戲（條件式）；不登記 CCR | 第 4.11 節 |
| L-9 | AB-core 只有命令列，沒有視窗；`default=true`、`release=true` | 第 5 節 |
| L-11 | 清單與 catalog 對不上就拒絕，不改 catalog | 第 4.4 節；AB-DI6 |
| L-12 | 路徑換 id 沿用 asset 的 `ResolveReferencePath`＋`ContentPathIndex` | 第 3、4.7 節 |
| L-13 | 轉換器以（中間格式、輸出格式）選 | 第 4.3 節 |
| L-14 | `import` 對 `sound`、`model` 照遊戲的讀法查檔 | 第 4.6 節 |
| L-15 | 建置與 CI 不跑 `check` | 第 4.2 節；AGENTS §3 |
| L-16 | 產物的數字照中間文件的原文寫；判定以遊戲讀出的值為準 | 第 4.7 節 |
| L-10 | 〈後續小事〉185 列 (3)(4) 這次做、184 列 (1) 不做 | 第 9 節 |

---

## 11. 待使用者定

### Q-AB-1　AssetBuilder 的產物放哪、轉換的知識在誰手上？——**已定：A**（`v8-arch-gyo2-1212-approve-508-ab-core-start`）

| | **A：產物進 repo，知識在 AssetBuilder（推薦）** | B：建置時產生，轉換器是組裝的處理器 | C：產物進 repo，轉換器由遊戲提供 |
|---|---|---|---|
| 做法 | 作者跑 `build`，產物寫在 `assets/<遊戲>/` 並提交；轉換器在 `tools/asset_builder/` | 中間文件列進 catalog，組裝每次建置把它轉成遊戲資料、寫進 stage；遊戲資料不在 repo | 遊戲提供轉換器（例 `games/object_fps_pvp/` 下的建置期程式，經命令列契約），AssetBuilder 呼叫它 |
| §1-7（Game 不靠 Tool） | 成立：遊戲讀 repo 裡的檔 | 遊戲要靠建置時的轉換器；若轉換器屬 AssetBuilder（Tool）就不成立，屬遊戲才成立 | 成立 |
| 改到的契約 | 新增 `gyo.asset_build`；不改 #399、asset | **改 #399**（處理器一對多、處理器要 catalog 才能換 id、一個來源多個 id）與 **AS-12**（catalog 列著來源裡不存在的產物）。這兩個都是上段的契約變更，#399 自己也改過 AS-12，做得到；但範圍是另一張卡的大小，不是這張卡第一批的 | 新增轉換器的命令列契約；遊戲要讀工具的中間格式 |
| 遊戲規則 | AssetBuilder 一份＋對齊測試 | 轉換器直接用遊戲的函式（若屬遊戲） | 轉換器直接用遊戲的函式，**不重複** |
| 遊戲的測試 | 照舊讀 `assets/` | 讀 `assets/` 的測試都要先組裝 | 照舊 |
| 別家與 GYO 的先例 | Godot CSV 一對多（寫在專案樹） | Godot／Bevy／Unity 的一般做法（產物在快取） | 三家的「匯入程式用 runtime 型別」；**GYO 的 AP-B**「處理器由擁有格式的單位登記」（`asset.zh-Hant.md` AP-B）也是這個方向——擁有輸出格式的遊戲提供轉換 |
| 代價 | repo 裡有來源與產物兩份（`check` 命令與審查抓，不進建置）；規則兩份（對齊測試抓）；AssetBuilder 帶著產品的知識（第 4.3 節） | 範圍最大；遊戲與它的測試都要經組裝 | 遊戲多一種建置期程式；遊戲要讀工具的中間格式（知識方向倒過來：今天是工具知道遊戲的格式）；和 P5「工具自己持有知識」相反 |

推薦 A 的理由：
- A 和 C 都守住 §1-7（遊戲讀 repo 裡的檔）；兩者的分歧在 **P5**：使用者定過「工具自己持有知識＋對齊測試」（記憶 `engine-not-tool-duties`、#502 Q2 A），A 照它，C 和它相反（遊戲要讀工具的格式）。選 C 等於改 P5 的讀法，那是使用者的決定（AGENTS §2-6），所以卡片不自己選 C。
- C 的長處是實在的：規則只有一份（遊戲的）、沒有對齊測試要維護、和三家與 GYO 自己的 AP-B 同方向。AP-B 是 Engine 的 Module／Plugin 登記執行期格式的處理器；套到「遊戲提供工具格式的轉換器」是延伸，不是同一件事。什麼時候該換成 C 寫在 RC-AB4。
- B 是別家最常見的形，但要改 #399 與 AS-12 兩個已核准的契約、遊戲的測試全要經組裝，範圍是另一張卡；什麼時候換成 B 寫在 RC-AB1。

### Q-AB-2　作者的中間文件放在 repo 的哪裡？（#502 F-9）——**已定：A**（同上；T3 第 7.7.3 節「放在哪裡」一併定）

| | **A：放在產物旁邊（`assets/<遊戲>/…`，推薦）** | B：另一棵來源樹（`assets-src/<遊戲>/…`） |
|---|---|---|
| 引用的 FBX、WAV | 就在附近，相對路徑短（`../../../audio/…`） | 跨樹（`../../../../assets/<遊戲>/…`），或把 FBX、WAV 也搬進來源樹（又要改 catalog 的 `path`） |
| 部署 | 不在 catalog，不部署（已有 3 個同類檔） | 不在內容根，不部署 |
| 看得出「這是來源」 | 靠副檔名（`.model_events.json`、`.item_db.json`）與清單 | 一眼看得出 |
| 別家 | Godot（來源與 `.import` 在同一棵樹） | Unity 的 `Assets/` 與 `Library/` 分開（但那是產物分開，不是來源分開） |

推薦 A：AssetBuilder 照清單找、不掃資料夾，兩種都讀得到；A 的引用短、不必搬既有的 FBX、WAV。

### Q-AB-3　「二進制化 builder」指的是什麼？——**已定：D**（同上；AB-bake 排在 AB-core 之後）

使用者原話：「這個工具提供導入和資產的二進制化builder（現在還沒有）」。

- **D（推薦）**：AssetBuilder 當作者的入口，**驅動 #399 的組裝**（`bake`，第 4.12 節）。轉換的機制仍是組裝與處理器，不另做一套；AssetBuilder 給的是單一入口。排在 AB-core 之後（AB-bake）。
- A：AssetBuilder 不提供二進制化，只在登記時寫對 `settings`，作者照舊跑建置的內容目標。最少的事，但和原話「這個工具提供…二進制化」不合。
- B：把內容打成一個二進位封包（pak）。
- C：把 JSON 類的遊戲資料轉成二進位格式。

推薦 D：它照原話讓 AssetBuilder「提供」二進制化，又不產生第二套轉換（#399 已有的處理器、快取、指紋照用）。選 B 或 C：這張卡不做，記進待開卡清單（第 12 節），觸發寫「使用者說開」；它們會改部署或 asset 的讀法，屬上段。

---

## 12. 待開卡清單

（批次表〈後續的觸發與開卡〉第 1、3 項：觸發寫成搜得到的形式。）

| # | 另開卡的項目 | 觸發條件 | 備註 |
|---|---|---|---|
| F-AB1 | AB-items 的子宣告與實作 | #502 修訂 2 的動工前核准（HANDOFF 搜 `v8-arch-gyo2-item-editor` 的核准列） | 這張卡的後續批，不另開卡；列在這裡讓主會話核准 #502 時記得通知這張卡 |
| F-AB2 | AB-adopt | #501 與 #502 都合併、AB-items 完成 | 同上 |
| F-AB3 | AssetBuilder 的視窗（清單編輯、`build` 的結果列表） | 使用者提出 | 沒有可掛的 PR／批次 |
| F-AB4 | 引用沒登記時自動登記（要 id 的命名規則與預設 `settings`，例：只有骨架的動畫模型 `meshes: false`） | 使用者提出，或 AB-adopt 時手動 `import` 的次數成為負擔 | L-5 |
| F-AB5 | Q-AB-3 選 B 或 C 時的二進位封包／二進位資料 | Q-AB-3 的答 | 上段 |
| F-AB8 | AB-bake（Q-AB-3 選 D 時） | AB-core 合併（`v8-arch-gyo2-asset-builder`）且 Q-AB-3＝D | 這張卡的後續批；先交子宣告 |
| F-AB6 | ui_editor（T4）是否經 AssetBuilder | T4 開工前（工具移植宣告第 5.4 節的子批宣告） | 第 4.13 節；不替 T4 定 |
| F-AB7 | 「工具的對齊測試連遊戲的函式庫」寫在哪（AssetBuilder 架構頁、工具宣告 P6，或圖書管理員判要進 CCR） | AB-core 合併（`v8-arch-gyo2-asset-builder`） | 第 4.11 節；原 #502 F-6′ |

---

## 13. 交回主會話的事

主會話 12-12 回覆：第 1 點已補（gyo2 `07a3b8ee9`）；第 2 點核對後確認已解決（`build/content_contract.py:70-78`、`engine/modules/asset/src/Catalog.cpp:19`、`:231-245` 都只讀 `version` 與 `catalogs`），同一 commit 標成已解決；第 3 點核准時通知；第 4 點同意在 AB-core 的 PR 補註。

1. 〈後續小事〉184 列（#497 待開卡 (1)）補「AssetBuilder 是第三份 `Command()`」（第 9 節）。
2. 〈後續小事〉277 列可能已被 #399 解掉（第 9 節），請核對。
3. #502 修訂 2 核准時，請把 AB-items 的觸發通知這張卡（F-AB1）；#501、#502 的對應表若在實作中改了，請那兩張卡同一變更更新它們的對應表（T3 第 7.7.3 節、#502 第 16.3 節已寫明「之後改中間格式的卡同一變更更新對應表」）。
4. AB-core 改了 audio_editor 的對外行為（`convert` 的參數、GUI、專案檔 v3），工具移植宣告第 7.3、7.4 節（T1a、T1b）的描述在 AB-core 的 PR 同一變更補註。

---

## 14. 修訂 1：敵對式檢查的處理（2026-12-12）

檢查者 Opus／high，只給宣告（`9e0f33f13`）與使用者原話。12 項：blocker 0、should 9、nit 3；全部處理，沒有不採用的。

| # | 嚴重度 | 指出的 | 處理 |
|---|---|---|---|
| 1 | should | Q-AB-3 的推薦 A 等於 AssetBuilder 不做使用者指給它的二進制化；漏了「AssetBuilder 驅動 #399」的選項 | 加 D 並改推薦 D（第 4.12 節、Q-AB-3）；加 AB-bake 批與 F-AB8 |
| 2 | should | 把 `check` 放進建置的 ctest 是擋誤用的守衛（AGENTS §3），也和例 2、DI1 矛盾 | 拿掉 ctest；建置與 CI 不跑 `check`（例 2、第 4.2 節、AB-adopt、AB-DI1、RC-AB1、L-15） |
| 3 | should | Engine 已有 `ResolveReferencePath` 與 `ContentPathIndex`，宣告重寫一份 | 沿用兩者（第 3 節、第 4.7 節、L-12）；突變刪 `-path-from-root`、`-ref-ambiguous-guessed`，改只測接線的 `-index-not-from-catalog` |
| 4 | should | 清單的 `{id, path}` 和 catalog 是兩個出處，不一致時沒定 | 不一致就拒絕、不改 catalog（第 4.4 節、AB-DI6、L-11、AB-5、突變 `-manifest-catalog-mismatch-updated`） |
| 5 | should | Q-AB-1 的理由：C 也守住 §1-7 卻寫成要改 §1-7；漏了 AP-B 這個指向 C 的先例；說 B「超出 brief」是誤引 | 重寫 Q-AB-1 的表與理由：A 與 C 的分歧在 P5；寫明 AP-B 與三家都指向 C；B 改寫成「另一張卡的大小」 |
| 6 | should | 轉換器只以中間文件的 `schema` 選，換遊戲就表達不了 | 以（中間格式、輸出格式＋版本）選；清單的輸出加 `format`、`version`；寫明工具帶著產品的知識（第 4.3、4.4、4.13 節、L-13） |
| 7 | should | 「緩掉的『遊戲載得到』由 AB-2、AB-3 守」不成立：`import` 不查格式 | `import` 對 `sound`、`model` 照遊戲的讀法查檔（第 4.6 節、AB-2、L-14、突變 `-import-format-unchecked`）；改判定的檢證改寫 |
| 8 | should | 拿掉內容根後 4 個 audio_editor 突變沒處理；13／11 的數不一致 | 逐個判：撤 2、改寫 2（第 6 節）；寫明「相關 13 個：搬 11、留 2」（第 4.6、6 節） |
| 9 | should | L1 沒有「不選遊戲」的工具建置；`AUTO` 只帶 `default=true` 的工具 | AB-9 改在本機量、寫明命令；`tools.csv` 寫 `default=true`（第 4.11、5、6 節） |
| 10 | nit | 「數字最短表示」會把 `1.0` 寫成 `1`，和出貨檔不同 | 數字照中間文件的原文寫；判定以遊戲讀出的值為準（第 4.7 節、L-16） |
| 11 | nit | `params.sound_settings` 可設，但遊戲寫死 `audio/sfx.json` | 寫明：參數不同是清單的設定錯誤，AssetBuilder 不寫死遊戲的路徑（第 4.7 節） |
| 12 | nit | AB-DI3「什麼都不寫」和「中途 I/O 失敗留下部分」衝突 | 分成「檢查不過」與「寫入中途 I/O 失敗」兩種寫（第 4.5 節、AB-DI3） |

**沒有新增使用者題**；Q-AB-3 的推薦由 A 改成 D。估時不變（AB-core 26～34 h）：第 3、4 點省掉重寫反查，第 7 點多了 `import` 的格式檢查，大致抵銷。

## 15. 修訂 2：對齊 T3 修訂 4（2026-12-12）

T3 宣告修訂 4 使用者核准（HANDOFF `v8-arch-gyo2-1212-t3-rev4-approved`；PR #501 分支 `claude/gyo2-tools-model-viewer` `aa9b240ce`，第 7.7.3、7.7.4 節），主會話轉來 (a)(c)，要 AssetBuilder 讀 `gyo.model_events` 時照新規則。逐條對照：

| T3 修訂 4 | AssetBuilder | 改了什麼 |
|---|---|---|
| (a) `events` 是空的 clip 拒絕 | 第一版已拒（`InvalidDocument`） | 無 |
| (b) 開檔時和模型對不上只標出、存檔時拒絕 | 不適用：`build` 一定要讀模型，對不上就拒（第 4.7 節，T3 第 7.7.4 節右欄不變） | 無 |
| (c) `clips`、`sounds` 必填、可空 | 第一版已如此 | 無 |
| (c) 路徑（**已由修訂 3 推翻，見第 16 節**）：段不可空、不可是 `.`；`..` 只能連續放在開頭；`/` 開頭或第二字元 `:` 是絕對路徑；不可含 `\`（`\` 第一版已由 asset 的解析拒絕，`InvalidReference`，不變） | **第一版沒查**：asset 的 `ResolveReferencePath` 把 `a//b`、`./a`、`a/../b` 正規化後照樣解析 | 加文件路徑的寫法檢查（`model`、`sound`、`preview_mesh`），不合 → `InvalidDocument`。之後的解析（超過根、登記、型別）仍是 asset 的，第 4.7 節「不另寫解析規則」不變：這一條查的是文件的寫法，不是解析 |
| (c) `(model, clip)` 照寫出的字串比，大小寫不同算不同 | 第一版已如此 | 無 |
| (c) `-0` 視為 0、原樣寫回 | 第一版已如此（`>= 0.0`；數字照原文寫） | 無 |

測試：`AB-5` 加 6 個子案例（空段、`.` 段、名字後的 `..`、`/` 開頭、磁碟代號、`preview_mesh`）。突變 `tools-ab-document-path-form`（名字後的 `..` 被接受）。

## 16. 修訂 3：路徑只照 `ContentPath`（2026-12-13）

使用者推翻 T3 修訂 4 (c) 的路徑規則（主會話 2026-12-13 轉來，HANDOFF `v8-arch-gyo2-1213-tools-use-content-path`，gyo2 `1d609f306`；使用者在 side chat `local_442e0203` 說「可以就照這樣做。」）：工具寫的引用路徑合不合法，一律由 Engine 的 `ContentPath`（`ResolveReferencePath`、`IsRelativeContentPath`）判斷，只留一套規則；`a/../b` 收或拒由 T3 卡查別家後定。修訂 4 的 (a) 不受影響。

| 第 15 節做的 | 修訂 3 |
|---|---|
| `IsDocumentPath`（`converters/ModelEvents.cpp`）：段不可空或 `.`、`..` 只在開頭、不是絕對路徑，不合 → `InvalidDocument`（`model`、`sound`、`preview_mesh`） | 拿掉。`model`、`sound` 只經 `ResolveReferencePath`（第 4.7 節的引用解析），解析不了 → `InvalidReference` |
| `preview_mesh` 只查寫法，不解析 | 同樣經 `ResolveReferencePath`（不讀檔、不查登記），解析不了 → `InvalidReference` |
| `AB-5` 的 6 個寫法子案例（`InvalidDocument`） | 拿掉。引用那組加 2 個接線子案例（`/` 開頭、`preview_mesh` 超出內容根，`InvalidReference`）；`a/../b`、`./a` 收不收不在這裡測，是 `ContentPath` 的判定 |
| 突變 `tools-ab-document-path-form` | 撤除；加 `tools-ab-preview-mesh-unresolved` |

查過的地方與結果寫在合併前核准頁第 2 節。

## 17. 修訂 4：對齊 T3 修訂 5（2026-12-13）

T3 修訂 5 使用者核准（主會話 2026-12-13 轉來，HANDOFF `v8-arch-gyo2-1213-t3-rev5-e1-e2`，gyo2 `c938a6cda`；使用者在 side chat `local_803dafa4` 說「可以。」）。和 AssetBuilder 有關的只有一條：`clips[]` 的 `(model, clip)` 不重複，`model` 改比解析後的內容路徑，`clip` 照舊比寫出的字串。理由：修訂 3 之後路徑由 `ContentPath` 正規化，同一個檔可能有好幾種寫法，只比字串會漏掉。T3 新加的 E1、E2 和這裡無關（AssetBuilder 本來就只用 `ResolveReferencePath`）。

| 之前 | 修訂 4 |
|---|---|
| `ReadDocument`（只有 JSON）比 `model` 寫出的字串 | 移到 `Convert`：`model` 經 `ConvertInput::Path` 解析後再比，重複 → `InvalidDocument`（碼不變）；在查登記之前比，所以沒登記的模型重複也是 `InvalidDocument` |
| 守的測試只有同一字串的子案例 | `AB-5` 加子案例：同一個模型換一種寫法（`./../../models/bar.fbx`）、同一個 clip |
| 沒有突變守這條 | 加 `tools-ab-clip-listed-twice`（重複照收）、`tools-ab-clip-listed-by-spelling`（退回比寫出的字串） |

新子案例用 `./` 這種寫法，是因為 `ContentPath` 現在收它；T3 卡若改成拒絕 `./`，這個子案例要換一種 `ContentPath` 仍收的寫法（若沒有任何別的寫法，這條判定就只剩字串相同的情況）。

## 18. 修訂 5：catalog 由 Engine 寫（2026-12-13）

使用者選 A（主會話 2026-12-13 轉來，HANDOFF `v8-arch-gyo2-1213-508-catalog-write-a`，gyo2 `e301ee4cc`；原話「照建議，選A」），推翻 #428 Q4＝A（HANDOFF `v8-arch-gyo2-tools-port-q4-insert-line`）。起因：合併前核准頁第 4 節的 P7（`Registration.cpp` 約 230 行自寫的 JSON 文字掃描）和 `-1213-tools-paths-engine-only`「Engine 有就用、缺的補進 Engine」衝突；Engine 的 asset 已有 `WriteCatalog`，缺的是排版。

| 之前 | 修訂 5 |
|---|---|
| `EditCatalogText`：掃描 catalog 文字，只插入或改那一行，保留 CRLF、tab、作者的排版 | 拿掉（`Registration.cpp` 377 → 119 行）。`PlanCatalogEdits` 用 `PlannedCatalog` 算出改後的資料，**沒變就不寫**（檔照原樣），有變就 `Asset::WriteCatalog(planned, CatalogLayout::Lines)` 整份寫回 |
| `ReadCatalogText`（讀 catalog 文字、確認沒被改過） | 拿掉（不再需要文字）；寫完照舊整份讀回比對 |
| Engine `Json::Layout` 只有「全部一行」與「每個成員一行」 | 加 `lines`：第 `lines` 層以下的容器寫在同一行（`", "`、`": "`） |
| Engine `WriteCatalog`／`WriteContentManifest` 只寫緊湊一行 | 加 `CatalogLayout`（`Compact` 預設、`Lines`）：兩格縮排、一個項目一行、結尾換行；和 `assets/*/asset_catalog.json`、`content.json` 逐位元組相同 |

做法的選擇（主會話給了兩個方向，照源碼判）：**擴充 `Json::Layout`**，不在 `WriteCatalog` 裡用緊湊 Writer 寫好每個條目再拼接。理由：出貨檔的條目是 `{"id": "a", "type": "t", "path": "p"}`（逗號、冒號後有空格），`settings` 也是 `{"meshes": false, "textures": false}`；緊湊 Writer 不加空格，拼接做不出相同的位元組，得另寫一套空格處理（又是自寫的 JSON 文字處理）。`lines` 是 Writer 已有排版的一般化（預設不限＝原行為），形取自 ron 的 `PrettyConfig::depth_limit`（未查證行號，本機無原始碼）。

`WriteContentManifest` 一起加：同一組 API 成對；AssetBuilder 現在不寫 `content.json`，但 `content.json` 的 `Lines` 也釘住了出貨檔的位元組（「catalogs 寫在鍵那一行」用 `lines = 1`）。

偏差與限制：
- 手排的 catalog（CRLF、tab、別的空白）第一次登記會整份改成 `Lines`；沒有登記變動時不寫，檔不動。
- catalog 頂層的保留成員若是物件或陣列，和 `assets` 同層，會一個元素一行（Writer 的 `lines` 以層為單位）；出貨檔沒有這種成員。
- 保留成員與 `settings` 的內部排版照 `Lines` 重寫（值不變）。

測試：
- json `WriteTests.cpp`「lines keeps the containers…」：0／1／2／3 層、`indent = 0`、經 `WriteValue`。
- asset `CatalogTests.cpp`：「the Lines layout…」（固定文字往返、加一筆只多一行、空 catalog、`content.json`），「every valid example written in the Lines layout…」（範例集）。
- AssetBuilder `RegistrationTests.cpp`：改成資料＋`Lines` 文字；「The repository's content roots write back byte for byte」走訪 `assets/*/`（不寫死遊戲名，比對前去掉 `\r`，因 Windows checkout）。`ImportTests.cpp`「a registration the catalog already has leaves the catalog's file as it is」。

突變：json 改 `jw-layout-level-off`、`jw-layout-empty-container-broken` 的 `find`，加 `jw-layout-lines-ignored`、`-inline-no-space`、`-lines-close-off`；asset 加 `as-write-lines-no-newline`、`-entry-level`、`-manifest-level`；AssetBuilder 撤 `tools-ab-catalog-reformat`、`-update-drops-fields`、`-crlf-ignored`（守的是文字編輯），加 `tools-ab-catalog-compact`、`-unchanged-catalog-rewritten`。
