# 2026-12-05 音效設定與音效 loader 的寫死必填（`v8-arch-gyo2-sound-required`）

Owner：「任務卡」音效補齊的下一批（主會話 2026-12-04 轉來寫死必填審查的 G4、E4）。分支 `claude/gyo2-sound-required`（PR #435，開向 `gyo2`，draft）。作者 Opus 5.5／high。宣告：[sound-required-declaration.zh-Hant.md](../architecture/target/v2/sound-required-declaration.zh-Hant.md)。

## 前提

1. 動工前核准：使用者在主會話說「#435 核准」，核准的是宣告 head `f5f645d85`（HANDOFF `v8-arch-gyo2-approve-435`）。
2. 分工：`sfx.json` 這個檔不在歸 #433；檔裡面的 cue 與三段歸本卡；`ParseEventSound` 兩卡都不動（G2 由 #397 在呼叫端做）。#397 會把開槍的兩個 cue 改成不帶 clip 與 group，並把版本升到 v7；本批不升版（主會話裁定，`v8-arch-gyo2-approve-433`）。

## 做了什麼

### 第 1 步：`sfx.json` 檔內可缺（G4）

- `SoundSettings::cues` 改成 `std::array<std::optional<Cue>, 13>`；`spatial`（參考距離、最小增益、遮擋增益）與 `footsteps`（步距、瞬移距離）各收成一個 struct，型別是 `std::optional`。沒有值＝檔裡沒寫，那個效果不出。不用「clip 是空的」表示沒寫，因為 #397 之後開槍 cue 本來就沒有 clip。
- `ParseSoundSettings` 回 `ParsedSoundSettings`：settings 加上 `unwritten`（沒寫的 cue 與段的名字）。`groups` 沒寫不記：它本身不讓任何聲音消失，有寫的 cue 照舊要有群組名，否則照舊報錯。`cues` 整段沒寫＝13 個 cue 都沒寫。
- 有寫的 cue 或段照舊整個讀、照舊檢查（宣告原則 3）。
- `HeardGains` 在 cue 沒有值或沒有 `spatial` 時回 `nullopt`；`SpatialGains` 改吃 `SoundSettings::Spatial`；`FootstepTracker::Observe` 在沒有 `footsteps` 時回 `None`。
- `ClientWorld`：`RequestAssets` 跳過沒有值的 cue；`PlaySounds` 的 `play` 遇到沒有值就不播，`volume` 對沒有值的 cue 回 0（不會被送出）。
- `PresentationContent` 加 `abandoned`（一行一筆：檔與缺的東西）；`LoadPresentation` 把 `unwritten` 轉成 `audio/sfx.json does not write <名字>: its sounds are not played` 放進去，自己不記 log；`client_main` 讀完內容後逐筆記 Warning。和 #433 G5 的遺棄清單同一份，後合併的一方接上。

### 第 2 步：`sdl_audio` 的 loader 被拒不再是啟動錯誤（E4）

- `Configure` 第 2 步被拒時不再 `Report("SA-E2")`；拒絕的 `LoaderRegistrationFailure` 交給 `AudioOutput`，新讀口 `LoaderFailure()`（沒被拒或沒有 asset：null）。
- `sdl.zh-Hant.md` 第 131 行與 `SDLAudioPlugin.hpp` 的註解改成新的行為。

## 測試

- logic（`SoundCuesTests.cpp`）新增「PvP sound settings leave out a cue or a section the file does not write, and name it」：產品內容 `unwritten` 是空的；拿掉 `landing` → 只有它沒有值、只有它被點名、其他 12 個照讀；拿掉 `spatial` → 只有它被點名、腳步不從位置播、正中間的 cue 還在；拿掉 `footsteps` → 走、跳、落地都沒有步聲。
- client（`ClientTests.cpp`）新增「client: the presentation reads without a cue its sound settings do not write, and names it」：產品內容 `abandoned` 是空的；`sfx.json` 少 `landing` 的內容資料夾 → `LoadPresentation` 成功、`abandoned` 一筆、帶出 landing。
- `sdl_audio`（`SDLAudioPluginTests.cpp`）新增「dummy: a sound loader the asset store refuses is told, and the Product runs with the other loader's sounds」：測試自己的 Plugin 在 `sdl_audio` 前登記另一個 `("sound", "wav")` loader → Product 建得起來、`LoaderFailure()` 的碼是 `FormatTaken`、`Failure()` 是 null 且裝置照播。原有的第一個 case 加「沒被拒時 `LoaderFailure()` 是 null」。
- 既有測試照新的型別改寫存取方式（`->`、`spatial`／`footsteps` 的 struct），判定沒變。

## 改判定

`SoundCuesTests.cpp` 的 `CHECK_FALSE(ParseSoundSettings("{\"version\":6}"))`（原本第 80～81 行）。宣告第 5 節漏算的一列，是核准設計（第 3 節：cue、`spatial`、`footsteps` 都可以缺）的直接後果。照第 8 節停下，主會話 12-05 核准（HANDOFF `v8-arch-gyo2-sound-required-only-version-row`），改法照提案。改判定的檢證：

1. **原本守的性質**：只寫了版本的 `sfx.json` 被拒絕，等於「缺＝錯誤」。
2. **放寬的面**：只寫版本的檔讀得進來，就是「全部都沒寫」——13 個 cue 都沒有值、`spatial`／`footsteps` 是 nullopt、遺棄清單 15 筆，Client 沒有聲音照常跑。#433 的「`sfx.json` 不在＝預設建構的 `SoundSettings`」是同一個狀態。
3. **收緊的面**：同一處改成兩個檢查——`{"version":6}` 讀得進來而且上面四件事逐一成立（`[sound-only-version]`）；`{}`（沒有版本）照舊被拒絕。
4. **放寬的性質由誰守**：「版本錯就拒絕」由同一個 case 的 `version 5` 列與收緊面的 `{}` 檢查守；「有寫但不對就拒絕」由拒絕清單的其他列守，那些列一列都沒改。
5. **根據**：宣告 head `f5f645d85` 第 1 節原則 2、3、第 3 節的表；#433 宣告第 4.1 節。證據：新突變 `pvp-sound-only-version-refused`（只寫版本就 throw）要被檢查 1 殺掉，結果見「突變」。

## 突變

- 既有突變的 find 因型別改變而失效的有四個，照同樣的意圖改寫 find／replace：`pvp-sound-no-range`、`pvp-sound-no-occlusion`、`pvp-sound-group-optional`、`sdla-loader-not-registered`。
- 新增 10 個（守衛 `sound-required-declaration 5`）：pvp 8 個（沒寫的 cue 照舊拒絕；沒寫的 cue／`spatial`／`footsteps` 不點名；沒有 `spatial` 時照樣從位置播；沒有 `footsteps` 時照樣走步；有寫但不完整的 `spatial` 被當成沒寫；`LoadPresentation` 不轉遺棄清單）、sdl 2 個（被拒又變成啟動錯誤；被拒沒交給 `AudioOutput`）。
- 主會話條件 3 加 1 個：`pvp-sound-only-version-refused`（只寫版本就 throw），守衛加 `v8-arch-gyo2-sound-required-only-version-row`。
- 相關的範圍（D184）：pvp 目錄裡 find 在 `SoundCues.cpp` 的全部，加 `ClientWorld.cpp` 裡 find 碰到 cue／播放／遺棄清單的，共 25 個；sdl 目錄裡 find 在 `plugins/sdl_audio/` 的 9 個。
- 結果：sdl 9/9 killed。pvp 第一次 24/25：`pvp-sound-no-footsteps-steps` 存活——零值調校下瞬移距離是 0，任何平面移動都被當成瞬移，所以「走」永遠不出聲，測試看不出差別；但原地垂直落下（平面距離 0）在突變下會出落地聲，測試沒有這一段。測試補「原地跳起再落下」後重跑這個與同組的 `pvp-sound-unwritten-footsteps-unnamed`，2/2 killed。`pvp-sound-only-version-refused` 被檢查 1 殺掉（主會話條件 3）。證據：主 checkout `build/evidence/v8-arch-gyo2-sound-required/` 的 `mutations-pvp.txt`、`mutations-pvp-rerun.txt`、`mutations-sdl.txt`。
- 本機 ctest：`object_fps_pvp` 與 `sdl_audio` 22/22。
