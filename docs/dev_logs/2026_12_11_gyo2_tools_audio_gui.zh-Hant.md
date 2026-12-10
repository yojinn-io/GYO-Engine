# 2026-12-11 工具移植 T1b：audio_editor 的視窗與第一個 release 工具（`v8-arch-gyo2-tools-audio`）

Owner：「任務卡」工具移植（主會話 2026-12-04 開）。分支 `claude/gyo2-tools-audio-gui`（開向 `gyo2`）。作者 Opus 5.5／high。宣告：[tools-port-declaration.zh-Hant.md](../architecture/target/v2/tools-port-declaration.zh-Hant.md) 第 5.1 節、第 6.1 節 T1b 列、第 7.2 節、第 7.4 節。

## 前提

1. 動工：主會話 12-10 轉來「T1b 開工」（12-04 的動工前核准 `v8-arch-gyo2-1204-approve-428-416` 之內；T1 的純粹 Code Review 用 Opus／high）。
2. 基底：`origin/gyo2` `195bcdc58`（T1a #477 已合併）。開工前把殘留對 `origin/gyo2` 核對過，回報主會話；只寫在 T1a dev_log 的兩件，主會話登記進〈後續小事〉（gyo2 `2d0133110`）。
3. 打包的調查（Opus／high，general-purpose，只讀）：release 工具在 CMake 與 CI 會觸發什麼、`project.json` 的 schema、`checks.json` 的契約、授權告示、Windows 的子系統。結論見下面「打包」。

## 做了什麼

- `tools/audio_editor`：
  - 視窗背後的狀態 `Editor`（不碰 ImGui）：開 WAV 或專案、剪、增益、試聽、存專案、匯出登記；系統對話框的記帳（只認最新一次的 `tag`）；有沒存的變更時關窗先問。
  - `PreviewPlayer` 改到 gyo2 的 `Mixer`（clip 共用、沒有槽位）；`Waveform` 照搬；`ProjectFile` 改到 json Module，格式版本 2（內容根與 catalog）。
  - 視窗 `src/gui/EditorWindow.cpp`：world_imgui 上的一個 System，照 master 的版面（選單、來源、波形、剪、增益、試聽、匯出）；對話框走 window 的 `ShowFileDialog`／`FileDialogResult`，關窗走 `WindowCloseRequested`（`closeWhenRequested=false`）；試聽的 submitter 在 Product 的 Configure 從 sdl_audio 的混音器拿。
  - `gui` 變體（預設）：同一個執行檔收 `info`、`convert`，沒有命令或給一個 `.wav`／`.json` 時開視窗；`cli` 變體不連 SDL、ImGui。
  - `config/tools.csv` 改 `release=true`；`build/acceptance/audio_editor/checks.json`（`--help`、`info`，四個平台、quick 與 release）。
- `tests/audio_editor`：preview、waveform、project、editor 的測試（master 的分類在宣告第 7.4 節）；GUI 冒煙（不帶 `sdl_*`，ImGui 的相機收到一個 `Pass2D`、關窗請求照有沒有沒存的變更）。
- README：視窗的操作、專案檔、各平台第一次開啟（未簽章）。

## 打包

（待補：授權告示的做法與結果、toolchain 列的結果、L1 時間差。）

## 審查

（待補）

## 驗證

- 本機（Intel macOS，`-DGYO_TOOLS=audio_editor -DBUILD_TESTING=ON`，預設變體 `gui`）：doctest 39 案、9476 條全過；GUI 冒煙 2 案過；`gyo_audio_editor.cli` 過；`cmake.*` 守衛 12 條過。
- 實開：Mac 上開一個 WAV，跑 6 秒沒有錯誤輸出。執行檔沒有 app bundle，computer-use 截不到圖，畫面沒有用截圖確認。
- 移植的 master 測試抓到一個錯：`PreviewPlayer::Update` 每幀都把正在播的聲音停掉。改回 master 的語意（只重送被塞滿的佇列擋下的停止）。
- 突變（D184：新的 8 個，加上路徑改過的 `cli-read-failed`）：（待補）。

## 沒做／之後

- 對外發第一版前，每個平台在乾淨的機器實開一次（L2，第 6.1 節）。
- Windows 維持主控台子系統：雙擊時多開一個主控台視窗（第 7.4 節第 6 點）。
