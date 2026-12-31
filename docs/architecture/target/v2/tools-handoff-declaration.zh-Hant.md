<!-- batch: v8-arch-gyo2-tools-handoff -->
# 動工宣告：把編輯器交給別人用（`v8-arch-gyo2-tools-handoff`）

場景編輯器卡（`local_48c725ad`，Opus 5.6／high），2026-12-31。**使用者 2026-12-31 核准動工**（主會話；原話「可以，打包的兩個 PR 開始動工」）。基底 master `1dfc9b558`。

種類：功能（工具）。**上段**：改遊戲與工具的約定（`bake.json` 的路徑、草稿放哪裡），也改發佈包的內容。

兩個 PR，下文用名字叫：**assets PR**（第 4 節，先合併）與**打包 PR**（第 3 節，後合併）。

2026-12-31 做過一輪敵對式檢查（Opus／high，唯讀，只給這份宣告與原始要求）：沒有 blocker，6 條 should、7 條 nit，全部成立，都已改進本文。

**核心**（使用者 2026-12-31 的原話）：
- 「5號是我想的節點，有工具我能讓其他人調聲音，弄地圖。改設計。」
- 「他們不會用git，做完我會交給你統一合併」
- 「不用寫工具」（指交件的匯出與合併）
- 「不不不，他們還是在編輯遊戲資源，就和用unity一樣，只不過交的是assets的壓縮包」

## 1. 做完的樣子

1. 別人拿到一個 zip，解壓縮，點兩下 `Editor.cmd`，編輯器打開這個遊戲。不裝 git、不編譯、不選資料夾。
2. 改一把武器的傷害，存檔，按 Ctrl+P，遊戲裡就是新的數值。
3. 把 `bin\assets` 壓縮起來傳回來。沒修完、進不了遊戲的東西也在裡面。
4. 主會話看得出是從哪個 commit 改起的，和當時那一包比，就知道改了什麼。

先做 Windows。調聲音、巡邏、新地圖不在這裡，各有自己的宣告。

## 2. 前提

| 前提 | 出處 | 現在是否成立 |
|---|---|---|
| 編輯器能進公開工具包 | `tools/editor/project.json`：`packageable` 是 `true`，`requires_games` 是空的；安裝後的檢查 `build/acceptance/editor/checks.json` 也有了 | 成立。只差 `config/tools.csv` 的 `release` |
| 遊戲讀執行檔旁邊的 `assets/` | `client_main.cpp:13`、`:789` | 成立 |
| 說明檔的 `content` 指到那一份 | `"../../assets/object_fps_pvp"`，從 `games/object_fps_pvp/` 算 | 成立：三者都放在 `bin/` 底下就對得上 |
| 沒有 cmake 也能試玩 | `Play.cpp:108`：`bake.json` 沒有 `command` 就不更新內容 | 讀程式的判斷，沒有按過 Ctrl+P |
| 編輯器用 `bake.json` 裡的程式路徑 | `GameProgram.cpp` 的 `ReadBuild` 照字面拿來用 | **不成立**：在 Mac 用命令列試過，寫相對路徑時執行失敗。打包 PR 的 (c) 補 |
| 做的東西都落在 `assets/` | 主會話 2026-12-31 的前提 | **不成立**：地形原始檔與草稿在外面。第 4 節補 |
| 沒登記的檔不會進遊戲 | `build/assemble_runtime.py` 只帶走登記過的；天空的 `.hdr` 現在就是這樣 | 產品的建置成立。**測試用的內容不成立**：`tests/object_fps_pvp/CMakeLists.txt:83` 複製整個資料夾。第 4 節 (e) 補 |

## 3. 打包 PR（分支 `claude/gyo2-tools-handoff-pack`）

| | 改什麼 | 檔 | 約幾行 |
|---|---|---|---|
| (a) | `editor` 的 `release` 改成 `true` | `config/tools.csv` | 1 |
| (b) | 檢查程式 `inspect` 進遊戲包，只在 `GYO_ENABLE_PACKAGING` 時。本機建置的位置不變 | `games/object_fps_pvp/CMakeLists.txt` | 10 |
| (c) | `bake.json` 的程式路徑可以是相對的，從 `bake.json` 所在的資料夾算；絕對的照舊 | `tools/editor/foundation/src/GameProgram.cpp` | 15 |
| (d) | 合成腳本，做完自己檢查一遍（3.1），另寫一份紀錄 | `tools/pack_editor.py`（新） | 215 |
| (e) | 測試：(c) 40 行、(d) 110 行 | `tests/editor/ProjectTests.cpp`、`tests/editor/test_pack_editor.py`（新）、`tests/editor/CMakeLists.txt` | 150 |
| (f) | 關掉黑色視窗時，沒存的留成草稿（3.4） | `RunEditor.cpp`、`EditorWindow.cpp`；測試 `WindowTests.cpp` | 45 |
| (g) | 文件 | `docs/releasing.zh-Hant.md` 第 2 節、第 3.2 節列的各處，和收件的步驟（3.3） | 45 |

合計低約 480，高約 720。先前是 420／630，多的是 (f) 與紀錄檔；停止線 720 由主會話 2026-12-31 同意。

### 3.1 合成腳本

輸入：工具包、遊戲包（兩個都是現有快照的 `windows-x64.tar.gz`）。輸出：`gyo-editor-windows-x64-<commit 前 9 碼>.zip`。

```text
gyo-editor/
├── Editor.cmd                     進 bin、執行 gyo_editor.exe open games/object_fps_pvp
├── README.txt                     日文與英文各一頁，內容見下
├── share/                         兩包原本的授權聲明
└── bin/
    ├── gyo_editor.exe、遊戲的三個程式、DLL
    ├── assets/object_fps_pvp/     遊戲包的內容＋地形原始檔＋LICENSES/＋_editor/version.json
    ├── games/object_fps_pvp/editor/description.json
    └── build/target/_build/pack/content/object_fps_pvp/bake.json   相對路徑，沒有 command
```

- **commit 要對**：兩包的 `build_metadata.json` 的 `source_revision` 不同，就不做，說出兩邊各是哪個。本機沒有那個 commit 也不做。
- **說明檔、地形原始檔、`LICENSES/`（素材的作者與授權，遊戲不讀，所以不在遊戲包裡）**從 repo 的那個 commit 拿，不從工作樹拿。
- **`version.json`**：`{"schema": "gyo.editor_package", "version": 1, "source_revision": "<40 碼>"}`。只給主會話看，編輯器不讀。
- **換行**：包裡的檔和 repo 那個 commit 的檔，只差換行時，用 repo 的原樣。原因：物品、武器、任務這些檔沒有在 `.gitattributes` 固定換行，Windows 的 CI 取出時可能變成 CRLF；那樣改過的檔會整份看起來都變了。實際是哪一種我沒有確認過，這樣寫兩種都對。
- **只放** `gyo_editor`。`gyo_audio_editor` 與 `gyo_voxel_map_editor` 這一版不放：兩個的存檔位置都由人自己選，會漏交；新的聲音也不會自己登記進遊戲。調聲音等資料卡那份做完，跟著編輯器一起進包。
- **程式的位置**從遊戲包的 `manifest.json` 拿，不自己拼檔名（Windows 少了 `.exe` 就等於沒有建置）。遊戲包裡沒有 `inspect`（較舊的快照）就不做。
- **做完自己檢查**，有一條不對就不留下 zip：`bake.json` 的每條路徑在包裡都有檔；`content` 指得到 `content.json`；和 repo 那個 commit 不同的檔，剛好是加工過的 18 個與 `asset_catalog.json`；`Editor.cmd` 是 CRLF。
- **紀錄檔**放在 zip 旁邊，不進包：`gyo-editor-windows-x64-<commit>.record.json`。內容是 commit、`assets/` 底下每個檔的路徑與 SHA-256，加工過的檔標 `"processed": true`。收件時直接拿它比，不靠記數量。
- **`Editor.cmd`** 先看 `bin\gyo_editor.exe` 在不在，不在就說「請先解壓縮」（在 zip 裡直接點會這樣）。
- **`README.txt` 要寫的**：
  - 打開、存檔、試玩、把 `bin\assets` 整個壓縮交回。
  - 沒有簽章，Windows 會擋一次：「詳細資訊」→「仍要執行」。
  - 旁邊會多一個黑色視窗，不必理它；關掉它，編輯器也會跟著關，沒存的會留成草稿（3.4）。
  - 拿到新版時：先把舊的交回，再從新包開始。**不要把舊的 `assets` 複製到新包**。
- 兩包有同名的 DLL 時用遊戲包的：同一個 commit、同一套版本。
- 輸出已經存在就不蓋掉。

**誰跑**：主會話，在合併後等快照出來，用 `gh` 抓兩包再跑。每一包都留一份底。快照每條線只留最近 5 個，合併後要儘快抓；過了就用保留 14 天的 Actions artifact。**怎麼送出去**不在這個 PR，等使用者回答。

**不改 CI**。要讓 CI 自動做這一包，得改 `build/ci/` 與 `.github/`，是規則類，等確定會常常換新版再說。

### 3.2 要改寫的規則文字

`docs/releasing.zh-Hant.md` 第 2 節：

- 改前：「遊戲包不帶 CI、tests、acceptance executable、editor 或來源美術。」
- 改後：「遊戲包不帶 CI、tests、acceptance executable、editor 或來源美術；例外是遊戲自己回答編輯器的程式（role `inspect`），下載來的編輯器靠它檢查內容。」

`game-contract.zh-Hant.md` 第 5 節加一句：「路徑可以是相對的，從這份 `bake.json` 所在的資料夾算。」

一起改的：`docs/releasing.ja.md:49`（同一句）、`asset.zh-Hant.md:420`（`programs` 寫著「執行檔的絕對路徑」；也補上 `command` 可以沒有）、`games/object_fps_pvp/CMakeLists.txt` 的兩處註解（「it is not installed」「Not installed: a player has no use for it」）、`inspect_main.cpp:10` 的同一句註解。

### 3.3 收件的步驟（寫進 `docs/releasing.zh-Hant.md`）

交回的 `assets/` **不能整包蓋回 repo**：包裡有 18 個檔是加工過的（17 個天空光照、1 個 shader），`asset_catalog.json` 也被建置改寫過。蓋回去建置仍會成功，天空和 shader 到執行時才壞。

1. 看 `version.json`，拿出那個 commit 的紀錄檔。
2. **先看 `_editor/drafts/` 與 `_editor/set_aside/`**。git 忽略這個資料夾，解進工作樹後 `git status` 看不到。裡面有東西就是沒做完的，逐份問或修。
3. 從 `version.json` 的 `source_revision` 開分支，每個人的一份各一個。不從最新的 master 開：master 之後也改過的檔會被交回的舊檔蓋掉，而且測試不會紅。
4. 用紀錄檔的 SHA-256 比，只放上有改的與新增的檔。標著 `processed` 的一律不收。交回少掉的檔，`asset_catalog.json` 也少了那一筆才是刪掉的；那一筆還在，是壓縮時漏了。
5. `asset_catalog.json` 只把新增、刪掉、**換了路徑**的那幾筆套到 repo 的那一份，加工過的 18 筆不動。`LICENSES/sources.json` 也一筆一筆套。
6. Commit，再把 master 併進來；兩邊改到同一處時 git 會說。
7. 會擋人的東西、地形有改動，或開了新地圖時，**由收件的人重烘走路面**（使用者 2026-12-31：「先由你那邊重算，按鈕之後再做」）。
8. 跑遊戲的檢查與測試，照平常開 PR。

### 3.4 黑色視窗

**為什麼有它**：編輯器在 Windows 是主控台程式，因為同一個執行檔也收命令列（`tools-port-declaration.zh-Hant.md` 第 7 節一帶，主會話 12-11 同意）。

| 去掉它的方法 | 結果 |
|---|---|
| `Editor.cmd` 用 `start` 開 | 不行。`start` 會給主控台程式一個新的黑窗；`/b` 則是留著 `cmd` 原本那個 |
| 改成視窗程式 | 不是幾行。命令列看不到輸出、也不會等它跑完；而且 `OS::Process` 叫起檢查程式時沒有帶 `CREATE_NO_WINDOW`，編輯器自己沒有主控台，**每檢查一次就會閃一個黑窗**，試玩也會多一個。要連 `engine/core/os` 一起改 |
| 執行檔的 manifest 寫 `consoleAllocationPolicy=detached` | 微軟文件寫只有 Windows 11 24H2 起才認得；子程式一樣會閃，也要改 `OS::Process` |

所以**黑窗留著，改成關了也不會丟東西**，不用改 Engine：

- 引擎已經有這條路：`InstallShutdownRequests` 之後，關主控台會變成一個關窗要求（`SDLWindowPlugin.cpp:392`），Windows 並等程式最多 4 秒。編輯器只是沒有安裝。
- 編輯器安裝它；收到之後不問，把沒存的地圖與資料都寫成草稿，然後關閉。下次打開會接著草稿，和按 ⌘S 沒過檢查時一樣。
- 4 秒內不問遊戲：只寫檔，不檢查。
- 草稿寫不成時（那裡有別人的草稿、內容資料夾不能寫），地圖當場寫一份備份，下次打開會問。資料沒有備份，只在黑窗留一行。一個檔寫不成，其他的照寫。
- 附帶的改變：在終端機按 Ctrl+C，或在 macOS／Linux 收到 SIGTERM，也會先留草稿再結束。編輯器卡死時，macOS／Linux 上按第二次 Ctrl+C 不會強制結束（引擎的處理就是這樣），要用 SIGKILL；Windows 第二次可以。

## 4. assets PR：做的東西都落在 `assets/`（分支 `claude/gyo2-tools-handoff-assets`）

| | 改什麼 | 檔 | 約幾行 |
|---|---|---|---|
| (a) | 草稿、放到一邊的，改放 `<內容>/_editor/drafts/`、`<內容>/_editor/set_aside/` | `tools/editor/foundation` 的 `Saving.hpp`、`Saving.cpp`；建 `Workspace` 的四處：`app/Main.cpp:86`、`EditorWindow.cpp:157`、`data/src/Operations.cpp:244`、`level/src/Operations.cpp:245` | 50 |
| (b) | `/assets/*/_editor/` 不進 git | `.gitignore` | 2 |
| (c) | 狀態列的字：「下書き（このパソコンだけ）」→「下書き（ゲームには未反映）」，英文 `Draft (not in the game yet)` | `tools/editor/foundation/words.json` | 2 |
| (d) | `games/object_fps_pvp/maps-src/` 的 9 個檔搬到 `assets/object_fps_pvp/maps-src/`，一個位元組都不變 | 搬檔；`tests/object_fps_pvp/CMakeLists.txt`、`tests/voxel_map_editor/CMakeLists.txt` 的路徑 | 6 |
| (e) | 遊戲測試用的內容不帶 `_editor/`，多一份草稿也不重新設定建置 | `tests/object_fps_pvp/CMakeLists.txt` | 6 |
| (f) | 測試。`Workspace` 多一個參數，現有測試約 31 處各改一行 | `SavingTests.cpp`、`WindowTests.cpp` 等 | 135 |
| (g) | 文件 | 見 4.2 | 70 |

合計低約 271，高約 405。

(e) 的做法：掃的樣式就跳過底線開頭的第一層資料夾（`[^_]*/*`），第一層的檔另外列。只在掃完之後過濾不夠：`CONFIGURE_DEPENDS` 比的是過濾前的清單，多一份草稿仍會重新設定。

### 4.1 規則

- **搬的只有草稿與放到一邊的。** 備份（還沒存檔的）、設定、上次看到哪、問遊戲用的暫存檔，留在使用者資料夾：它們只對那台電腦有意義。
- **換電腦讀得回來**：草稿記的是原檔內容的 hash，不是時間或路徑。
- **兩個工作樹照舊各有各的草稿**，因為各有各的 `assets/`。
- **遊戲不讀**：`_editor/` 不登記，所以不進建置，也不進遊戲包。
- **不搬舊草稿**：2026-12-31 看過使用者的 Mac，使用者資料夾裡一份都沒有。合併前再看一次；有的話先停下來說。
- **代價**：在 repo 裡工作時，刪工作樹或 `git clean -x` 會連草稿一起刪。清工作樹前本來就要先列出被忽略的檔，`_editor/drafts/` 要當成使用者的東西。
- **內容資料夾不能寫時**（例如把包解到 `Program Files`）：以前草稿還留得住，現在草稿也寫不進去，整次存檔不成立並說出來。地圖另有使用者資料夾的兩分鐘備份，資料沒有。包裡的 `README.txt` 寫明要解到自己能寫的地方。

### 4.2 要改寫的規則文字

| 哪裡 | 改前 | 改後 |
|---|---|---|
| `tools-level-objects-declaration.zh-Hant.md` 第 8.3 節 | 草稿、放到一邊的在使用者資料夾；「草稿只在這台電腦上。要給別人看，得先修到能存。」 | 在內容資料夾的 `_editor/`；把 `assets/` 給別人，草稿就跟著去 |
| `tools-design.zh-Hant.md` 第 4.2 節與 `tools-design.ja.md` 同一處 | 「草稿只在這台電腦上，GitHub 和 Claude 都看不到」 | 「草稿不進 GitHub；交出 `assets/` 時會一起帶走」 |
| 同上第 A.4 節〈素材的原始檔搬家〉 | 第 3 步素材時處理，在那之前照舊 | 地形的已經搬進 `assets/`；FBX 照舊等第 3 步 |
| `docs/object_fps_pvp/assets.zh-Hant.md` 第 116 行一帶與第 2 節的資料夾樹 | `games/object_fps_pvp/maps-src/` | `assets/object_fps_pvp/maps-src/` |
| `app/Main.cpp:41` 的 `--help` | 草稿在「your user folder」 | 在內容資料夾的 `_editor/drafts` |

設計第 A.4 節「草稿要在遊戲不會讀、也不進 GitHub 的地方」不變，新位置兩個都符合。以前的批次宣告（導航等）是當時的紀錄，不改。

## 5. 拆 `LevelWindow.cpp`：建議不開獨立的 PR

主會話要這份宣告包含它。我重新看過程式，**先前「把四種模式拆成各自的檔，160～240 行」的估算是錯的**：現在只有「物件」一種模式，沒有四種可以拆；先寫一個放四種模式的框架，等於替還沒設計的東西猜介面。只把函式搬到幾個檔，git 會算成約 1,600 行的改動，兩張卡改到同一個函式時照樣會撞。

真正該拆的是另一塊，而且**已經到期**：把滑鼠狀態（`pressed_`、`hand_`、`picked_`、`trayPressed_`）拆成自己的類別。`tools-level-objects-declaration.zh-Hant.md` 的待辦寫的觸發是「有一個 PR 要改 `UseMouse`、`TakeHold`、`LetGo`、`PickAt`、`ChooseIn` 任何一個的行為」，拉線（#747）改了前三個，那次我漏了處理。

**做法**：
- 滑鼠狀態的拆分放在**巡邏的第 2 個 PR（路線）的第一個 commit**，純重構、單獨一個 commit。那是下一個會改這些函式的 PR。做的時候在巡邏宣告加上這一項與行數（細查後約 300 行，其中約 170 是搬的；已寫進巡邏宣告草稿）。
- 模式的切換由第一個帶來第二種模式的 PR 加（照順序是「地形塗改」），新模式放自己的類別，照 `Wires`、`LinkPanels` 的寫法。
- 過場等前四件上路後才問使用者；前四件裡改這個檔的都在這張卡，一個接一個做，現在沒有會並行撞到的人。

## 6. 怎麼確認

| | 判定 | 怎麼做 |
|---|---|---|
| H-1 | 編輯器進了工具包，安裝後打得開 `--help` 與 `info` | 既有的安裝後檢查（`build/acceptance/editor/checks.json`），PR 加 `package` 標籤跑 Package trial，兩個平台 |
| H-2 | 遊戲包裡有 `inspect`；本機建置的 `inspect` 還在原來的位置 | Package trial 的 `manifest.json`；本機建置看路徑 |
| H-3 | 相對路徑從 `bake.json` 的資料夾算，和目前資料夾無關；絕對路徑照舊 | `ProjectTests.cpp` |
| H-4 | 兩包的 commit 不同、本機沒有那個 commit、遊戲包沒有 `inspect`、輸出已存在、自己檢查沒過：不做，也不留半份 | `test_pack_editor.py`，用自己做的小包 |
| H-5 | 只差換行的檔用 repo 的；加工過的檔用包裡的；`git lfs` 的檔用包裡的 | 同上 |
| H-11 | 要求結束程序時：改過而沒存的地圖與資料都成了草稿，視窗關了，沒有問；重開接得回來。沒改過時不寫任何檔 | `WindowTests.cpp`。真的關 Windows 主控台只能在實機看 |
| H-6 | 真的包做得出來，而且能用 | 用 Package trial 的 **Linux** 兩包合成一份，在容器裡跑 `info`、`data.copy`、`data.save`、`project.check` 三張地圖。Linux 只拿來驗證，不發出去。**同一次的 Windows 兩包也合成一份**，跑腳本自己的檢查（不必執行程式），並列出檔案的換行實際是哪一種 |
| H-7 | 草稿與放到一邊的寫在 `_editor/`；備份、設定、暫存檔不在那裡 | `SavingTests.cpp` |
| H-8 | 只把內容資料夾搬到另一個位置、換一個使用者資料夾：草稿還在，說的錯一樣，修好後存得進遊戲 | 新的一個案例 |
| H-9 | 有草稿時：`git status` 是乾淨的；產品的內容與測試的內容都沒有 `_editor`；下一次建置沒有重新設定 | 做一次，把輸出放進核准頁 |
| H-10 | 地形原始檔搬完一個位元組都沒變，走路面的檢查照過 | git 顯示 9 個都是 100% 的改名；`NavigationTests`、`verify-nav` |

- Package trial 的 commit 是 PR 的合併 commit，本機沒有，要先 `git fetch origin refs/pull/<PR>/merge`。
- H-6 要腳本也收 `linux-x64`。兩個平台的包都是 `bin/`、`lib/`、`share/`，腳本照原樣合起來，不搬程式的位置，所以多不了幾行。
- **CI 做不到、要人做的一項**：在 Windows 實機走一次——解壓縮、點兩下、改一個數值、存、Ctrl+P 看到改變、關掉再開、留一份有錯的、改了不存就關掉黑色視窗再開、壓縮 `assets` 交回。CI 沒有開視窗的步驟。**結果會改變的決定**：這一包能不能交給別人。它不擋合併，擋的是交出去。

**改判定**（assets PR，`WindowTests.cpp` 兩處檢查狀態列的字）：

1. 守的性質：有草稿時，狀態列說出來。
2. 放寬的面：沒有。
3. 收緊的面：沒有，只換成新的字。
4. 由誰繼續守：同兩個案例。
5. 證據：`WindowTests.cpp:3524`、`:4708`。

另有一處（assets PR，`DocumentsTests.cpp` 的 `DataGame::All()`，跳過 `_editor/`；設計審查 2026-12-31 指出宣告漏列）：

1. 守的性質：復原後遊戲的檔回到逐位元組相同；還沒存、或外面改過時，遊戲的檔不動。
2. 放寬的面：編輯器若把別的東西誤寫進 `_editor/`，這裡看不到。
3. 收緊的面：沒有。
4. 由誰繼續守：遊戲的檔仍由同一批案例守；`_editor/` 裡放什麼由 H-7 的案例守。
5. 證據：`DocumentsTests.cpp:69`，用到它的四處。

清單突變 `editor-workspace-apart` 守的「兩個工作樹不共用草稿」，草稿搬走後改由內容資料夾保證。它的判定仍然成立，守的是備份與設定，只改說明；另加一條 `editor-draft-with-content`，守草稿在內容資料夾。

## 7. 不碰

Engine 的公開介面、`build/ci/`、`.github/`、`build/acceptance/common/`、`tests/common/ci/`、遊戲的程式碼（`CMakeLists.txt` 與 `inspect_main.cpp` 的一行註解以外）、怪物動作的私人素材包。公開包由 CI 做，本來就拿不到私人 repo 的檔。

## 8. 停止條件

- 打包 PR 超過 720 行，或 assets PR 超過 405 行（不含這份宣告）。先前估算是 525 與 315；多的是檢查後補上的：腳本自己檢查、收件步驟、測試內容、31 處測試。
- 要改第 7 節列的任何一處才做得下去，尤其會變成規則類的。
- `merge_step.py rule-class` 說是規則類。
- 使用者資料夾裡出現舊草稿。
- H-6 裡編輯器或檢查程式在包裡跑不起來，而且不是改路徑能解決的。

## 9. 順序、模型

- 兩個 PR 可以同時寫，程式檔不重疊；**先合併 assets PR**，打包的腳本就直接從新位置拿地形原始檔。
- 第一包等聲音 PR、素材 PR 1～3、打包兩個 PR 都進 master 之後才做（主會話 2026-12-31）。
- **發第一包之前排演一次**：用真的那一包，「データ」每一頁各改一格、地圖搬一個箱子、匯入一個聲音（擺設 PR 2 已進 master 時，再在撤離圖放一個擺設），交回，照第 3.3 節收件，跑完整測試，把紅的列給主會話。機器由主會話排。不在這兩個 PR 的合併條件裡。
- 實作 Opus／high；設計審查 Opus／high；純淨 Code Review Opus／high（工具，不是機構）。
- 自動突變照每個 PR 上限 70 條；`tools/pack_editor.py` 是一次性的腳本，不做突變，靠 H-4～H-6。
- 會撞到的卡：資料卡（`local_43233af9`）、素材卡（`local_f55e01f6`）、聲音頁與說明文字卡（`local_c6253eeb`）（`EditorWindow.cpp`、`words.json`，各幾行；動工前通知）；怪物模型的 `-private`（`games/object_fps_pvp/CMakeLists.txt`）與 `-private-editor`（也在 `bake.json` 加一個路徑，和打包的 (c) 是同一塊）。動工前通知。
- 走路面那條 `claude/pvp-inn-nav` 對 `maps-src/` 的改動已經隨 #752 進 master：兩邊的這個資料夾現在相同。

## 10. 待開卡

| 項目 | 觸發 |
|---|---|
| 給別人看的操作說明（PC 橫式 PDF，約 12 頁） | 巡邏兩個 PR 與新地圖都合併 |
| CI 自動做這一包、放上下載頁（規則類，約 200 行） | 使用者說會常常換新版，或第三次手動做包 |
| 去掉黑色視窗：`OS::Process` 帶 `CREATE_NO_WINDOW`，加上 manifest | 拿到包的人反映會礙事，或 Engine 下次改 `OS::Process` |
