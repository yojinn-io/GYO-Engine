<!-- batch: 2026_12_12_gyo2_tools_model_viewer -->
# 2026-12-12 工具移植 T3：model_viewer 與中間文件 `gyo.model_events`（`v8-arch-gyo2-tools-model`）

Owner：「任務卡」工具移植（主會話 2026-12-04 開）。分支 `claude/gyo2-tools-model-viewer`（開向 `gyo2`，draft PR #501）。作者 Opus 5.5／high。宣告：[tools-port-declaration.zh-Hant.md](../architecture/target/v2/tools-port-declaration.zh-Hant.md) 第 7.7 節（子批宣告修訂 2，加上修訂 3）。

## 前提

1. 動工：主會話轉來使用者的「核准 T3 動工」（HANDOFF `v8-arch-gyo2-1212-approve-t3-start`，gyo2 `f76de99c0`）。核准範圍是子批宣告修訂 2（`adc1a046a`）與第 7.7.3 節「放在哪裡」（`23b6c23c3`）；估時 18～25 h，停止線 37.5 h。
2. 基底：merge `origin/gyo2`（含 #496、#497）進來之後動工（`25b9fa606`）。
3. 中間文件：使用者定 Q-T3′（`v8-arch-gyo2-1212-t3-model-viewer-intermediate-doc`）。model_viewer 不讀也不寫 catalog，輸出自己的 `gyo.model_events`，用路徑引用檔案；轉成遊戲的 v2 是 AssetBuilder 的事。
4. shell：實作途中使用者定「T3 選 A，直接接 shell」（`v8-arch-gyo2-1212-t3-shell-a`），宣告修訂 3 改寫 M-7。

## 做了什麼

- 核心（`tools/model_viewer/`，`gyo_model_viewer_core`）：
  - `ModelEvents`：中間文件的型別、讀寫與單獨文件的檢查。錯誤的 detail 是位置，例如 `clips[0].events[1].seconds`。
  - `References`：存檔時把路徑轉成相對於文件的寫法，開檔時解析回來。用 OS 層的 `MakeAbsolute`、`SamePathComponent`。
  - `Files`：用 model Module 的 FBX loader 讀模型，用 audio Module 的 WAV loader 讀聲音。
  - `EventHistory`：undo／redo 存整份狀態；記住存檔時的狀態，判斷有沒有沒存的改動。
  - `Playback`：時鐘、`CrossedEvents`、`PreviewPose`；`MoveClip` 用 `BindByName`＋`Retarget`（M-5）。
  - `Sounds`：照遊戲的公式排試聽（M-9）；`SoundPlayback` 一輪只送一次；`PreviewSounds` 經 Product 的 mixer 播放。
  - `Viewer`：開檔與存檔、檢查對得上模型（`CheckAgainstModels`）、「找不到」的標示、檔案在別處被改過就不覆蓋存檔。
- shell 操作表（修訂 3，`Operations.hpp`）：16 個 `model.*` 操作。CLI 的 `info`／`roundtrip`、GUI 的選單、按鈕、對話框的回答都經表呼叫。播放不是操作。
- GUI（`gui` 變體，預設）：
  - 用 `imgui_tool_window` 的 Product。
  - 預覽：一台相機把每個 mesh 的 `Mesh3d` 畫進 render target，姿勢用 `SkinPose`；骨架疊在圖上，可以開關。
  - 時間軸：拖曳的標記只畫在滑鼠處，放開時呼叫一次 `model.move_event`，一次拖曳只有一步 undo。
  - 事件與聲音的面板；group 可以從同一份文件已經用過的裡面選（M-3）。
- 另外：`config/tools.csv` 加一列、`project.json`、`build/acceptance/model_viewer/checks.json`、README。
- 測試（`tests/model_viewer/`）：文件格式、路徑、編輯與存檔、播放、試聽排程、操作表、CLI（`CliTests.cmake`）、GUI smoke（不開視窗跑幾輪，預覽的 `Pass3D` 有 draw，ImGui 有 `Pass2D`）。
- fixture：
  - `animated_triangle.fbx`：從 master 複製（`81290f06c`）。
  - `nailer_v2.model_events.json`：把 nailer_v2 的出貨資料改寫成中間文件，給 AssetBuilder 當對照例。
- 宣告：
  - 第 7.7.3、7.7.4 節和實作對齊：檔裡空的 `events` 拒絕；排版是縮排 2；路徑在開檔時也查。
  - 修訂 3：M-7、估時、第 7.7.9 節。

## 和宣告不同的地方

- 排版：存檔用 `Json::Writer` 縮排 2、每個物件都展開；宣告的例子把事件壓成一行。讀的一方不依賴排版（第 7.7.3 節已補）。
- 骨架：M-5 寫「畫細方塊」；實作畫節點的點和接到父節點的線，疊在預覽圖上（ImGui 的 draw list，不另加 `Mesh3d`）。
- CLI：第 7.7.5 節寫 `info --model <檔>`、`roundtrip --events <檔>`；實作照 audio_editor 的 shell 寫法，收位置參數 `info <檔>`、`roundtrip <檔>`，由副檔名判斷是模型還是中間文件。
- 預覽相機的 orbit 從 voxel_map_editor 的 `OrbitView` 複製一份精簡版（只有轉與縮放）。工具之間不互相依賴；要不要放進 `imgui_tool_window` 是第三個使用者出現時再判的事，見〈後續〉。

## 停止條件

- 出貨資料：nailer_v2 與 patchwood_ak 的 `anim_events`／`event_sounds` 都放得進中間文件（兩把的形狀相同；fixture 只放 nailer_v2）。沒停。
- 沒改 Engine 的公開介面，也沒改 `imgui_tool_window`。
- 時間：本會話的牆鐘時間從核准（18:43）起算。

## 審查與修正

兩份審查都以 `bdd9e824e` 為對象：

- 設計審查：Opus／high，`general-purpose`，只讀。
- 純粹 Code Review：Fable／high，`pure-code-reviewer`，只給範圍。

兩份都沒有 blocker。改到中間文件規則的三件寫成宣告修訂 4，交主會話核准；那三件在核准前不實作。其餘照下表處理。編號：「設」是設計審查，「純」是純粹 Code Review。

| 指出的 | 處理 |
|---|---|
| 設 1、純 2：單獨開模型時沒選 clip，長度是 0，播不動；衍生狀態靠各方法自己挑著刷新 | 修。`OpenModel` 經 `SelectClip`，迴圈與速度保留；所有變更後都呼叫同一個 `Refresh()`。測試：〈A model opened alone…〉 |
| 設 2：路徑沒統一，同一個模型被當成兩個，存不了檔 | 修。收到的路徑都經 `NormalPath`（`References.hpp`），轉成和 `ResolveReference` 同一種寫法。測試：〈One file is one path…〉。Windows 上大小寫不同的寫法仍算兩個（見〈後續〉） |
| 設 3、純 5：GUI 用指標比較判斷模型換了沒，而且每次換模型都整份複製 | 修。`Viewer::Model()`、`DrawnModel()` 回傳 `shared_ptr`；預覽與鏡頭持有同一份，不再複製 |
| 設 4、純 7：聲音草稿用 float，原樣按 Set sound 也會改值、多一步 undo | 修。草稿改成 double（`InputDouble`、`SliderScalar`）；值相同時，`EventHistory::SetSound` 本來就不記成一步。測試：〈A sound the document cannot hold…〉的最後一段 |
| 設 5：sync 比事件秒數長的聲音，從頭播放時被丟掉（遊戲會從中途接上） | 修。`SoundPlayback` 改寫：只送 horizon 內到期的聲音，和遊戲的 lookahead 一樣。開始一段播放時，那一輪裡開始點在它之前的聲音，從中途接上（同 `StartOf`）；跳轉進中段才套 lateness。測試：〈A sound that starts before the clip…〉 |
| 設 6：開檔時不對照模型 | 開檔時只標出（`Problems()`），存檔時拒絕：修訂 4 (b)，已核准（`v8-arch-gyo2-1212-t3-rev4-approved`）。實作在核准前先照 (b) 做，因為不改格式 |
| 設 7、純 12（`..` 超過根）：格式規則不夠細 | 修訂 4 (c)，核准（`v8-arch-gyo2-1212-t3-rev4-approved`）後實作，見〈修訂 4 (c) 的實作〉 |
| 設 8：核准後改了格式規則，沒標修訂 | 修訂 4 (a) 追認，已核准（`v8-arch-gyo2-1212-t3-rev4-approved`）。之後改到中間格式，一律先停下、交核准，再寫程式 |
| 純 1：一個型別同時代表兩種路徑形態；「哪些欄位是路徑」寫了三份 | 修一半。`ForEachPath`（`ModelEvents.hpp`）是路徑欄位唯一的列舉處；`CheckEvent`、`CheckEventSound` 是元素層級的檢查，拿掉了假文件 `alone`。沒拆成兩個型別，理由見〈後續〉 |
| 純 3：錯誤與狀態訊息走兩條路，回覆的文字可能是舊的 | 修。拿掉 `Viewer::Status()`；每個操作自己寫回覆，加上找不到的檔與問題數（`Notes`）；GUI 的狀態列顯示最後一個操作的回覆或拒絕 |
| 純 4：值在什麼時候檢查不一致（事件存檔時才查、聲音當場查） | 修。事件也當場查（`CheckEvent`、在 clip 長度內）。測試：〈An edit is refused…〉 |
| 純 6、設 nit：模型讀失敗的結果被記住 | 修。`ModelCache` 只記讀成功的；作者再開同一個檔時一律重讀（`Reload`）。不用 `FileStamp` 自動判斷，因為它要讀整個檔算 hash，每次編輯都會重讀 FBX。測試：〈A model that did not load is read again…〉 |
| 純 7：改名欄與選取不同步；聲音草稿每格被蓋回 | 修。GUI 的 `Select()` 同時設定選取、改名欄與聲音草稿 |
| 純 8：`Viewer` 職責太多 | 修一部分。`DialogFor` 搬到 GUI；`ClassifyPath` 與檔名後綴搬到 `Files.hpp`；`ModelCache` 與 `CheckAgainstModels` 搬到 `Models.hpp`；core 不再連 `GYO::Window`；停止聲音用最後一次 `Update` 的時間。沒拆成 session 與 preview，見〈後續〉 |
| 純 9、設 nit：`ModelEventsText` 失敗時回空字串；`roundtrip` 不一致時回 0 | 修。改回傳 `Result<std::string>`；`roundtrip` 不一致時回 4（CLI 測試 `roundtrip_other_layout`） |
| 純 10：聲音的 wrap 靠外部推斷；`LeadRounds` 沒有上限；回到靜止姿勢時聲音不停 | 修。由 course 的起點與時鐘推算該在的位置，不再用 wrapped；每次更新最多送 `mostPerUpdate` 個（mixer 的佇列）；長度是 0 時一律停。測試：〈However far a sound leads…〉〈…the rest pose stops〉 |
| 純 11：操作名稱與參數名稱散在各處；`Find` 沒檢查；`ExitCode` 用了 `default` | 修。名稱集中在 `Operations.hpp` 的 `op::`、`key::`；`Find` 找不到時回用法錯；`ExitCode` 逐一列出 |
| 純 13：寫死的值 | 取樣率改用 `Audio::kSampleRate`；檔名後綴改用常數；`group` 的說明不提遊戲。版面數字與顏色沒改 |
| 純 14：重複程式 | `At()`（錯誤前面加位置）一處；`Exists` 只剩 Commands 與 Viewer 各一個小包裝 |
| 純 15、設（測試）：GUI 測試沒驗「有沒存的改動時不關」，也沒驗 mesh 數目 | 補。測試從 `src/gui/ViewerAccess.hpp` 取得 viewer，照 voxel 的 `SessionOf` 做法；加上「沒存時不關」「每個 mesh 一個 draw」「換模型後換掉 entity」 |
| 設 nit：New／Open 不問就丟掉沒存的改動 | 不改。audio_editor 也只在關窗時問（`imgui_tool_window` 的 `CloseGuard`） |
| 設 nit：骨架不是 M-5 的細方塊 | 已記在〈和宣告不同的地方〉 |
| 設（測試）：第 7.7.5 節的「只有骨架的模型」GUI 案例 | 沒做：沒有只有骨架的 FBX fixture，也不能自己做一個 |

本批自己寫的測試，以下因為 API 或作法改了而改寫；判定的性質不變：

- 〈A save is refused for an event after the clip's end…〉：事件現在加的時候就被拒，沒辦法再經 `AddEvent` 做出超過長度的事件。改成從檔案開一份對不上模型的文件（開得了、`Problems()` 有一條），再確認存檔被拒、沒寫檔。加上「模型沒有這個 clip」的情形。
- 〈-0.0 keeps its sign…〉：`ModelEventsText` 改回 `Result`，原本的 `.empty()` 改成檢查錯誤碼。
- `SoundPlayback` 的兩個測試：API 改了（`SoundSchedule`、`PlaybackClock`、`SoundTiming`），聲音也改成進入 horizon 才送，所以改寫成多次 `Update`；「一輪送一次」「跳轉重來、太晚不送」「迴圈提前送」「暫停停、clamp 到底不停」都保留。
- 突變：`tools-model-gain-range` 的 `find` 跟著變數名改；`tools-model-missing-file-refused` 跟著程式搬到 `Models.cpp`。兩條的替換與 `expect` 都沒改。

新增 6 條突變，每條守一項上面的修正：`tools-model-open-model-no-clip`、`-path-not-normal`、`-leading-sound-dropped`、`-model-not-reread`、`-edit-past-end`、`-roundtrip-layout-accepted`。

## 修訂 4 (c) 的實作

使用者核准修訂 4 的 (a)(b)(c)（HANDOFF `v8-arch-gyo2-1212-t3-rev4-approved`，主會話轉達）。(a)(b) 在核准前已經是實作的樣子；這次做 (c)：

- `clips`、`sounds` 必填、可以是空的：讀檔本來就要求兩個都在。這次補上測試〈clips and sounds must be there and may be empty〉。
- 路徑每一段不可空、不可是 `.`，`..` 只能連續放在開頭：在 `CheckReference` 加上，開檔與存檔都經過它。
- `..` 超過根：`ResolveReference` 原本默默停在根，改成拒絕（`InvalidReference`）。
- `(model, clip)` 照寫出的字串比、大小寫不同算不同：`FindClip` 本來就是字串相等。這次補上測試。
- `-0` 視為 0、原樣寫回：`Seconds()` 用 `>= 0`，本來就通過。這次補上 `sync_seconds` 的 `-0` 與檢查的測試。
- 宣告：第 7.7.3 節的表與「路徑的寫法」、第 7.7.4 節的兩列照改，修訂 4 標成已核准。
- 新增 4 條突變：`tools-model-path-dot-kept`、`-path-inner-up-kept`、`-path-above-root`、`-negative-zero-refused`。

## 改判定的檢證：`tools-model-path-absolute` 的 `expect`

加了路徑段的規則之後，這條突變判成 `wrong_failure`。突變的內容是「絕對路徑不拒絕」，測試還是失敗了，只是不在 `expect` 寫的那一句。看過結果才改，所以算改判定。

改法：測試〈A path is refused when it is absolute…〉裡，磁碟代號的情形原本是 `CHECK_FALSE(CheckModelEvents(events))`，改成 `auto drive = …; REQUIRE_FALSE(drive); CHECK(code == InvalidReference)`。`expect` 從 `REQUIRE_FALSE\( checked \) is NOT correct` 改成 `REQUIRE_FALSE\( drive \) is NOT correct`。`cases` 跟著測試改名，從 `*absolute or has a backslash*` 改成 `*A path is refused when it is absolute*`；doctest 用逗號切 filter，所以不能寫成新名字裡帶逗號的那一段。

1. 原本守的性質：以 `/` 開頭的路徑會被拒絕。
2. 放寬了什麼：`/assets/a.fbx` 現在有兩條規則會拒絕：絕對路徑，以及第一段是空的。拿掉其中一條，另一條還擋得住，所以絕對路徑規則對 `/` 開頭的情形不再是唯一的守門。
3. 收緊了什麼：磁碟代號（`C:/…`）只有絕對路徑規則會拒絕，`C:` 這一段本身合法。原本這一行是 `CHECK_FALSE`，現在改成有名字的 `REQUIRE_FALSE(drive)`，加上錯誤碼。突變現在指到這一行。
4. 原本的斷言是否仍有別的判定守住：`/assets/a.fbx` 的斷言（`REQUIRE_FALSE(checked)`、錯誤碼、位置）還在測試裡，現在由「段不可空」守住。拿掉絕對路徑規則時，`/` 開頭的路徑仍被拒絕，只是錯誤訊息從「an absolute path」變成「an empty or '.' name」。訊息的文字沒有測試，這是缺口，但訊息只是說明，不是格式規則。
5. 根據與證據：改後的 6 條相關突變紀錄在主 checkout 的 `build/evidence/v8-arch-gyo2-tools-model/mutations-rev4c.log`（6/6 killed）。改前那一輪的紀錄被這份覆蓋了，執行器也只印判定。所以另外手動套上同一個突變、跑這個測試，輸出存在 `path-absolute-mutant-output.log`（同一個資料夾）：4 個斷言裡 3 個通過（`/` 開頭的那三個），只有 `REQUIRE_FALSE( drive )` 失敗。第 2、4 點因此有輸出可查。程式在 `tools/model_viewer/src/References.cpp` 的 `CheckReference`。


審查修正後（修訂 4 (c) 之前），本機 macOS arm64：

- `ctest -R "gyo_model_viewer|naming"`：gui 變體 5/5、cli 變體 4/4 通過。doctest：`gyo_model_viewer_tests` 46 個 case、471 個斷言；`gyo_model_viewer_gui_tests` 4 個 case、57 個斷言。
- 突變（`build/target/_build/model-cli`）：18/18 killed。證據：主 checkout 的 `build/evidence/v8-arch-gyo2-tools-model/mutations-review-fixes.log`。`tools-model-roundtrip-layout-accepted` 跑 CLI 測試腳本，那時要用 cli 變體的建置目錄（Linux 重跑後改成用預設變體，見下面），只在 darwin／linux 跑。

修訂 4 (c) 之後，本機 macOS arm64：

- `ctest -R "gyo_model_viewer|naming"`：gui 變體 5/5、cli 變體 4/4 通過。`gyo_model_viewer_tests` 48 個 case、511 個斷言。
- 突變：22/22 killed（`mutations-all-22.log`）。

L1，第一次（run 48967923282，`aa9b240ce`）：macos-arm64 通過；linux-x64、windows-x64 失敗。

- linux-x64：測試全部通過，但編譯警告和 baseline 比多了 11 個 `-Wmissing-field-initializers`（GCC 14）。designated initializer 省略了沒有預設成員初始化的欄位（`EventSound::syncSeconds`、`group`，`ClipEvents::events`，`SoundDraft::sound` 等）。本機的 Apple Clang 對 designated initializer 不報這個警告，所以本機沒看到。
- windows-x64：`gyo_model_viewer_tests` 兩個 case 失敗，都是同一個原因。fixture `nailer_v2.model_events.json` 被 checkout 轉成 CRLF，和 viewer 寫出的 LF 逐 byte 比較時不同（〈The fixture in the viewer's layout comes back byte for byte〉、〈model.info and model.roundtrip…〉）。另有一個新警告 C4996：`GuiTests.cpp` 的 `fopen`。
- 修正：
  - `ModelEvents.hpp` 的 aggregate 成員與 `ViewerWindow.cpp` 的 `SoundDraft`，照 repo 既有的 `float x{};` 寫法加上 `{}`。在 `gyo-linux` 的 GCC 14（`gyo-linux-toolchain:l1-20261203-go124`）以最小重現確認：改前報警告，改後沒有。中間格式不變。
  - `tests/model_viewer/fixtures/.gitattributes` 設 `* -text`，同 `tests/voxel_map_editor/fixtures`。
  - `GuiTests.cpp` 改用 `std::ofstream`（binary）。
- 這不是改判定：沒改任何測試的斷言或突變的 `expect`。
- 修正後，本機 macOS arm64：gui 變體 5/5、cli 變體 4/4；`gyo_model_viewer_tests` 48 個 case、511 個斷言；改到的標頭裡的突變 `tools-model-doc-version` 1/1 killed。

L1，第二次（run 48975376069，`bf5902e51`）：linux-x64、windows-x64、macos-arm64 全部通過，CI gate 通過。

Linux 完整重跑（D184，`tests/common/mutation/container_run.py`，`docker --context gyo-linux`）：

- 範圍：`plan --scope changed-files`，base `f76de99c0`（和 `origin/gyo2` 的 merge base）。23 條：`tests/model_viewer/mutations.json` 22 條（`gyo_model_viewer_tests` 21、命令型 1），`tests/common/ci/r0b3_mutations.json` 1 條 `ci-broken-release-selection`（本 PR 改了 `config/tools.csv`）。
- 資源（主會話 12-12 定）：主機上同時有 #498 與 AssetBuilder 的 run。`container_run.py start` 沒有 CPU、記憶體的參數，照 `docker info` 回報的主機大小分配：seed 的並行數＝CPU − 2，一段拿 CPU − 2 與記憶體 − 4 GiB。照預設會吃掉整台主機。所以用包裝程式 `limited_container_run.py`（從 AssetBuilder 卡的那支複製，只改說明）：import `container_run`，只把 `docker info` 的回答換成 4 CPU／8 GiB。送進容器的 `container_run.py` 是 repo 原檔（`tool_sha256` 照記）。結果是 seed 並行 2，一段 `--cpus 2.0 --memory 4g --network none`（`docker inspect` 確認過）。`classify`、`clean` 也經包裝程式跑。
- 第一次（head `2661114da`）：**NOT VALID**。r0b3 的 1 條 killed；model_viewer 那份的 baseline 失敗（exit 2），22 條沒有結果。原因是命令型突變 `tools-model-roundtrip-layout-accepted` 把 cli 變體的執行檔路徑（`{build}/../../_tools/model_viewer/bin`）寫死了。那個路徑只在我本機另建的 cli 建置成立；容器用 `test` preset，是預設的 gui 變體，沒有那個檔（`help: expected 0, got no such file or directory`）。跑完 `clean`，證據改名留在主 checkout 的 `build/evidence/v8-arch-gyo2-tools-model/tools-model-not-valid-1/`。
- 修正：這條突變改用預設變體的執行檔 `{build}/../../toolchain/bin/gyo_model_viewer`，加 `-DGUI=true`。release 工具的執行檔放在 `${GYO_OUTPUT_ROOT}/toolchain/bin`（`build/cmake/GyoTools.cmake`），從任何 preset 的建置目錄看都是這個相對位置。本機 gui 建置（`build/target/_build/model`）上 baseline 通過，1/1 killed。

改判定的檢證（`tools-model-roundtrip-layout-accepted` 的 `command`）：替換與 `expect` 沒改，但看過結果才改了跑法，所以照五點寫。

1. 原本守的性質：`roundtrip` 寫回的文字和原檔不同時，退出碼是 4（`roundtrip_other_layout`）。
2. 放寬：`-DGUI=true` 時 `CliTests.cmake` 不跑 `no_command`（gui 變體不帶命令會開視窗）。
3. 收緊：沒有。
4. 放寬的那一項仍有別的判定守住：`no_command` 和這條突變守的性質無關；cli 變體的 `gyo_model_viewer.cli`（`-DGUI=false`）照常跑它。突變仍由 `roundtrip_other_layout` 殺掉，`expect` 指的就是這一句。
5. 根據與證據：`tools-model-not-valid-1/seg0/out/tests_model_viewer_mutations_json.log`（改前的 baseline 失敗）；`tests/model_viewer/CMakeLists.txt` 的 `gyo_model_viewer.cli` 以 `-DGUI=$<STREQUAL:${GYO_TOOL_VARIANT},gui>` 登記，gui 變體的 ctest 本來就是這個跑法。

第二次：（跑完補）

## 改判定的檢證：兩條突變的 `expect`

第一輪突變（`build/target/_build/model-cli`）裡，`tools-model-events-unsorted-kept` 與 `tools-model-gain-range` 判成 `wrong_failure`：測試失敗了，但失敗的訊息不是 `expect` 寫的那一句。這兩條 `expect` 是本批寫的，在第一輪之前沒有跑過。看了輸出之後改寫（commit `b80d6bdff` 裡是改後的版本）。

改前與改後：

| 突變 | 改前的 `expect` | 改後的 `expect` |
|---|---|---|
| unsorted-kept | `CHECK( refused(events) == "clips[0].events[1].seconds" ) is NOT correct` | 同一句 `CHECK(...)` 的 `THREW` |
| gain-range | `CHECK( refused(events) == "sounds.magazine_in.gain" ) is NOT correct` | 同一句 `CHECK(...)` 的 `THREW` |

突變下實際的輸出（重現檔見第 5 點）：

- 突變讓文件不被拒絕，所以 `tests/model_viewer/DocumentTests.cpp:106` 那個 lambda 裡的 `REQUIRE_FALSE(checked)` 失敗並拋出。
- 外面那一句 `CHECK(refused(events) == …)`（unsorted 在 `:113`，gain 在 `:135`）因此回報 `THREW`，不是 `is NOT correct`。

五點：

1. **原本守的性質**：
   - unsorted：順序錯的事件要被拒絕，而且錯誤指到 `clips[0].events[1].seconds`。
   - gain：增益超過 `kMaxGain` 要被拒絕，而且錯誤指到 `sounds.magazine_in.gain`。
   - 不過改前那一句只有在「拒絕了，但位置寫錯」時才會出現。這兩個突變都是讓檢查不拒絕，所以改前的 `expect` 本來就對不上這兩個突變。這是寫的時候的錯，不是行為變了。
2. **放寬的**：
   - 改後只認「這一句因為裡面拋出而失敗」，不再要求是位置比對不符。
   - gain 有兩句文字相同的 `CHECK`（`:135` 上限、`:137` 下限）。正規式分不出是哪一句。實際上 `:106` 的 `REQUIRE_FALSE` 是 fatal，在 `:135` 就結束這個測試案例，`:137` 不會跑到，所以只可能對到 `:135`。
3. **收緊的**：
   - 改後的 `expect` 只對到 `THREW`。`refused` 這個 lambda 只有一個地方會拋出：`REQUIRE_FALSE(checked)`，也就是文件沒被拒絕的時候。
   - 「不拒絕」這件事指到了確切的那一句，比對 `:106` 的 `REQUIRE_FALSE` 更具體：`:106` 是同一個測試案例裡所有 `refused(...)` 共用的。
4. **原本那條斷言是否仍有別的判定守住**：
   - 「錯誤的位置」這一半，由同一句 `CHECK` 在正常（沒有突變）的執行裡守住：正常執行時它比對 detail 字串。
   - 但沒有任何突變會讓檢查「拒絕了卻指錯位置」，所以位置字串的正確性沒有突變在檢驗。
   - 這是突變覆蓋的缺口，不是測試的缺口：測試有斷言，只是沒有突變去證明它抓得到。第 7.7.6 節沒有把「錯誤位置」列成獨立的決定，所以本批不加突變。如果要補，例如把 `At(eventAt, "seconds")` 改成指上一個事件的突變，交主會話判。
5. **根據與證據**：
   - 主 checkout（不進 git）的 `build/evidence/v8-arch-gyo2-tools-model/`：
     - `mutations-first-run.log`：第一輪 10/12 的輸出。
     - `wrong-failure-reproduction.log`：兩個突變各自套上後，只跑 `*rules of a document on its own*` 的輸出，有 `:106` 的 FATAL 與 `:113`／`:135` 的 `THREW`。
   - 改後兩條只重跑這兩個突變（`--only`）：2/2 killed。
   - 程式碼與突變清單是 `b80d6bdff` 的 `tests/model_viewer/DocumentTests.cpp:104-137` 與 `tests/model_viewer/mutations.json`。

## 修訂 5 的實作（路徑全交 Engine）

使用者推翻修訂 4 (c) 的路徑部分（`v8-arch-gyo2-1213-tools-use-content-path`），修訂 5 第二版核准（`v8-arch-gyo2-1213-t3-rev5-e1-e2`；使用者在 side chat 判「這裡不用所有都參考，看看那一個做法適合我們」後回「可以。」，E2 照使用者的判定改形狀）。中間有一次主會話誤核准又撤回：`5a431c907` 在撤回前已 push，`1d4cea954` 把宣告標回「待核准」，核准後由 `497fc559a` 接著改，沒有 revert。

Engine（先寫、先過，commit `5a431c907`、`497fc559a`）：

- E1 `Asset::ReferencePathTo`：`ResolveReferencePath` 的反向，最短的引用。測試：例子表、不是內容路徑時為空、往返性質。突變 3 條。
- E2 `IO::FS::NativePathWithin`：`IsNativePathWithin` 的解析抽成這個函式，回傳根下的名字，不在根下時回 `PathEscapesRoot`。`IsNativePathWithin` 改成呼叫它，對外行為與原有測試不變。第一版做成平行的 `NativePathBelow`，依使用者的判定改掉。
- 本機（macOS）：`gyo_asset_tests` 的 `path:*`、`gyo_io_tests` 全過；asset 突變 11/11、io 突變 16/16 killed（io-within-case 只在 Windows 跑）。

工具：

- `References`：刪掉 `CheckReference`、`NormalPath`、`ReferenceTo`、`ResolveReference` 與 `Split`、`Append`、`Join`、`SameName`、`MadeAbsolute`。留下 `ContentPathOf`（`NativePathWithin`＋`IsRelativeContentPath`）、`FileOf`（`JoinContentRoot`）、`ResolveReferences`／`ReferencesTo`（逐欄位交給 `ResolveReferencePath`／`ReferencePathTo`）。`ResolveReferences` 解析後再跑一次 `CheckModelEvents`，同一個模型寫成兩種寫法時拒絕。
- `CheckModelEvents` 不再檢查路徑的寫法（要知道文件的位置才能判，交給 `ResolveReferences`）。
- `Viewer`：多了內容根（`SetContentRoot`）；作者給的檔在入口轉成內容路徑，內部只有內容路徑；讀寫檔經 `FileOf`。`ModelCache` 帶內容根；`PreviewSounds::Load` 分開「名字」與「檔」。
- CLI：`info <文件> --content <根>`（模型不必給）、`roundtrip <文件> --content <根>`（必填）。視窗：`--content`、File > Content root（資料夾對話框）、操作 `model.set_content_root`。
- 測試：都放在內容根下；新增「根外的檔拒絕、不寫」「換內容根丟掉文件與模型」「同一個模型兩種寫法」「作者給的檔換成內容路徑」；CLI 測試加 `--content`、根外的文件、缺 `--content`。

## 修訂 5 的純淨審查

`pure-code-reviewer`，Opus／high（Fable 全停，照規則改用 Opus），範圍 `09b97c42b..5173ced2b` 的程式與測試。8 項，處理如下：

| # | 指出 | 處理 |
|---|---|---|
| 1 | 宿主路徑與內容路徑都是 `std::string`；`EventSound::sound` 一欄兩用；`SaveDocument` 繞回宿主路徑再解析一次 | `SaveDocument` 改成直接寫內容路徑（`WriteDocument`）。強型別是跨 Engine 的設計（Engine 的內容路徑也是字串），列〈後續〉 |
| 2 | 判定用 OS 解析後的路徑（`NativePathWithin`），存取用字面接（`JoinContentRoot`）；根內指向根外的連結選不到、根內的連結會被寫成解析後的名字 | 不改：E2 的形狀是使用者剛定的（解析父目錄、連結先於 `..`）。轉主會話 |
| 3 | 視窗收「有檔、沒有 `--content`」這個注定失敗的組合；`--content` 只能放第一個；兩套解析器 | 改：視窗的字也交給 `Shell::ArgumentsFromCommandLine`（`key::kContent`），有檔沒有 `--content` → 用法錯誤（2）。不採「往上找 `content.json`」（修訂 5 已拿掉） |
| 4 | `roundtrip` 比的是照原樣寫回，不是存檔真正寫出的（`./a.fbx` 會說相同，存檔卻變 `a.fbx`） | 改：比 `ReferencesTo(resolved, path)` 寫出的文字。CLI 測試加 `./models/t.fbx` 的文件：`roundtrip` 4、`info` 0 |
| 5 | 換內容根不問就丟掉沒存的改動；重置在三處各寫一份；根不轉絕對；聲音草稿留著舊根的檔 | 重置抽成 `ResetDocument`；根用 `OS::Files::MakeAbsolute` 存；換根時清掉聲音草稿。不問就丟掉：和 New／Open 同一件事，已在〈後續〉 |
| 6 | `IsNativePathWithin` 經錯誤碼判斷；名字像述詞；根下的名字沒有 UTF-8 形式時行為變成 `InvalidPath` | 不改：使用者定的形狀（`IsNativePathWithin` 呼叫它、看成不成功）。UTF-8 那點轉主會話 |
| 7 | `ContentPathOf` 把 `InvalidPath` 歸成 `ReadFailed` | 改：歸成 `InvalidReference`；測試加命名空間前綴與空字串 |
| 8 | `ModelCache` 的空根預設值；`Exists` 兩份；Engine 錯誤丟掉路徑；`ResolveReferences` 也做驗證 | 前三項改（拿掉預設值、`FileExists`、帶上 `utf8Candidate`）。第四項不改：解析後的形態才判得出同一個模型，標頭已寫明 |

修正後本機（macOS）：`ctest -L "cpu|shader"` 298/300，`gyo_os_tests` 與 `os.wake_fallback` 逾時。這兩條的程式（engine/os）這次沒改、前一輪 300/300 時通過；當時機器 load average 約 95–125（別的會話在編譯），判為負載造成，未確認，以 L1 為準。
L1（run 49001699072，`5173ced2b`）：macos-arm64、windows-x64 通過；linux-x64 的測試全過（325、12、29、280），但「和基準比編譯警告」失敗：GCC 的 `-Wmissing-field-initializers` 指出 `Commands.cpp` 的 `ReadDocument{.contentRoot = …}` 只給一個成員。改成先宣告再逐欄賦值。
工具突變重跑 21/21 killed（`mutations-rev5-review.log`；`tools-model-root-keeps-document` 因重置抽成 `ResetDocument` 改了 `find`／`replace`，守的性質不變）。第 2、6 點與對話框回傳的路徑會不會解析連結（SDL 不解析，AppKit 未確認）已轉主會話，等使用者定。

## 修訂 5 之後（12-13）

- L1（run 49008925621，`789edd6a5`）三平台通過、CI gate 通過；Package trial（run 49008931188）通過。本機 `gyo_os_tests`、`os.wake_fallback` 逾時（上一節）：L1 三平台都過、這批沒改 engine/os，判為本機負載。
- 宣告 §7.7 的 E2 段補上兩件待定（`05b78e20c`）：A（字面）／B（維持），與大小寫和磁碟不同時回報（`CaseMismatch` 暫定，照 Godot `drivers/windows/file_access_windows.cpp:192`、`drivers/unix/file_access_unix.cpp:112` 的偵測後警告）。
- **路徑部分暫停**（使用者定，主會話轉達；HANDOFF `v8-arch-gyo2-1213-tools-interaction-research`，`2efc93c79`）：E1、E2、`CaseMismatch`、內容根併進研究卡「工具與 Engine 的交互模式」。使用者原話：「獨立的工具沒有Engine asset 管理的能力」「專業的工具有素材管理的概念，但是我們還沒到那個程度」。已推送的 commit 不 revert，去留等研究卡；路徑相關的程式不動，Linux 完整重跑與核准頁也等那之後。
- 用詞：工具這邊講「讀寫中間文件」；save／load 是遊戲那邊的詞。

## 改判定的檢證：修訂 5 改掉的路徑判定

`tests/model_viewer/DocumentTests.cpp` 的〈A path is refused when it is absolute, …〉改成〈A path is resolved by engine/asset …〉；突變 `tools-model-path-absolute`、`-path-backslash`、`-path-not-normal`、`-path-dot-kept`、`-path-inner-up-kept`、`-path-above-root` 拿掉，換成守工具接線的 5 條。

1. **原本守的性質**：一個檔只有一種寫法（拒絕 `./`、中間的 `..`、空段），絕對路徑與 `\` 拒絕，`..` 不超過磁碟的根；工具自己的路徑演算法照這些規則運作。
2. **放寬的**：`./a.fbx`、`x/./a.fbx`、`x/../a.fbx`、`../x/../a.fbx` 改成收（修訂 5 已核准的格式變更，宣告 §7.7 修訂 5 的清單）。「一種寫法」不再由讀檔守；改由「解析後比內容路徑」守同一個檔不重複。
3. **收緊的**：含 `:`、控制字元、`..` 超過內容根（不是磁碟的根）改成拒絕；根外的檔不能開、不能存。
4. **放寬的性質是否仍有別的判定守住**：絕對路徑、`\`、空段、超過根，仍在新測試的拒絕清單裡（`DocumentTests.cpp` 新測試），由 Engine 的 `ResolveReferencePath` 判；Engine 那邊有自己的突變（`ar-ref-absolute`、`ar-ref-above-root`、`ar-ref-dotdot`、`as-path-backslash` 等）。拿掉的 6 條突變守的是已刪掉的工具程式碼，那些程式碼不存在了。同一個檔不重複由 `tools-model-resolved-unchecked` 守。
5. **根據與證據**：宣告 §7.7 修訂 5；突變記錄在主 checkout 的 `build/evidence/v8-arch-gyo2-tools-model/`（`mutations-e1-asset.log`、`mutations-e2-io-within.log`、`mutations-rev5-tool.log`）。

另外兩條 Engine io 突變（`io-within-any-name`、`io-within-root-not-utf8`）只是因為函式搬動改了 `find`／`replace`，守的性質與 `expect` 不變。

新寫的 `tools-model-model-outside-root` 第一輪判成 `wrong_failure`：突變讓 `OpenModel` 直接用作者給的路徑，那個路徑接在內容根後面讀不到，回 `InvalidModel`，所以 `REQUIRE_FALSE( model )` 照樣成立，失敗的是下一句錯誤碼的比對。`expect` 是本批寫的、第一輪前沒跑過，改成錯誤碼那一句（`CHECK( model.error().code == ErrorCode::InvalidReference )`）。它守的性質（根外的檔以 `InvalidReference` 拒絕）不變；重跑 1/1 killed（`mutations-rev5-outside-rerun.log`）。工具突變合計 21/21 killed。

其他：

- 主會話轉來（依使用者「Engine 有就用」，Plugin 本身有的也一樣）：`plugins/imgui` 的 `gyo_imgui` 加進 Dear ImGui 內建的 `misc/cpp/imgui_stdlib.cpp`（和 Dear ImGui 其他原始碼一樣關掉警告），model_viewer 自寫的 `InputString`／`ResizeString` 換成 `ImGui::InputText(label, std::string*)`。audio_editor 的那份由物品編輯器卡換。
- 本機（macOS，`build/target/_build/model`）：`ctest -L "cpu|shader"` 300/300 通過。

## 修訂 6 的實作（交互模式 A）

使用者定「工具交互模式選 A」（HANDOFF `v8-arch-gyo2-1213-tools-mode-a-499-ea`，gyo2 `7ec182f42`；研究卡 #511 第 6～8 節）。宣告 §7.7 修訂 6（`787f9de44`，主會話核對後放行）、共同條款 §5.0（P15）。

- **Engine**（`f91486b73`）：
  - E1 `ReferencePathTo`、E2 `NativePathWithin` 撤掉：相關的 8 個檔取回 `5a431c907^` 的內容（分支上改過它們的只有本卡的 `5a431c907`、`497fc559a`、`905d10665`），不 rebase。`IsNativePathWithin` 回到原本的實作與契約。
  - IO 層新增 `RelativeNativePath(target, baseDirectory)`（`NativeFileSystem.hpp`）：兩邊 `MakeAbsolute`＋`RemoveDotSegments`，只看寫法、不解析連結；名字用 `SamePathComponent` 比；Windows 的共用（`//server/share`）算根的一部分；不同磁碟或共用 → `InvalidPath`。
  - 測試 6 個（`UserFilesTests.cpp`），其中「接回資料夾是同一個檔」用 `std::filesystem::lexically_normal` 當獨立的判準（兩邊後面各接一個名字，避開 `lexically_normal` 留下的結尾 `/`）。
  - 突變 6 條（`io_user_files_mutations.json`）：本機 4/4 killed，`io-relative-bytes`、`io-relative-any-root` 只在 Windows 跑（`mutations-rev6-io.log`）。
- **工具**：
  - 拿掉內容根：`--content`、`model.set_content_root`、`key::kContent`、`DialogPurpose::ContentRoot`、視窗的選內容根與面板那一行、`SetContentRoot`／`ContentRoot`／`File`／`ContentPath`、`ContentPathOf`、`FileOf`、`FileExists`、`ModelCache` 的根、`info`／`roundtrip` 的 `content`、`inspect` 的 `content_root`。只為內容根改過的 `Models`、`Sounds`、`Gui.hpp`、`RunViewer.cpp` 取回修訂 5 之前的內容。
  - 路徑一進來由 `AbsolutePath`（`MakeAbsolute`＋`RemoveDotSegments`）變成絕對、去掉 `.`／`..` 的宿主路徑。`ResolveReferences` 用文件的資料夾（`Path::Parent`）接上引用再 `RemoveDotSegments`，絕對的引用或走到檔案系統根之上的拒絕；`ReferencesTo` 用 `RelativeNativePath`。`(model, clip)` 不重複仍在解析後的形態上比。
  - 留下修訂 5 之後和路徑無關的修正：`roundtrip` 比存檔真正寫出的文字、視窗的字交給 Shell 的解析（只剩可省略的檔）、`WriteDocument`、`ResetDocument`、`imgui_stdlib`、`CheckModelEvents` 不查路徑寫法。
  - 測試：`TestSupport`、`GuiTests`、`OperationsTests`、`EditingTests`、`CliTests.cmake` 取回修訂 5 之前的內容（宿主路徑），再加回 `./models/t.fbx` 的 CLI 檢查（`roundtrip` 4、`info` 0）。`ReferenceTests` 照新的函式重寫；`DocumentTests` 的路徑測試改寫（下一節）。
  - 突變：拿掉內容根的 4 條（`tools-model-root-itself-taken`、`-model-outside-root`、`-stamp-not-under-root`、`-root-keeps-document`），加 4 條（`-resolve-ignores-folder`、`-writes-absolute`、`-absolute-reference-taken`、`-given-not-absolute`）。第一輪 19/21：兩條 `no_case`，不是存活。`-absolute-reference-taken` 的 `cases` 含逗號，被當成兩段；`-resolved-unchecked` 還指著修訂 5 的測試名。改 `cases` 後重跑 2/2 killed，合計 21/21（`mutations-rev6-tool.log`、`mutations-rev6-tool-rerun.log`）。
- README：拿掉內容根，寫明引用的讀寫與「是不是遊戲能用的內容由 AssetBuilder 判」。
- 本機（macOS）：`ctest -L "cpu|shader"` 第一輪 299/300，`os.boundary_guard` 擋下測試裡的 `#ifdef _WIN32`（R2：平台巨集只在 OS 層）。改成執行時判斷：io 的測試用 `OS::Files::IsAbsolutePath("C:/x")`，工具的測試用 `std::filesystem::path("C:/x").is_absolute()`（工具測試不直接連 `gyo_os`）。修正後 300/300。

## 修訂 6 的純淨審查

`pure-code-reviewer`，Opus／high（Fable 全停），範圍 `787f9de44..724de583e` 的程式與測試。9 項，處理如下：

| # | 指出 | 處理 |
|---|---|---|
| 1 | 讀和寫對「文件的資料夾」用了不同的規則：寫用 `Path::Parent`（字串），文件在檔案系統根時給 `RelativeNativePath` 空字串（POSIX 存不下），在磁碟根時給 `C:`（Windows 被 `MakeAbsolute` 當成那個磁碟的目前目錄，寫出 `../../a.wav`，存得下卻打不開） | 改：兩邊都用 `<文件>/..`，由 Engine 的 `RemoveDotSegments` 處理根（`RelativeNativePath` 內也是它），不再用 `Parent`。測試加〈A document at the file system's root …〉。沒有新增 Engine 介面 |
| 2 | 「轉絕對、去 `.`／`..`」工具與 Engine 各一份；工具的收 `//?/` 前綴，Engine 的拒；UNC 讀時 `..` 越過共用（`RemoveDotSegments` 的簡易 UNC 處理），寫時不越過 | 不改：Engine 的 `Lexical` 公開會多一個公開介面（修訂 6 的放行條件是只多一個）。前綴的檔開得了、存時被拒（錯誤看得到）；UNC 的不對稱只發生在手寫的引用，寫出的引用不會越過共用。列〈後續〉 |
| 3 | 引用的文法由執行的平台決定（`C:/`、`\` 在 POSIX 與 Windows 意義不同） | 不改：使用者選 A，引用合不合法由 AssetBuilder 判（宣告第 5.0 節「判斷的歸屬」）；AssetBuilder 的 `ResolveReferencePath` 拒 `:`、`\` |
| 4 | 「沒有相對路徑」與「不是路徑」共用 `InvalidPath` | 不改：修訂 6 寫明不加錯誤碼，主會話核對過；工具把兩者都報成 `InvalidReference`，訊息帶 Engine 的原因 |
| 5 | IO 層用字串認 UNC 的共用 | 不改：要改 OS 層（`Files.hpp`，主會話交代先問）；同檔的 `HasNamespacePrefix` 也是字串規則。列〈後續〉 |
| 6 | `IsNativePathWithin`（解析連結）與 `RelativeNativePath`（字面）並列；audio_editor 仍用內容根 | 不改：兩者的契約註解寫明比較方式；audio_editor 的內容根由 #508 拿掉（研究卡第 7 節） |
| 7 | 檔的同一性逐位元組比，Windows 上大小寫只差的算兩個 | 不改：宣告修訂 6 寫明，和 AssetBuilder 一致；大小寫交 AssetBuilder（研究卡第 8 節） |
| 8 | `Exists` 兩份 | 改：`detail::FileExists`（`FileAccess.hpp`）一份 |
| 9 | GUI 測試用 `path.string()`（Windows 不是 UTF-8）；平台判斷兩種寫法；roundtrip 測試依賴 checkout 深度 | 第一項改（`generic_u8string`）。第二項不改：工具測試不連 `gyo_os`，用標準庫判斷。第三項不改：解析不要求檔存在，任何 checkout 的深度都超過 3 層 |

修正後本機 `ctest -L "cpu|shader"` 300/300；find 在改動檔案裡的工具突變 10 條重跑，10/10 killed（`mutations-rev6-review.log`）。

## #502 審查轉來的兩件（主會話 12-13）

#502（item_editor）的審查順帶看了 model_viewer，主會話轉來兩件：

1. **`SaveDocumentAs` 存回自己的檔時不查磁碟上的變更（bug）**。`SaveDocument` 會比 stamp，`SaveDocumentAs` 直接寫：用另存新檔、指到自己的檔，就把別人改過的內容蓋掉。照順序處理：重現 → 失敗的測試（〈Saving as the document's own file by any name is a save〉，自己的名字與 `models/../` 兩種寫法，第一次跑停在 `REQUIRE_FALSE( saved )`）→ 修。修法和 #502 相同：目標是自己的檔（Engine 的 `IsNativePathWithin(目標, 文件)`，名字照 OS 解析後比）就走 `SaveDocument`。`Viewer.hpp` 的註解同時拿掉修訂 6 已不存在的「內容根」一句。
2. **沒選聲音時，聲音對話框從文件本身開始**，應從文件的資料夾開始。把視窗的 `DialogFor` 抽成 `gui::DialogFor`（`ViewerAccess.hpp`，測試看得到），聲音那格改成 `Path::Parent(文件)`；GUI 測試加〈A dialog for a sound starts in the document's folder …〉。

突變加兩條：`tools-model-save-as-own-skips-check`、`tools-model-sound-dialog-at-document`；連同 `tools-model-save-stale-accepted` 重跑，3/3 killed（`mutations-502-review.log`）；本機 `ctest -L "cpu|shader"` 303/303。

順帶記一件：doctest 的 `-tc` 以逗號分隔名字，名字含逗號的測試用 `-tc` 或突變的 `cases` 都選不到（第一次「重現」其實跑到別的案而通過）；新測試的名字不放逗號。

## 修訂 7 的實作（路徑換算收進 Engine IO）

宣告第 7.7 節修訂 7、第 5.0 節（使用者核准 A，「照建議」，HANDOFF `v8-arch-gyo2-1213-tools-path-helpers-engine-io`；主會話核對放行）。12-13 開工。

- **Engine（`65c4e5fda`，先推給 #502）**：`NativeFileSystem.hpp` 加 `AbsoluteNativePath`、`NativeReferenceTo`、`ResolveNativeReference`。
  - `Lexical` 改成建在 `AbsoluteNativePath` 上（空字串、命名空間前綴兩邊一起拒）。
  - 文件的資料夾是 `<文件>/..`，只在這三個函式裡算。
  - 引用的「絕對」：開頭 `/`、`\`、ASCII 字母＋`:`，每個平台一樣（`StartsAbsolute`）。
  - 宣告之外多做的一件：讀時 `..` 不越過 Windows 共用（`RemoveDotSegments` 只把 `//` 當根，`//server/share/doc/../../x` 會變成 `//server/x`）；解析後的根要和文件的根相同（`SameRoot`），否則 `PathEscapesRoot`。這補上修訂 6 純淨審查第 2 點裡 UNC 的讀寫不對稱，不加公開介面。
  - 測試 5 件；突變 6 條（`io-reference-*`），`io-relative-dots-kept` 的 `find` 跟著搬到 `AbsoluteNativePath`。本機 6/6 killed；`io-reference-share-left` 只在 Windows（`mutations-rev7-io.log`）。
- **model_viewer**：
  - `References`：路徑運算全換成 Engine 的三個函式；`AbsolutePath` 只剩錯誤型別的轉換。
  - **壞的引用不擋開檔**：`ResolveReferences` 回 `ResolvedReferences{events, broken}`；讀不出的引用保留原文、記下位置與原因。`ReferencesTo(events, document, broken)` 對壞引用照原文寫回（以文字比）。
  - `Viewer`：`BrokenReferences()`（文件還留著的那些）；壞引用不找檔、不載入模型、不試聽，`CheckAgainstModels` 加 `unread` 參數跳過它們；開檔時第一個 clip 的模型是壞引用就不顯示。作者重選那一欄後就不再是壞引用。
  - `info` 列出壞引用；`roundtrip` 把壞引用照原文寫回，逐字比較照舊；`model.inspect` 加 `broken_references`；視窗在「Files not found」上面列「Broken references」。
  - 測試：`ReferenceTests`（六種壞引用的寫法在每個平台都保留原文、另存他處時壞引用不變）、`EditingTests`〈A document with a broken reference opens …〉、`CliTests.cmake` 的 `info_broken`、`roundtrip_broken`。
  - 突變：照新程式改寫 5 條的 `find`（`tools-model-absolute-reference-taken` 改成 `tools-model-broken-fails-document`），加 `tools-model-broken-rewritten`、`tools-model-broken-read`。改到的檔上的工具突變 14/14 killed（`mutations-rev7-tool.log`）。
- **merge origin/gyo2**（`354a4ed1c`，含 #514，Linux 重跑要用 `start` 的資源參數）：沒有衝突，merge commit `56b24314c`。之後本機 `ctest -L "cpu|shader" -j 6` 300/303：`naming.guard`、`gyo_os_tests`、`os.wake_fallback` 在 60 秒逾時。單獨重跑 `naming.guard` 58 s 通過，另兩個仍逾時；當時機器負載平均 122～140（`uptime`，大部分是別的建置的 clang）。`gyo_os_tests -d` 直接跑：93 案全過，只有〈OS wake signal loses no signal sent while the waiter checks its flag〉用了 199 s（壓力測試，受負載影響），其他都在 0.2 s 以下。修訂 7 沒有動 OS 層；判定交 L1。

## 修訂 7 的純淨審查

`pure-code-reviewer`，Opus／high（Fable 全停；有 Engine 公開介面，算機制級），範圍 `3fcf2d205..07eeda017` 的 engine／tools／tests（不含 merge 進來的 gyo2）。8 項。主會話從 #502 讀程式也發現第 1 項，並裁定第 3 項的做法（C）。bug 都先寫失敗的測試再修：

| # | 指出 | 處理 |
|---|---|---|
| 1 | 壞引用以字串認，和宿主路徑在同一欄：(A) 文件裡手寫的絕對路徑被判成壞引用，作者照提示重選同一個檔，得到的字串和原文一樣，仍被當成壞引用、存檔照原文寫回；(B) 另一欄的好引用解析後剛好等於某個壞引用的原文，也被當成壞引用 | 改（bug，主會話 #502 也發現）：壞引用按欄位記（`PathField`：preview mesh、(model, clip) 的模型、事件的聲音），不按文字；標記放進 `EventHistory` 的每個狀態，跟著 undo 走；作者設定過那一欄（`SetSound`、`SetPreviewMesh`；模型是 `OpenModel` 選了同一個檔 → `ChooseModel`）就清掉，新值和原文一樣也清。`IsBroken`（文字比對）拿掉。測試〈A broken reference chosen again as the same file …〉（含 undo／redo）、〈A broken model reference opened again …〉、〈A path another member resolves to is not broken …〉 |
| 2 | 第一個 clip 的模型是壞引用時，上一份文件或 `OpenModel` 的模型留著，`AddEvent` 會把事件加到舊模型 | 改（bug）：不讀，`ModelPath()` 是原文、沒有模型與 clip（和「讀不進來」同一種狀態）。測試〈A document whose first model is a broken reference …〉 |
| 3 | Windows 上引用中間的 `\` 不被當分隔：`..\..\..\x.wav` 逃過 `PathEscapesRoot`，同一個檔有兩種字串 | 改（主會話裁定 C）：引用裡任何位置有 `\`，所有平台都是 InvalidPath（壞引用，文件照開）；`NativeReferenceTo` 不寫出含 `\` 的引用（POSIX 上名字含 `\` 的檔 → InvalidPath）。理由：文件是跨平台資料，看平台換 `\` 會讓同一份文件在 Windows 與 Linux 指向不同的檔；寫入端只產生 `/`；glTF 的 uri（RFC 3986）、Godot 的 `res://` 也只用 `/`。判斷不看平台，突變每個平台都跑 |
| 4 | 壞引用三種形狀：`unread` 字串清單各複製一份、`CheckAgainstModels` 收清單、`broken_`／`brokenShown_` 的 `where` 會過時 | 改：只剩一種 `BrokenFields`；`CheckAgainstModels` 與 `ReferencesTo` 收它；顯示用的 `BrokenReference` 由 `BrokenReferencesOf(events, broken)` 當場算，`where` 不會過時 |
| 5 | 「可攜的引用」政策放在 `Native` 名下；`std::isalpha` 依 locale；`"1:x.wav"` 照收 | `isalpha` 改成 ASCII 範圍比較。政策的位置不改：修訂 7 寫明、主會話核對過。`1:` 不是磁碟代號，是名字 |
| 6 | UNC 的根是事後再比一次 | 不改：要 `RemoveDotSegments` 認共用才能一次算，動的是既有公開函式；多一次 `AbsoluteNativePath` 只在讀檔時 |
| 7 | `PathsOf` 死碼、`FindMissing` 每次複製整份文件、`ResolveReferences` 永遠成立的檢查 | 改：三處都拿掉（`ForEachPath` 收 const） |
| 8 | `BrokenReference::problem` 只存文字 | 不改：顯示與 `inspect` 只用文字；要依原因分支時再存錯誤碼 |

突變：IO `io-reference-drive-taken`、`io-reference-backslash-taken`、`io-reference-to-unchecked` 的 `find` 跟著改，加 `io-reference-inner-backslash-taken`（每個平台）；本機 7/7 killed、`io-reference-share-left` 只在 Windows（`mutations-rev7-review-io.log`）。工具：`tools-model-broken-fails-document`、`tools-model-broken-rewritten`、`tools-model-broken-read`、`tools-model-chosen-stays-broken` 的 `find` 改到按欄位的程式；加 `tools-model-broken-first-keeps-model`、`tools-model-chosen-model-stays-broken`、`tools-model-marks-not-in-state`（只清標記的編輯不算一步 → 標記不跟 undo）；本機 23/23 killed（`mutations-rev7-review-tool.log`）。相關 ctest（model_viewer、io、boundary_guard、naming）8/8。

### 另存到別的資料夾時的壞引用（主會話 12-13 轉來，#502 審查推出）

- 問題（在 model_viewer 重現）：「走出根」的壞引用照原文寫進新文件；新文件在更深的資料夾時，同一串 `../..` 解得出來，指到作者沒選過的檔。測試〈A broken reference that names a file from where it is saved as is refused〉先失敗（另存成功）。
- 修正（和 #502 同一條規則）：`ReferencesTo` 寫壞引用前先 `ResolveNativeReference(新文件, 原文)`：解得出來 → `InvalidReference`、什麼都不寫；解不出來 → 照原文。絕對、`\`、磁碟代號開頭的在哪裡都解不出來，照寫。存回原處照舊逐字相同。
- 突變：加 `tools-model-broken-names-another`；`tools-model-broken-rewritten` 的 `find` 跟著改。`--only` 的清單檔沒寫成，runner 跑了整份目錄：30 條裡 29 killed、1 條是 `find` 過時（就是 `broken-rewritten`），改好單獨再跑 1/1 killed（`mutations-rev7-save-deeper*.log`）。相關 ctest 6/6。

## Linux 完整重跑（修訂 7，`t3-rev7-final`）

- plan：`container_run.py plan --head 84c8ffc58 --base-ref origin/gyo2 --scope changed-files`，base `354a4ed1c`；64 條（model_viewer 30、IO 22、OS 子系統 11、r0b3 1），5 條只在 Windows。沒有會開 SDL 視窗的測試（主會話問到分段容器的 `SDL_VIDEODRIVER=x11`）：GUI 測試以 `windowed=false` 建 Product，CLI 測試不跑開視窗的那條。
- 開跑前：L1 run 49113500844（`84c8ffc58`）三平台成功；`docker --context gyo-linux ps --filter name=seed` 有 `cse-live` 的 seed，等它結束（1386 s）才開。磁碟一開始量錯地方（暫時容器的 `/` 是 overlay，52 GiB；volume 所在處由主會話量，83.5 GiB），之後以 container_run 自己的量為準。
- `start --seed-jobs 4 --seed-cpus 4 --seed-memory 8 --segments 3 --segment-cpus 2 --segment-memory 4`：seed 14:50Z～15:20Z，tree 13.7 GiB、seed 後剩 70.9 GiB（夠 5 段，照上限 3 段）；三段 15:20Z～15:24Z。
- `collect`：**VALID；執行 59、killed 58、survived 1、wrong_failure 0、stale 0、skipped 5**。
- 存活 `io-within-trailing-kept`（`WithoutTrailingSeparator` 不去掉結尾的空名）：環境造成。殺它的測試〈IsNativePathWithin reads a trailing separator the same way when the OS cannot resolve the root〉把上層目錄的權限拿掉，讓 `OS::Files::ResolvedPath` 失敗、改走詞法比較；分段容器以 root（`id`：uid 0）跑，權限擋不住，兩邊都解析成功，走不到被突變的那一行（測試的註解寫明 superuser 下如此；framework-rework HANDOFF 記了這條測試為何而加）。本 PR 沒動這段程式，`UserFilesTests.cpp` 對 gyo2 只有新增；本機（macOS，非 root）同一條 1/1 killed（`mutations-within-trailing-local.log`）。不改測試、不改突變；分段容器以 root 跑會讓靠權限的測試失效，轉主會話（container_run 的事，不在本卡）。
- 證據：主 checkout `build/evidence/v8-arch-gyo2-tools-model/linux-rerun/t3-rev7-final/`（`summary.txt`、各段 `out/`）。容器與 volume 已 `clean`。

## 改判定的檢證：修訂 7 改掉的開檔判定

修訂 7（宣告第 7.7 節，「壞的引用不擋開檔」）改了測試的判定：`ReferenceTests` 原本斷言絕對引用讓 `ResolveReferences` 失敗，改成斷言保留原文、標成壞引用；突變 `tools-model-absolute-reference-taken` 改成 `tools-model-broken-fails-document`。

1. **原本守的性質**：讀不出的引用（絕對、走出檔案系統的根）不會被當成某個檔：整份文件開檔失敗（`InvalidReference`），作者看到錯誤。
2. **放寬的**：文件照開；讀不出的那一欄保留原文、標成壞引用。
3. **收緊的**：引用裡任何位置的 `\` 在所有平台都讀不出（修訂 6 只看開頭）；`..` 不越過 Windows 共用的根；壞引用另存到別處時，在那裡讀得出來就拒絕存檔（`InvalidReference`、不寫）。
4. **放寬的性質是否仍有判定守住**：「不把讀不出的引用當成某個檔」仍守住：壞引用不找檔、不載入、不試聽（`tools-model-broken-read`、〈A document with a broken reference opens …〉的 `MissingFiles` 斷言），存檔照原文寫、不換算（`tools-model-broken-rewritten`），在新位置讀得出來就拒存（`tools-model-broken-names-another`），作者在視窗、`info`、`inspect` 看到它（`info_broken`）。標記按欄位、跟著 undo（`tools-model-chosen-*`、`tools-model-marks-not-in-state`）。缺口：開檔本身不再報錯，只標出；引用是不是合法內容由 AssetBuilder 判（修訂 6 起，宣告第 5.0 節）。
5. **證據**：主 checkout `build/evidence/v8-arch-gyo2-tools-model/` 的 `mutations-rev7-tool.log`、`mutations-rev7-review-tool.log`、`mutations-rev7-save-deeper*.log`（工具 30 條全 killed）、`mutations-rev7-io.log`、`mutations-rev7-review-io.log`（IO）。

## 改判定的檢證：修訂 6 改掉的路徑判定

`DocumentTests.cpp` 的路徑測試改成〈How a path is written is not the document's rule …〉；`ReferenceTests.cpp` 重寫；`EditingTests.cpp` 拿掉〈A file outside the content root is refused …〉〈A new content root …〉；`OperationsTests.cpp` 拿掉 `model.set_content_root` 與「兩層下的文件被拒」的檢查；上面 4 條內容根的突變拿掉。

1. **原本守的性質**（修訂 5）：工具只收內容根下的檔，引用不超過內容根，名字是內容路徑（無 `:`、`\`、控制字元）。
2. **放寬的**：工具收任何位置的檔；引用可以走出內容根、可以含 `:`、`\`；`./`、中間的 `..` 照收（讀時解析）。這是使用者選 A 的結果（宣告 §5.0「判斷的歸屬」）。
3. **收緊的**：引用是絕對路徑、或 `..` 走到檔案系統的根之上 → `InvalidReference`；另存時算不出相對路徑（Windows 的另一個磁碟）→ `InvalidReference`。
4. **放寬的性質是否仍有別的判定守住**：有，都移到 AssetBuilder。中間文件進遊戲前，AssetBuilder 用 Engine 的 `ResolveReferencePath` 解析引用，走出內容根、絕對路徑、`\`、`:` 都拒絕（#508 `tools/asset_builder/src/Converter.cpp:36`，研究卡第 6.1 節引，本卡沒有讀 #508 的程式；Engine 的突變 `ar-ref-absolute`、`ar-ref-above-root`、`ar-ref-dotdot`、`as-path-backslash` 等照舊）。同一個檔不重複由 `tools-model-resolved-unchecked` 守（解析後比）。拿掉的 4 條突變守的是已刪掉的內容根程式碼。
5. **根據與證據**：宣告 §5.0、§7.7 修訂 6；研究卡 #511 第 6.1、7、8 節；突變記錄在主 checkout 的 `build/evidence/v8-arch-gyo2-tools-model/`。

## 後續

- 預覽的 orbit 相機：voxel_map_editor 與 model_viewer 各有一份；ui_editor（T4）也要時，再判要不要放進 `imgui_tool_window`。
- 修訂 4 (a)(c) 轉給 AssetBuilder 卡：主會話負責（`v8-arch-gyo2-1212-t3-rev4-approved`）。(c) 本批已實作。
- 審查指出、本批沒做的：
  - `Viewer` 拆成文件 session 與預覽兩部分（純 8）。現在的 `Refresh()` 已把衍生狀態收在一處，拆分是結構整理，不改行為。
  - 中間文件的兩種路徑形態（檔內的相對、記憶體裡的絕對）用兩個型別表示（純 1）。現在由 `ForEachPath` 一處列舉、讀寫時轉換。
  - 路徑的文法放進 Engine（純 12）：修訂 5 已做（路徑全交 Engine）。
  - Windows 上大小寫不同的路徑仍算兩個（設 2）：內容路徑照 Engine 逐位元組比；要不要改由 Engine 定（〈後續〉T3-1）。
  - `ViewerWindow.cpp` 太長，可拆面板（純 8）。
  - 內容路徑的強型別（修訂 5 純淨審查第 1 點）：修訂 6 拿掉內容路徑，不再適用。
  - IO 層的 `Lexical`（轉絕對、去 `.`／`..`、認共用）要不要公開給工具用，以及 UNC 的根由 OS 層回答（修訂 6 純淨審查第 2、5 點）：要多 Engine 公開介面、動 `Files.hpp`，另判。
  - New／Open 不問就丟掉沒存的改動：和 audio_editor 一起，在 `imgui_tool_window` 層處理比較一致。
  - 聲音時間的預期值是照遊戲的算式寫在測試裡（純 15）：遊戲的算式改了，測試不會自動跟著改；這是兩邊各自持有知識、以測試對齊的做法（工具與遊戲只以資料交接）。
