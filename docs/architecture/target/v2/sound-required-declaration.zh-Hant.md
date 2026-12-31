<!-- batch: old-architecture-target-v2 -->
# 事前宣告：音效設定與音效 loader 的寫死必填（`v8-arch-gyo2-sound-required`）

任務卡（音效補齊）的下一批，2026-12-04。作者 Opus 5.5／high。一條功能線、一個 PR（基底 `gyo2`）。這份只是宣告；**主會話核准之前不寫實作程式**。

依據：寫死必填審查報告的 G4、E4（主 checkout `build/evidence/gyo2-required-assets-review/report-2026-12-04.zh-Hant.md`）；主會話 12-04 轉來的使用者原話「審查結果，開一張新卡處理。如果對應的功能還有活動的任務卡的話，只是通知就好」；主會話的指示「#427 合併後，在這張卡開下一個批次處理（先寫小宣告，主會話核准後動工）」；#433 宣告第 2、3、4.1、8 節（原則與分工，`claude/gyo2-required-assets-fix`）。gyo2 `44a696b4a`（分支點），行號以它為準。

---

## 現況

（本節是這條線的持續記錄；每步開始、里程碑、停下時更新。）

| 步 | 狀態 | 備註 |
|---|---|---|
| 宣告 | 寫好；和 #433、#397 都已對齊，版本經主會話裁定（第 6 節）；動工前已核准（`v8-arch-gyo2-approve-435`，head `f5f645d85`） | draft PR #435 |
| 第 1、2 步 | 完成；`{"version":6}` 那一列是第 5 節漏算的改判定，主會話 12-05 核准（`v8-arch-gyo2-sound-required-only-version-row`），五點檢證見 dev_log | dev_log |
| 第 3 步 | 相關突變 pvp 25/25、sdl 9/9；純粹 Code Review（Fable／high）與設計審查（Opus／high）都沒有 blocker，處置見 dev_log「審查」；處置後重跑相關突變（見 dev_log）；純粹審查 S1 主會話裁定照 A（`v8-arch-gyo2-sound-groups-absent`），第 3 節 `groups` 那一列修訂、已實作；#397 合併後跟上 gyo2（本卡後合併，照第 6 節接上，相關突變 57/57） | 證據在主 checkout `build/evidence/v8-arch-gyo2-sound-required/` |

---

## 0. 先用遊戲講

- 音效師還沒做好落地聲，`sfx.json` 裡沒寫 `landing`：今天整份 `sfx.json` 讀不進，Client 關窗。改後：Client 照常開，落地時沒有聲音，載入時 log 記一行「sfx.json 沒有 landing，這個聲音不出」。其他聲音照常。
- 某個測試產品不要空間音，`sfx.json` 沒寫 `spatial` 這段：改後，自己的槍聲、受擊聲照常（在正中間播），別人的腳步、門聲、遠處槍聲不出，載入時記一次。
- 作者想用自己的 WAV loader（例如支援更多編碼），在 `sdl_audio` 之前先登記了 `("sound", "wav")`：今天 `sdl_audio` 登記被拒，報 `SA-E2`，整個 Product 起不來。改後：Product 照常起來，聲音由作者的 loader 讀；`AudioOutput` 上讀得到「音效 loader 沒登記上、原因是格式已被佔」。

## 1. 原則（照 #433 第 2 節，兩卡同一套）

1. **錯誤只告訴外面發生了什麼，不替外面決定怎麼處理**（AGENTS §1.9）。
2. **缺＝那個效果不出，告知一次**：遊戲層在載入時 `Base::Log` 記 Warning，每個 cue／段一次，不每幀記。Engine 與 Plugin 不寫 log，失敗放在作者讀得到的狀態裡（現成範本 `AudioOutput::Failure()`，`plugins/sdl_audio/include/plugins/sdl_audio/AudioOutput.hpp:91`）。
3. **沒寫＝不要這個效果；寫了就要寫對**：只放寬「缺」。cue 或段落有寫，裡面的欄位照舊必填、照舊檢查型別與範圍（那是資料契約）。版本不升（只放寬讀的一方）。

不加防誤用的守衛；不改 `Result` 的機制。

## 2. 範圍

| 做 | 不做（原因） |
|---|---|
| G4：`sfx.json` **檔內**的 13 個 cue 與 `groups`、`spatial`、`footsteps` 三段可以缺（`SoundCues.cpp:55-90`） | `sfx.json` 這個**檔不在**：#433 的 G5 |
| E4：`sdl_audio` 登記 `WavLoader` 被拒不再是啟動錯誤（`SDLAudioPlugin.cpp:37-44`） | 武器的 `event_sounds` 缺 `magazine_in`：G2，#397 在呼叫端做；`ParseEventSound` 兩卡都不動 |
| 文件：`sdl.zh-Hant.md` 第 131 行、`SDLAudioPlugin.hpp` 的註解 | `AssetLoaderRegistry` 本身的規則（FormatTaken 等）：Engine 的 asset Module，不動 |

報告寫「8 個 cue」，#427 之後是 13 個，全部照同一條規則。

## 3. G4：`sfx.json` 檔內

**現況**：`ParseSoundSettings` 對每個 cue、以及 `spatial`、`footsteps`、`groups` 都用 `data::Member` 取，缺一個就 throw，整份讀不進（`SoundCues.cpp:55-90`）；`LoadPresentation` 回錯誤，Client 以錯誤結束（`ClientWorld.cpp:3364-3371`）。

**改**：

| 缺的東西 | 改後 | 讀的一方 |
|---|---|---|
| 一個 cue（例 `landing`） | 那個 cue 不出聲；遺棄清單記一筆 | 那個 cue 沒有值。`RequestAssets`（`ClientWorld.cpp:612-614`）、`PlaySounds` 的 `play`／`volume`（`:1286-1294`）、`HeardGains` 遇到沒有值就跳過 |
| `spatial` 整段 | 要從某個位置聽的聲音（別人的、門的，經 `HeardGains`）不出；自己在正中間播的照常；記一筆 | `HeardGains` 在沒有 `spatial` 時回 `nullopt`（它本來就用 `nullopt` 表示「不播」，`SoundCues.hpp:105`） |
| `footsteps` 整段 | 腳步與落地不出；記一筆 | `FootstepTracker::Observe` 在沒有 `footsteps` 時回 `None` |
| `groups` 整段 | **（12-05 修訂）** 帶群組的聲音都不出；記一筆（不逐個 cue 記） | `SoundSettings::groups` 改成 `std::optional`（沒有值＝沒寫）。有寫的 cue 照舊整個讀、照舊檢查（群組名要是字串），讀完不留，所以 13 個 cue 都沒有值。武器的事件聲音（`magazine_in`、#397 的 `"shoot"`）那一側由 #397 在呼叫端做 |

**修訂（12-05，主會話裁定 `v8-arch-gyo2-sound-groups-absent`）**：`groups` 那一列原寫「有寫的 cue 照舊報錯，只有這些 cue 都沒寫時才讀得進——不另訂規則」。純粹 Code Review S1 指出：`{"version":6}` 這種只寫版本的檔讀得進，但每把武器的 `magazine_in` 照舊要查群組，`LoadPresentation` 會在武器的檔上失敗，錯誤不指向 `sfx.json`；#433 的「檔不在＝預設建構的 `SoundSettings`」也走到同一處。主會話裁定照 A：`groups` 有寫但沒有那個名字，照舊拒絕；`groups` 整段沒寫，帶群組的聲音都不出、記一次。理由：和 #433 原則 3「沒寫＝不要這個效果；寫了就要寫對」一致，不推翻使用者的決定。

- 有寫但不對（cue 少了 `volume`、`spatial` 少了 `occluded_gain`、範圍外、群組名不存在）：**照舊拒絕**。
- **形**：`SoundSettings` 的 `spatial`、`footsteps` 兩段各收成一個 struct，每個 cue 和這兩段的型別都是 `std::optional`（沒有值＝沒寫）。不用「clip 是空的」表示沒寫：#397 之後開槍的兩個 cue 本來就沒有 clip（第 6 節）。`ParseSoundSettings` 另外回一份遺棄清單（每筆：cue 或段的名字＋原因）。`LoadPresentation` 把它併進 #433 G5 的同一份清單**回傳**，由呼叫 `LoadPresentation` 的一方逐筆 `Base::Log` Warning；`LoadPresentation` 自己不記（測試直接檢查清單）。清單的型別由後合併的一方在合併 gyo2 時接上。
- 預設建構的 `SoundSettings` 正好是「全部都沒寫」：13 個 cue、`groups`、`spatial`、`footsteps` 都沒有值。#433 把「`sfx.json` 不在」表示成預設建構的 `SoundSettings`＋一筆檔案層級的遺棄，和這裡同一個語意，`LoadViewmodel(..., content.sound)` 不用另外處理「沒有 settings」（12-05 修訂後要處理的是「沒有 `groups`」，由 #397 在呼叫端做）。
- 為什麼不給「缺 `spatial` 就用預設距離衰減」：這是作者沒寫的手感數字，Engine 或遊戲替他填，會變成「看起來能動、其實是別人的數字」。照原則 3，沒寫＝不要這個效果。
- **別家**：Bevy 的 `AudioPlayer` 沒有固定的 cue 表，聲音是作者自己 spawn 的 `AudioPlayer`，沒有 spawn 就沒有聲音（`~/Code/GitHome/bevy/crates/bevy_audio/src/audio.rs:251`）；object_connect 的音效缺了就記一次 Warning、保持安靜（`games/object_connect/src/runtime/RuntimeWorld.cpp:101-106`）。這裡的固定 cue 表是本遊戲自己的資料，所以缺的 cue 只影響本遊戲那一個聲音。

## 4. E4：`sdl_audio` 的音效 loader

**現況**：`Configure` 第 2 步登記 `WavLoader`；被拒（`FormatTaken`、`FormatPreregistered`、`TypeNameTaken`，`AssetStore.hpp:243-247`）就 `setup.Report("SA-E2", ...)`，意思是「no World is built」（`Setup.hpp:123-127`），Product 起不來。同一個 `Configure` 第 3 步，裝置開不了卻只記在 `AudioOutput::Failure()`、照常跑——輕重顛倒。

**改**：被拒不再 `Report`。拒絕的原因（`LoaderRegistrationFailure`，碼與訊息）交給 `AudioOutput`，新增讀口 `LoaderFailure()`（沒被拒：`nullptr`），和 `Failure()` 並排。Product 照常起來。`("sound", "wav")` 由先登記的那個 loader 讀；`TypeNameTaken` 時聲音的 asset 會在請求時報各自的錯誤（asset Module 現有的行為），不在這裡另外處理。

**為什麼放在 `AudioOutput`**：作者要問「為什麼沒聲音」時讀的就是它，兩個原因（裝置、loader）在同一個物件上讀得到。另一個選擇是另建一個共用處物件，只放 loader 的結果；多一個要找的東西，沒有別的好處，所以不採用。

**和舊決定的關係**：使用者 11-23 核准的是「由建混音器的登記單位（`sdl_audio`）登記 `WavLoader`」（`sdl.zh-Hant.md:131` 引用 audio 頁第 1 節）。這一點不變。「被拒是啟動錯誤 `SA-E2`」是 SDL 那一批宣告自己的設計，審查報告把它歸 (b)，不是使用者決定，所以不算推翻。

**別家**：Bevy 重複登記同一個副檔名的 loader 只 `warn!`，照常跑（`~/Code/GitHome/bevy/crates/bevy_asset/src/server/loaders.rs:64-67`）；Godot 的 `add_resource_format_loader` 可以把作者的 loader 放到最前面（`p_at_front`），沒有「被佔」這種失敗（`~/Code/GitHome/godot/core/io/resource_loader.cpp:1270-1283`）。兩家都不讓「loader 已有人登記」使程式起不來。

## 5. 測試、改判定、突變

**新增**（外部可見的行為）：

- logic（`SoundCuesTests.cpp`）：
  - 拿掉一個 cue（例 `landing`）→ 讀得進、那個 cue 沒有值、遺棄清單只有 `landing`、其他 cue 不變。（原寫「clip 是空的」，和第 3 節的形不一致；12-05 照第 3 節改字，判定不變。）
  - 拿掉 `spatial` → 讀得進、遺棄清單有 `spatial`、`HeardGains` 回 `nullopt`。
  - 拿掉 `footsteps` → 讀得進、`FootstepTracker` 走多遠都是 `None`。
  - 產品內容 → 遺棄清單是空的。
- client（`ClientTests.cpp`）：`sfx.json` 少一個 cue 時，`LoadPresentation` 成功、回傳的遺棄清單帶出那個 cue（呼叫方記 log 的那一行不測：log 是呈現）。
- `sdl_audio`（`SDLAudioPluginTests.cpp`）：另一個 loader 先登記 `("sound", "wav")` 再讓 `sdl_audio` Configure → Product 建得起來、`LoaderFailure()` 的碼是 `FormatTaken`、`Failure()` 照舊只講裝置。沒被拒時 `LoaderFailure()` 是 `nullptr`。

**改判定**（照停止條件逐條寫；動工時對照實際的列補行號）：

| 判定 | 守的性質 | 放寬的面 | 收緊的面 | 放寬的性質由誰守 |
|---|---|---|---|---|
| `SoundCuesTests.cpp` 拒絕清單：不改任何一列 | 有寫但不對就拒絕 | 無 | 無 | — |

拒絕清單現有的列（`no groups`、`a cue without a group`、`no occluded gain` 等）全部是「有寫但不完整或不對」，照原則 3 仍然拒絕，所以一列都不動。審查報告說 G4 會動到「no occluded gain」那一列；照原則 3 不會（它是 `spatial` 有寫、少了一個欄位）。`SDLAudioPluginTests.cpp:96` 測的是 `AssetLoaderRegistry` 自己的拒絕（另一個 loader 在 `WavLoader` 之後登記），也不動。（12-05：第 3 節 `groups` 那一列修訂後，`no groups` 那一列不再是「有寫但不對」，改判定見 dev_log。）

**突變**（D184，相關的）：缺 cue 照舊 throw；缺 cue 不進遺棄清單；缺 `spatial` 時用零值照播；缺 `footsteps` 時用零值照走；有寫但不對的 cue 被當成「缺」（放寬過頭）；被拒照舊 `Report`；被拒沒交給 `AudioOutput`。

## 6. 對齊

- **#433（`local_32d777f6`）**：12-04 已對齊（#433 宣告第 4.1、8 節，`300b4092f`）。
  - `sfx.json` 不在＝#433：預設建構的 `SoundSettings`（全部都沒寫）＋一筆檔案層級的遺棄；`content.sound` 不變成 optional。
  - 檔存在時，13 個 cue 與 `groups`／`spatial`／`footsteps` ＝本卡。缺 `groups` 而 cue 寫了群組名照舊報錯（12-05 修訂：改成帶群組的聲音都不出、記一次，見第 3 節的修訂）。
  - 遺棄清單：`ParseSoundSettings` 回自己的清單，`LoadPresentation` 併進同一份回傳，呼叫方記 log。型別由後合併的一方接上。（12-05 審查後改形，#433 已對齊：`ParseSoundSettings` 只回 `std::optional<SoundSettings>`，沒寫的東西由 `present::LeftOut(const SoundSettings&)` 推出，和 #433 的 `LeftOut(const XSettings&)` 是同一組 overload；欄位 `PresentationContent::leftOut`；檔在＝`<root>/<file> does not write <句子>`，檔不在＝只一筆 `<root>/<file> is not there (...)`。合併時 #433 `LoadPresentation` 裡聲音那一格的 `soundLeftOut`（目前回空清單）換成 `LeftOut`。）
  - E4：Plugin 不寫 log，失敗放在讀得到的狀態（放 `AudioOutput` 由本卡判，第 4 節）。
  - G2 的 `ParseEventSound` 兩卡都不動（#397）。
- **#397（`local_b96a35f4`）**：主會話 12-04 判定 #397 §4.8 照 A：`sfx.json` 的 `local_shot`／`remote_shot` 拿掉 clip（只留 volume、maximum_distance、group），升 v7；每把武器的 `viewmodel.event_sounds.json` 加可選的 `"shoot"`。12-04 已和 #397 對齊（#397 同意以下全部）：
  - #397 改：版本常數（v7）、開槍兩個 cue 的規則（v7 的 `local_shot`／`remote_shot` 只有 volume（必填）與 maximum_distance（選填），**寫了 clip 或 group 都拒絕**，cue 迴圈裡的 `IsShotCue` 分支；其他 11 個 cue 照舊要有 clip 與 group——本卡之後，「有寫的 cue」照這條，`IsShotCue` 分支留在「有寫」的那一支裡）、ClientWorld 的開槍播放（`PlaySounds` 的 `shotHeard` lambda：音量＝cue 的 volume × 武器 `"shoot"` 的 gain，群組用武器的，距離用 `remote_shot` 的 maximum_distance）。
  - `ParseEventSound` 兩卡都不動：保持「讀指定的那一個事件，缺就錯」；`magazine_in` 可缺、`"shoot"` 可選由呼叫端先查 `HasMember` 再呼叫（G2 在 #397 的呼叫端做）。
  - 本卡改：每個 cue 可缺（`ParseSoundSettings` 的 cue 迴圈）、三段可缺、遺棄清單、E4。
  - 開槍 cue 沒寫（沒有值）時，即使武器有 `"shoot"` 也不播（缺＝那個效果不出）。#397 先合併；本卡跟上 gyo2 時，在 `shotHeard` lambda 加「cue 沒有值就 return」（只改一處）。
  - 合併時另一處（12-05 設計審查 S2）：`RequestAssets` 現在對每個有值的 cue 請求它的 clip；#397 之後開槍的兩個 cue 有值但沒有 clip，要改成「有值而且 clip 不是空的」才請求，否則會請求一個空名字的素材。
  - 合併時再一處（12-05，`groups` 的裁定）：#397 在 `LoadViewmodel` 的 `eventSound` 用 `sound.groups.empty()` 判斷「沒有群組」（`f2130961d`）；本卡把 `SoundSettings::groups` 改成 `std::optional`，後合併的一方改成 `!sound.groups`（`"groups": {}` 是有寫、沒有名字，照舊拒絕）。端到端測試 `[pvp-sound-groups-absent]`（只寫版本的 `sfx.json` → Client 起得來、兩把槍沒有 reloadSound／shotSound）由後合併的一方補。
  - 版本：本批只放寬讀的一方，不升版（和 #433 對 G6 的判斷相同）。主會話 12-04 裁定照這樣做（HANDOFF `v8-arch-gyo2-approve-433`）：只有 #397 升 v7，先前「後合併的改 v8」作廢；本卡跟上 gyo2 時改讀 v7 的形狀。兩卡誰後合併，誰解 cue 迴圈的衝突。
  - `SoundCuesTests.cpp:59` 的 `gun_shoot` 期望值由 #397 改；本卡新增的案例只拿非開槍的 cue（例 `landing`），避開那幾列。

## 7. 批次與模型／檔位

上段：改資料格式的讀法（放寬）與 Plugin 的啟動錯誤（`SA-E2` 拿掉），屬 navigator「資料形式、公開介面」。

```
v8-arch-gyo2-sound-required
├─ 第 1 步 G4  sfx.json 檔內可缺 ············ 實作 Opus／high
├─ 第 2 步 E4  loader 被拒交給 AudioOutput ··· 實作 Opus／high
└─ 第 3 步     相關突變 Opus／medium；設計審查 Opus／high；純淨 Code Review Fable／high
```

| 步 | 實作者 | 審查者 | 驗證者 | 估時 |
|---|---|---|---|---|
| 1 | Opus／high（本卡） | 設計審查 Opus／high | 同實作者 | 2 h |
| 2 | Opus／high（本卡） | 同上 | 同實作者 | 1 h |
| 3 | — | 純淨 Code Review Fable／high（範圍只給 git range） | — | 1.5 h（含 L1） |

合計約 4.5 h。dev_log 與每步同一個 commit。

## 8. 停止條件

- 要改 `AssetLoaderRegistry` 或 asset Module 才做得到 E4 → 停，回報主會話。
- 要動 `LoadViewmodel` 或 `ParseEventSound` 才做得到 G4 → 停（`ParseEventSound` 兩卡約定不動；`LoadViewmodel` 是 #397 的範圍）。
- 任何一列現有判定必須改 → 停，照第 5 節的表寫說明交主會話。
- 單一問題超過 2 小時，或總時數超過估計 1.5 倍（6.75 h）→ 停，回報。

## 9. 本卡自己判的、可以推翻的

- 缺 `spatial`／`footsteps` ＝那些聲音不出，不用預設值補（第 3 節）。
- ~~缺 `groups` 不另訂規則（有 cue 就照舊要群組）。~~ 12-05 被主會話推翻（`v8-arch-gyo2-sound-groups-absent`，第 3 節的修訂）。
- loader 的拒絕放在 `AudioOutput::LoaderFailure()`，不另建物件（第 4 節）。
- `SA-E2` 這個碼拿掉，不保留成「告知」用的碼（告知走 `LoaderFailure()` 的 `LoaderRegistrationFailureCode`）。

## 10. 未確認

- 無。第 3、4 節引的檔與行號都在 gyo2 `44a696b4a` 與 `~/Code/GitHome` 開檔核對過。
