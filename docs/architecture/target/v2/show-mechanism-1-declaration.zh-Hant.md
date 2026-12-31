<!-- batch: v8-arch-gyo2-show-mechanism -->
# 動工宣告：演出的機制 PR 1（`v8-arch-gyo2-show-mechanism`）

實作卡（Opus 5.6／high），2027-01-01。**使用者 2027-01-01 03:51 已核准這個範圍**（主會話轉達，原話「演出機制五步都動工，那三件事也同意」）；這份只交主會話審。基底 `576e26f82`（素材 PR 3 的分支），主會話通知後才併 master。

種類：機制（遊戲層）。**上段**：使用者看得到，也加資料的欄位。設計：第 8 版（共用筆記夾 `show-mechanism/show-mechanism.zh-Hant.md`，不在 repo）的第 3～6、9 節。

**核心**（使用者原話）：「最後的效果，需要做成機制，而不是功能，聲音是演出的一部分。」

## 1. 做完的樣子

- 天空可以選一段「時間到的演出」。演出是一個 `gyo.timeline` 檔，標記 `time_up` 是時間到的那一刻，所以可以提早開始。
- 出貨的黑洞天空選 `black_hole_end`：長 22 秒，`time_up` 在 12 秒，一段聲音從頭到尾、原音量。所以這個 PR 合併後，**畫面和現在一樣，多了這段聲音**：時間到之前 12 秒開始，到換畫面為止。
- 光、霧、震動、天空的數字、佔多少，這幾種排都能用了，由測試的演出證明；出貨的資料還沒有用到。

## 2. 規則

| 代號 | 規則 | 驗證 |
|---|---|---|
| S-1 | 剩下的時間不超過 `time_up` 的秒數就開始，從「標記 − 剩下的時間」那一秒放。沒有標記是 0。沒有時限不放；載入中不放，載完還在這一段就從中間接上 | `ClientTests`：正常、時限比提早短、載入中、沒有標記、沒有時限 |
| S-2 | 時間到之前，加上這一格的時間後差超過 0.25 秒才跳。單純的畫面卡頓不跳 | `ClientTests`：卡一格 0.5 秒，聲音沒有重播；時限被移動，從新的地方接 |
| S-3 | 時間到的那一格對準一次；差在 0.25 秒內時聲音不停不重播 | `ClientTests` |
| S-4 | 一排從第一個點開始才算數，之前照天空自己的 | `ClientTests`，每一種排 |
| S-5 | 值照 `show.weight` 混進天空、霧、光、鏡頭；沒有那一排就是 1。震動只動鏡頭，不動送出去的瞄準 | `ClientTests` |
| S-6 | 進度沒變、演出的值變了，天空與霧照樣更新；圖片的天空也能有演出的霧。這片天空沒有的數字回報 `NoBinding` | `ClientTests` |
| S-7 | `payload` 是 `組 [volume=] [in=] [out=]`，後三個可以不寫，舊檔照讀。寫錯的那一段不放，記一行是哪一段、哪裡錯。過場也一樣 | `SegmentSoundTests`、`ClientTests` |
| S-8 | 淡化：沒填時，從檔案中間開始的淡入、沒放完就結束的淡出 0.02 秒，其他不淡；從中間接上一律至少淡入 0.02 秒 | `TimelineSoundsTests`，看混音器輸出的樣本 |
| S-9 | 切開但沒移動的兩段是同一個聲音繼續放；音量不同時 0.02 秒變過去 | 同上：接縫落在不同區塊，時間基準帶抖動，輸出和沒切的逐個樣本相同 |
| S-10 | 被換掉、暫停、出發、換畫面：0.3 秒淡掉，剩下不到 0.3 秒就用剩下的。過場照現在直接停 | `TimelineSoundsTests`、`ClientTests` |
| S-11 | 單人在暫停頁與它開的設定頁停住，回來從停的地方接。時間到之後不停 | `ClientTests` |
| S-12 | 檔讀不到、`time_up` 超過一個或不小於長度、「長度 − `time_up`」和天空的 `after_limit.seconds` 不同：不演，記一行，黑洞照舊 | `ClientTests`，出貨的天空也跑一次；`time_up_show` 的寫法在 `SkyCourseTests` |

**設計沒寫細、我照它的意思定的**：
- 值在下一格才混進畫面：時間軸在 `Main/PostUpdate` 走，天空、霧、光、鏡頭在 `Main/Update` 算。差一格，看不出來。
- 演完之後回到遊戲（結算沒來）時，天空維持最後的樣子，震動收掉，和現在一樣。
- S-3 的「不停不重播」寫成一條通用的判斷：跳過去之後，正在響的那一段離該在的地方不到 0.25 秒，就留著它。不必由跳的一方通知。
- 超過 0.25 秒的跳，舊的聲音淡掉 0.02 秒（設計只說 0.3 秒用在被蓋掉、離開、暫停）。
- 震動的擺動從那一排的第一個點算起，停在最後一個點。這和現在黑洞的算法同一個式子，PR 2 才搬得過去。
- 天空要有 `after_limit` 才能選演出，沒有就當作天空的檔寫錯。PR 2 把長度交給演出後拿掉這個限制。

## 3. 用 Engine 的、自己寫的

**用 Engine 的，不改 Engine**：`timeline`（檔、曲線、片段、標記、檢查）、`world_timeline`（`TimelinePlayer`、`TimelineBindings`、片段的進出與原因、`AddTrackWriter`、`WriteTracks`、`RegisterTrackReader`）、`audio`（`Play`、`SetGain` 的漸變、`Stop`）、`world_asset`（載入與依賴）。

**自己寫的**：

| 檔 | 內容 |
|---|---|
| 新 `present/SegmentSound.{hpp,cpp}` | 讀 `payload` |
| 新 `client/TimelineSounds.{hpp,cpp}` | 一個播放器的片段變成聲音：淡化、接縫、放手。過場與演出各有一個；軌道名 `kTimelineSoundTrack`（原 `kCutsceneSoundTrack`）也在這裡；演出的放在 Product 的 buffer，換 World 時還停得掉 |
| 新 `client/ShowView.{hpp,cpp}` | 排的種類、這一格的值（一個 Component）、什麼時候開始、對準、暫停、停掉 |
| `client/DepartureView.cpp` | `SoundCutscene` 改用 `TimelineSounds` |
| `present/Skies.*`、`client/SkyView.*` | 天空多一格 `time_up_show`（素材 id），和天空一起載入 |
| `present/SkyCourse.*` | 擺動的式子抽出來，兩邊用同一份 |
| `client/SkyCourseView.cpp`、`SceneLight.cpp` | 混進演出的值 |
| `client/ClientWorld.cpp` | 登記、載入時等它、鏡頭加上震動 |
| 資料 | 新 `timelines/black_hole_end.json`、`asset_catalog.json` 一筆、`skies.json` 一格 |

為什麼不用 Engine 的 `RegisterTimelineKind`：它在第一個點之前也寫（寫第一個點的值），S-4 不能這樣。`AddTrackWriter` 就是給自己寫的 System 用的。

## 4. 碰到的既有斷言

- `ClientTests.cpp:12288` 用的常數 `kCutsceneSoundTrack` 改名（演出也用它），只改名字，不改判定。
- 其他預計都不改。過場的案例照跑：出貨的過場聲音只有 0.55 秒、從檔頭放，S-8 的預設碰不到它；只有暫停後回來會多 0.02 秒淡入。
- `tests/common/mutation/select.json` 不改（規則類）。

## 5. 執行

| 工作 | 模型／檔位 |
|---|---|
| 實作 | Opus／high |
| 設計審查 | Opus／high |
| 純淨審查：`TimelineSounds`、`SegmentSound` 與它們的測試（播放，機構級） | Fable／high |
| 純淨審查：其餘 | Opus／high |

估 1,350 行（含測試），一個 PR，不拆。

**停止條件**：含測試超過 1,800 行（實際約 1,840，還要加清單分開的幾十行；功能沒有增減，是測試估少了，已告訴主會話）；要改 Engine；要改第 4 節沒列的既有斷言；黑洞的畫面有任何改變；功能要增減。

**這次不做**：環境音的大小、黑洞畫面搬家、`monotone`、時間到的頁面改看演出（PR 2）；編輯器（PR 3a、3b）；怪物的位置與觸發（PR 4）。

## 6. 主會話裁定的一題

**裁定（主會話 2027-01-01）**：先照 A 寫，但不留到 3a。環境音卡先合併；它的 `ContentList.hpp`、`Description.cpp` 併進來之後，在這個 PR 裡把過場與演出的清單分開。理由：工具 1 月上旬就會給別人用，下拉裡不該有選了沒用的東西。**這一段還沒寫**（等環境音卡合併）。

Q1：這個 PR 把演出登記進素材目錄後，編輯器「出発のカットシーン」的下拉會多出 `black_hole_end`，因為那份清單列出所有 `timeline`。選了它不會壞，只是過場 22 秒沒有鏡頭。

- A（建議）：先這樣，PR 3a 做「演出」那一頁時把兩份清單分開。代價：3a 合併前，下拉多一個不該選的。
- B：這個 PR 就分開。要改編輯器讀說明檔的地方，和環境音卡正在改的 `ContentList.hpp`、`Description.cpp` 是同幾行。

## 7. 和其他分支試併（2027-01-01，`9ef717351`）

- `claude/pvp-bgm-9b4486`（`2b45bb2e8`）：一處衝突，`ClientWorld.cpp` 的 `ConfigureClient` 結尾，兩邊各建一個 Product 的 buffer。解法：兩個都留，`SoundPort`、`ShowSounds`、`Ambience` 依序建。
- `claude/gyo2-show-play-near-end`（`7c5a31d74`）：沒有衝突。

## 8. 出貨的聲音

- 使用者 2027-01-01 04:20 答「你們自己做的。可以直接放進公開 repo」（主會話轉達並核對）。`audio/black_hole_end.wav`，內容和交付的 `MindRift-Frenzy.wav` 相同（SHA-256 `5241d5f0…c64c82`），22 秒、立體聲、4.2 MB。作者 yojinn-io，保留權利（`LICENSES/SOURCES.zh-Hant.md`）。
- **讀檔上限**：`WavLoader` 一個檔最多 64 MiB，這個檔 4.03 MiB。環境音同一個上限，各讀各的，不相加。
- **合計音量**：這段的峰值，時間到之前最高 0.43，之後最高 0.81（最後一秒）。混音器相加超過 1 就削掉，所以時間到之後，和它同時響的聲音峰值合計在 0.19 以內才一定不削。它超過 0.5 的樣本只有 0.05%。環境音現在沒有出貨的檔，選了再聽；環境音跟著淡掉是 PR 2。
- 推之前列出歷史裡會公開的素材檔，應該只有這一個。
