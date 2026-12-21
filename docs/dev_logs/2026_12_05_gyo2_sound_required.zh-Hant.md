<!-- batch: 2026_12_05_gyo2_sound_required -->
# 2026-12-05 音效設定與音效 loader 的寫死必填（`v8-arch-gyo2-sound-required`）

Owner：「任務卡」音效補齊的下一批（主會話 2026-12-04 轉來寫死必填審查的 G4、E4）。分支 `claude/gyo2-sound-required`（PR #435，開向 `gyo2`，draft）。作者 Opus 5.5／high。宣告：[sound-required-declaration.zh-Hant.md](../architecture/target/v2/sound-required-declaration.zh-Hant.md)。

## 前提

1. 動工前核准：使用者在主會話說「#435 核准」，核准的是宣告 head `f5f645d85`（HANDOFF `v8-arch-gyo2-approve-435`）。
2. 分工：`sfx.json` 這個檔不在歸 #433；檔裡面的 cue 與三段歸本卡；`ParseEventSound` 兩卡都不動（G2 由 #397 在呼叫端做）。#397 會把開槍的兩個 cue 改成不帶 clip 與 group，並把版本升到 v7；本批不升版（主會話裁定，`v8-arch-gyo2-approve-433`）。

## 做了什麼

### 第 1 步：`sfx.json` 檔內可缺（G4）

- `SoundSettings::cues` 改成 `std::array<std::optional<Cue>, 13>`；`spatial`（參考距離、最小增益、遮擋增益）與 `footsteps`（步距、瞬移距離）各收成一個 struct，型別是 `std::optional`。沒有值＝檔裡沒寫，那個效果不出。不用「clip 是空的」表示沒寫，因為 #397 之後開槍 cue 本來就沒有 clip。
- `ParseSoundSettings` 回 `SoundSettings`；沒寫的東西由純函式 `LeftOut(settings)` 從 settings 推出來（每筆一句：哪個 cue 或段、少了它會怎樣）。`groups` 沒寫不記：它本身不讓任何聲音消失，有寫的 cue 照舊要有群組名，否則照舊報錯。`cues` 整段沒寫＝13 個 cue 都沒寫。（初版回 `ParsedSoundSettings{settings, unwritten}`，審查後改，見「審查」。）
- 根物件和 `cues` 裡不認得的名字拒絕（`data::OnlyMembers` 與 cue 名對照）：可缺之後，打錯的名字（`"spatail"`、`"landin"`）不能只變成一行「沒寫」。
- 有寫的 cue 或段照舊整個讀、照舊檢查（宣告原則 3）。
- `HeardGains` 在 cue 沒有值或沒有 `spatial` 時回 `nullopt`；`SpatialGains` 改吃 `SoundSettings::Spatial`；`FootstepTracker::Observe` 在沒有 `footsteps` 時回 `None`。
- `ClientWorld`：`RequestAssets` 跳過沒有值的 cue；`PlaySounds` 先取一次 cue，沒有值就不播（`centred`、`heardAt` 都從同一個取用點拿 `const Cue&`）。
- `PresentationContent` 加 `leftOut`（一行一筆）；`LoadPresentation` 把 `LeftOut` 轉成 `<root>/audio/sfx.json does not write the cue landing (it is not played)` 這樣的句子放進去，自己不記 log；`client_main` 讀完內容後逐筆記 Warning。和 #433 G5 的遺棄清單同一份，後合併的一方接上。

### 第 2 步：`sdl_audio` 的 loader 被拒不再是啟動錯誤（E4）

- `Configure` 第 2 步被拒時不再 `Report("SA-E2")`；拒絕的 `LoaderRegistrationFailure` 交給 `AudioOutput`，新讀口 `LoaderFailure()`（沒被拒或沒有 asset：null）。
- `sdl.zh-Hant.md` 第 131 行與 `SDLAudioPlugin.hpp` 的註解改成新的行為。

## 測試

- logic（`SoundCuesTests.cpp`）新增「PvP sound settings leave out a cue or a section the file does not write, and name it」：產品內容 `LeftOut` 是空的；拿掉 `landing` → 只有它沒有值、只有它被點名、其他 12 個照讀；拿掉 `spatial` → 只有它被點名、腳步不從位置播、正中間的 cue 還在；拿掉 `footsteps` → 走、跳、落地都沒有步聲。
- logic 拒絕清單加兩列：不認得的 cue（`"landin"`）、不認得的段（`"spatail"`）。
- client（`ClientTests.cpp`）新增「client: the presentation reads without a cue its sound settings do not write, and names it」：產品內容 `leftOut` 是空的；`sfx.json` 少 `landing` 的內容資料夾 → `LoadPresentation` 成功、`leftOut` 一筆、整句相等。
- client 新增「client: a cue the sound settings do not write is not played, and the client runs on」（設計審查 S1）：同一段「自己開槍＋打中近處的對手」跑兩次。產品內容 → 送出 2 個聲音；拿掉 `local_shot`（正中間播）與 `hit_confirmed`（從位置播）→ 送出 0 個、程式不中止、命中標記照樣出現。Setup 加一個測試用的掛鉤 `setupPresentation`，在讀進的呈現內容上動手（和既有的 `setupLoad` 同一種做法）。
- `sdl_audio`（`SDLAudioPluginTests.cpp`）新增「dummy: a sound loader the asset store refuses is told, and the Product runs with the other loader's sounds」：測試自己的 Plugin 在 `sdl_audio` 前登記另一個 `("sound", "wav")` loader → Product 建得起來、`LoaderFailure()` 的碼是 `FormatTaken`、`Failure()` 是 null 且裝置照播。原有的第一個 case 加「沒被拒時 `LoaderFailure()` 是 null」。
- 既有測試照新的型別改寫存取方式（`->`、`spatial`／`footsteps` 的 struct），判定沒變。

## 改判定

`SoundCuesTests.cpp` 的 `CHECK_FALSE(ParseSoundSettings("{\"version\":6}"))`（原本第 80～81 行）。宣告第 5 節漏算的一列，是核准設計（第 3 節：cue、`spatial`、`footsteps` 都可以缺）的直接後果。照第 8 節停下，主會話 12-05 核准（HANDOFF `v8-arch-gyo2-sound-required-only-version-row`），改法照提案。改判定的檢證：

1. **原本守的性質**：只寫了版本的 `sfx.json` 被拒絕，等於「缺＝錯誤」。
2. **放寬的面**：只寫版本的檔讀得進來，就是「全部都沒寫」——13 個 cue 都沒有值、`spatial`／`footsteps` 是 nullopt、`LeftOut` 15 筆（`groups` 的裁定後改成 3 句，見最後一節），Client 沒有聲音照常跑。#433 的「`sfx.json` 不在＝預設建構的 `SoundSettings`」是同一個狀態。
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

## 審查

純粹 Code Review（`pure-code-reviewer`，Fable 5.2／high，只給 git 範圍 `3e3eb1579..0beb142f3`）與設計審查（`general-purpose`，Opus 5.5／high，給宣告、dev_log、範圍）都沒有 blocker。純粹審查 4 should、6 nit；設計審查 2 should、8 nit。

| 項 | 內容 | 處置 |
|---|---|---|
| 純 S1 | `groups` 沒寫時讀得進，但每把武器的 `magazine_in` 照舊要查群組，`LoadPresentation` 會在武器的檔上失敗，錯誤不指向 `sfx.json`；#433 的「檔不在」也走到這裡 | 是設計問題（G4 的範圍碰到 G2 的呼叫端），轉主會話。主會話裁定照 A，見下一節 |
| 純 S2 | `LoaderFailure()` 在產品程式沒有讀者；兩個遊戲自己也登記 `WavLoader`，被拒就是啟動錯誤 | 不採用。誰登記 `WavLoader`、被拒時怎麼辦是作者的選擇；Plugin 的職責是告訴（放在讀得到的狀態），不替作者決定。兩個遊戲照舊各自處理 |
| 純 S3／設計 N5 | `unwritten` 與 `abandoned` 可以從 settings 推出，重複；名字和遊戲裡的 abandon 撞；測試只能比子字串 | 採用：拿掉 `ParsedSoundSettings`，改成純函式 `LeftOut(settings)`；`abandoned` 改名 `leftOut`；每句帶種類（the cue／the spatial section／the footstep section），測試整句相等 |
| 純 S4／設計 N2 | `volume` 對沒有值的 cue 回 0 當哨兵 | 採用：`PlaySounds` 先取一次 cue，`play` 收 `const Cue&`，拿掉 `volume` |
| 純 N1 | `AudioOutput` 帶 loader 的結果；`Failure()` 改名 `DeviceFailure()` | 不採用。改名會動到兩個遊戲（範圍外）；兩個失敗的型別不同，傳錯位編不過 |
| 純 N2 | 測試用 `Changed()` 逐字比對產品內容的一行 | 不採用。這是這個檔一貫的寫法；內容改了測試會大聲失敗，不會默默變弱 |
| 純 N3／設計 N8 | 可缺之後打錯的名字只變成一行 Warning | 採用：根物件與 `cues` 拒絕不認得的名字；拒絕清單加兩列、突變加兩個 |
| 純 N4 | 段的訊息沒說後果；仍載入永遠不播的 clip | 訊息部分採用（`LeftOut` 的句子帶後果）；載入部分不採用（成本小，跳過要讓 `RequestAssets` 知道哪些 cue 依賴哪一段，規則變複雜） |
| 純 N5 | `"audio/sfx.json"` 字面值重複、有的帶 root 有的不帶 | 採用：區域常數 `path`，三處都帶 root |
| 純 N6 | Plugin 測試假設 Configure 順序＝`units.plugins` 的順序 | 不採用。這個順序是 orchestration 寫明的契約；順序改了測試會失敗並看得出原因 |
| 設計 S1 | ClientWorld 讀取端「沒有值就不播」沒有測試走到 | 採用：新增 client 測試（見「測試」） |
| 設計 S2 | #397 之後開槍 cue 有值沒有 clip，`RequestAssets` 會請求空的 id | 寫進宣告第 6 節的合併注意事項（後合併的一方改成「有值而且 clip 不是空的」）；本分支上 clip 一定不是空的，現在加檢查是死碼 |
| 設計 N1 | `spatial` 的訊息說「its sounds are not played」不準 | 採用（同純 S3 的句子） |
| 設計 N3 | `LoaderFailure()` 的註解對 `TypeNameTaken` 不成立 | 採用：改成「碼說明是哪一種拒絕」 |
| 設計 N4 | `sdl_audio` 公開標頭 include asset 的標頭，但 `plugins.csv` 的 depends 沒有 `asset` | 不採用。asset 經 audio 傳遞；寫進 depends 會讓沒有 asset 的 Product 也被迫帶它，而 `sdl_audio` 沒有 asset 也能用 |
| 設計 N6 | 沒有 asset store 時 `LoaderFailure()` 是 null，沒有測試 | 不採用（價值低） |
| 設計 N7 | `sdl_mutations.json` 結尾縮排變了 | 採用：改回 |
| 設計 S1 的突變 | — | 沒有加：讀取端拿掉檢查的突變是對空 optional 解參照（未定義行為），測試能不能抓到取決於標準庫的檢查，不算可靠的突變。這個測試守的是行為，不靠突變證明 |

## 主會話裁定：`groups` 沒寫（`v8-arch-gyo2-sound-groups-absent`）

純粹審查 S1 轉主會話，裁定照 A：`groups` 有寫但沒有那個名字，照舊拒絕；`groups` 整段沒寫，帶群組的聲音都不出、記一次。理由：和 #433 原則 3「沒寫＝不要這個效果；寫了就要寫對」一致，不推翻使用者的決定。cue 那一側本卡做；武器那一側（`magazine_in`、`"shoot"`）由 #397 在呼叫端做。宣告第 3 節 `groups` 那一列寫成修訂。

- `SoundSettings::groups` 改成 `std::optional<std::vector<Group>>`。`FindGroup` 在沒有 `groups` 時回 `nullopt`。
- `ParseSoundSettings`：沒有 `groups` 時，有寫的 cue 照舊整個讀、照舊檢查（群組名要是字串），讀完不留——每個 cue 都帶群組，所以 13 個 cue 都沒有值。
- `LeftOut`：沒有 `groups` 時只記一句 `the groups section (no sound with a group is played)`，不逐個 cue 記（cue 不出聲的原因是 `groups`，逐個記會說錯原因：那些 cue 是有寫的）。
- 測試：logic 的「leave out」case 加 `the groups` 子案例（讀得進、`groups` 沒有值、13 個 cue 都沒有值、`LeftOut` 只有那一句、`FindGroup` 找不到、`spatial`／`footsteps` 照讀）；「有寫但沒有那個名字」由原有的 `a cue's group not among the groups` 列守。

### 改判定（裁定的直接後果）

兩處。照停止條件應該停下；主會話的裁定已經指定「用測試把兩種情況都鎖住」，改法就是裁定的內容，所以照做並在這裡寫檢證，回報時點名。

**A. 拒絕清單的 `no groups` 列** → 改成 `no groups, a volume above 4`（拿掉 `groups` 再把一個 cue 的音量改成 9，仍然拒絕）；拿掉 `groups` 本身的情況移到 `the groups` 子案例，改成讀得進。

1. 原本守的性質：沒寫 `groups` 而 cue 帶群組名，就拒絕。
2. 放寬的面：沒寫 `groups` 讀得進，帶群組的聲音都不出、記一次（裁定 A）。
3. 收緊的面：`the groups` 子案例逐一檢查「13 個 cue 都沒有值、只記一句、`FindGroup` 找不到」；新列檢查沒有 `groups` 時有寫的 cue 照舊整個讀（寫錯照舊拒絕）。
4. 放寬的性質由誰守：「`groups` 有寫但沒有那個名字就拒絕」由 `a cue's group not among the groups` 列守（沒改）；「cue 沒有群組名就拒絕」由 `a cue without a group` 列守（沒改）。
5. 根據：主會話裁定 `v8-arch-gyo2-sound-groups-absent`；宣告第 3 節的修訂。證據：突變 `pvp-sound-groups-unwritten-refused`（沒有 `groups` 照舊拒絕）、`-played`（照樣留 cue）、`-unread`（沒有 `groups` 時不讀 cue）、`-unnamed`、`-told-per-cue`，結果見下面的「突變（處置與裁定後）」。

**B. 只寫版本那一列的 `LeftOut` 筆數**：原本是 `SoundCueCount + 2`（15 筆），改成三句整句相等（`groups`、`spatial`、`footsteps`），並加 `CHECK_FALSE(onlyVersion->groups)`。

1. 原本守的性質：只寫版本＝全部都沒寫，而且全部被點名。
2. 放寬的面：沒有逐個 cue 點名（`groups` 沒寫時 cue 的原因是 `groups`，記一次，裁定 A）。
3. 收緊的面：筆數比對改成整句相等，並多檢查 `groups` 沒有值。
4. 放寬的性質由誰守：「沒寫的 cue 逐個點名」在有 `groups` 時照舊，由 `a cue` 子案例（只有 `landing` 被點名、整句相等）與突變 `pvp-sound-unwritten-cue-unnamed` 守。
5. 根據：同 A。突變 `pvp-sound-only-version-refused` 的條件跟著改成「`groups`、`spatial`、`footsteps` 都沒有值就 throw」，要被同一列殺掉。

## 主會話轉交：沒有 `footsteps` 時站著每幀出步聲（#433 的審查順帶發現）

主會話轉來：零值調校下 `FootstepTracker::Observe` 站著時 `fmod(0, 0)` 得 NaN 並回 `Footstep`，之後每幀都回 `Footstep`。本批第 1 步已經讓 `Observe` 在沒有 `footsteps` 時一開頭就回 `None`，所以不再走到 `fmod`；缺的是測試。`the footstep section` 子案例補兩段：落地後站著 20 幀不出步聲；預設建構的 `SoundSettings`（#433 的「檔不在」）站著 20 幀不出步聲（`[sound-unwritten-footsteps-standing]`）。突變 `pvp-sound-no-footsteps-standing-steps`（零值調校照跑 tracker，期望站著那一句失敗）被殺掉。主會話說明屬於已核准範圍，不另外核准。

## 突變（處置與裁定後）

- find 失效而改寫的：`pvp-sound-unwritten-cue-refused`、`-cue-unnamed`、`-spatial-unnamed`、`-footsteps-unnamed`（改成打在 `LeftOut` 與 cue 迴圈的 `continue`）、`pvp-presentation-abandoned-unfilled`（改名 `pvp-presentation-left-out-unfilled`）、`pvp-sound-only-version-refused`（條件改成 `groups`、`spatial`、`footsteps` 都沒有值）。
- 新增 8 個：不認得的段／cue 照讀（`pvp-sound-unknown-section-read`、`-cue-read`）；`groups` 的裁定 5 個（`pvp-sound-groups-unwritten-refused`、`-played`、`-unread`、`-unnamed`、`-told-per-cue`）；站著出步聲（`pvp-sound-no-footsteps-standing-steps`）。
- 相關的範圍（D184）：pvp 目錄裡 find 在 `SoundCues.cpp` 的全部，加第一次那 25 個裡 find 在 `ClientWorld.cpp` 的，共 32 個：**32/32 killed**（`mutations-pvp-final.txt`）；之後加的站著那一個與同組的 `pvp-sound-no-footsteps-steps`：2/2 killed（`mutations-pvp-footsteps-standing.txt`）。sdl 目錄裡 find 在 `plugins/sdl_audio/` 的 9 個：**9/9 killed**（`mutations-sdl-final.txt`）。中間一次只跑改寫與新增的 8 個：8/8（`mutations-pvp-review.txt`）。證據都在主 checkout `build/evidence/v8-arch-gyo2-sound-required/`。
- 本機 ctest（處置、裁定、站著那一段之後）：`object_fps_pvp` 與 `sdl_audio` 22/22（`cpu|shader` 標籤 14 個＋其他 8 個）。

## 跟上 gyo2：#397 已合併（本卡是後合併的一方）

使用者在主會話說「合併 #397」（gyo2 `efeb9dd2a`）。照宣告第 6 節，本卡解衝突並接上：

- **cue 迴圈**：有寫的 cue 照舊整個讀。開槍的兩個 cue 照 #397 的規則：只有 `volume`（必填）與 `maximum_distance`（選填），寫了 `clip` 或 `group` 都拒絕。開槍 cue 沒有群組，所以 `groups` 沒寫時照樣留下（它的聲音是武器的 `"shoot"`，那一側在 `groups` 沒寫時不出聲）。`the groups` 子案例跟著改：非開槍 cue 都沒有值，開槍 cue 有值。
- **`PlaySounds`**：#397 的 `send`／`shotHeard` 接上本卡的 `cueOf`／`play`／`centred`。`shotHeard` 先取開槍 cue，沒寫就不播（宣告第 6 節「cue 沒有值就 return」）；音量用 cue 的 `volume`，取代 #397 的 `volume` lambda。
- **`LoadViewmodel`**：`sound.groups.empty()` 改成 `!sound.groups`（`groups` 是 optional；`"groups": {}` 是有寫、沒有名字，事件聲音照舊拒絕）。
- **`RequestAssets`**：改成「有值而且 clip 不是空的」才請求（宣告第 6 節，設計審查 S2）。
- **測試**：
  - 端到端 `[pvp-sound-groups-absent]`（#397 交代由後合併的一方補）：只寫版本（v7）的 `sfx.json` → `LoadPresentation` 成功、`groups` 沒有值、每把武器都沒有 reloadSound／shotSound；對照組是產品內容的兩把槍有 shotSound；用它啟動 Client 跑 60 幀，不送出任何聲音。
  - gyo2 的 `LoadPresentation` 多讀 `controls/controls.json`，本卡原有的 client 測試的暫存資料夾少了它。兩個測試共用 `CopyPresentationFiles`（補 `audio`、`ui`、`controls`、`content.json`）。
- **突變**：#397 的兩個（`pvp-shot-cue-clip-accepted`、`pvp-cue-empty-clip-accepted`）find 照合併後的寫法改（`cue`→`entry`、`settings.cues[i].clip`→`cue.clip`），意圖不變。新增 `pvp-sound-groups-absent-weapons-refused`（武器那一側照舊查群組）。
- **觀察（沒改，回報主會話）**：`groups` 沒寫時，#397 的 `LoadViewmodel` 每把武器、每個事件聲音各記一行 Warning（目前 4 行），同時 `LeftOut` 也記一句 `the groups section (no sound with a group is played)`。同一件事說了 5 次，而且 `LoadViewmodel` 自己記 log，沒放進 `leftOut`。要不要收成一句、改放 `leftOut`，屬於 #397 的呼叫端，本批不動。
- **突變（合併後，D184）**：pvp 目錄裡 find 在 `SoundCues.cpp` 的全部、之前兩輪的相關範圍、以及 find 在 `ClientWorld.cpp` 而碰到聲音／cue／clip／開槍／`leftOut`／群組的（#397 的 `pvp-vm-*`、`pvp-shot-*` 也在內），共 57 個：第一次 56/57 killed，`pvp-hit-sound-centred` build_failed。原因：它的 replace 還在用本卡第 3 步拿掉的 `volume` lambda（第 3 步的相關範圍沒有選到它，所以那時沒發現）。replace 改成 `centred(present::SoundCue::HitConfirmed);`（同樣的意圖：命中聲在正中間播，不看距離），重跑 1/1 killed。證據：`mutations-pvp-after-397.txt`、`mutations-pvp-after-397-rerun.txt`。另外掃過兩份目錄所有突變的 replace，沒有其他用到已拿掉名字的。
- 本機 ctest（合併後）：`object_fps_pvp` 與 `sdl_audio` 22/22。
