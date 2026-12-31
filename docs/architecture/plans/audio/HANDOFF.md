<!-- batch: old-architecture-plans-audio -->
# 音效（GYO::Audio）：交接

更新：2026-10-31。**2026-10-31：`v8-engine-audio-control-plan` 完成（9 項照建議核准；Invariants 與 RC 寫進 audio.md，標 planned）；`v8-engine-audio-control` 六批全部完成（plan、baseline、stop、clips、playhead、live）；依決策 `-pr-line`，和工具線的 `v8-tool-audio-editor-edit` 同一條 PR 線，Engine 部分先在 `claude/v8-engine-audio-control`（未推送）（[CONTROL](CONTROL.md)）。** 以下是之前的狀態：**`v8-engine-audio-plan` 完成（2026-10-30 使用者核准，6 項待決事項照建議）；`v8-engine-audio-core` 完成（2026-10-30，本機 L1 與突變 9／9）；`v8-engine-audio-schedule` 完成（2026-10-30，本機 L1、xhigh 審查、突變 21／21＋TSan 4／4）；`v8-engine-audio-sdl` 完成（2026-10-30，本機 L1、突變 5／5）；`scheduleDelay` 的預設值定為 60 ms（使用者決定）；`v8-engine-audio-record` 完成（2026-10-30，錨點版 L2：299／299 起音落在重建的 frame）。`v8-engine-audio` 四批全部完成；下一步是消費端的 `v8-product-sfx`（同一條 PR 線）。**
本文件是持續記錄器：每批開始、里程碑、停止時，與工作在同一變更中更新。依 Engine 計畫夾的慣例，不點名消費端。

## 現況

- 2026-10-30：`v8-engine-audio-plan` 完成文件（本夾 README、PLAN、HANDOFF），同日使用者核准 6 項待決事項全部照建議（見決策紀錄）；dev_log：[2026_10_30_engine_audio_plan](../../../dev_logs/2026_10_30_engine_audio_plan.zh-Hant.md)。
- `docs/architecture.md` 的 Runtime boundaries 與 Architecture Delta 段落在 `v8-engine-audio-core` 加上（程式出現時才描述）。
- 2026-10-30：使用者說「開始吧」，開始 `v8-engine-audio-core`（high，估 3～4 h）。做法：樣本域的聲部混音做成模組內部類別 `VoiceMixer`（`engine/audio/src`，以樣本位置排程，不含時間換算與佇列），L1 直接測它；公開的 `Mixer`（提交端與時間戳換算）在 `v8-engine-audio-schedule` 包在它外面。這取代 PLAN 寫的「測試用的直接注入」，不在公開 API 留後門。
- 2026-10-30：`v8-engine-audio-core` 完成：`GYO::Audio`（`ClipBank`、內部 `VoiceMixer`）、`gyo_audio_tests` 13 案、SoundLoader 的第一批 L1、連結守衛、[audio.md](../../audio.md)（Design Invariants 的正本）；`ctest --preset core` 35／35，突變 9／9 被殺；dev_log：[2026_10_30_engine_audio_core](../../../dev_logs/2026_10_30_engine_audio_core.zh-Hant.md)。四平台 CI 未跑（PR 線一起跑）。
- 給 schedule 批：`VoiceMixer::Schedule` 含 `GYO_ASSERT`、不是 `noexcept`；PLAN 草案的 `Submitter::Play` 寫成 `noexcept`，要在生產者端驗證就不能 `noexcept`。開始時先定這兩點。
- 2026-10-30：使用者說「開始 v8-engine-audio-schedule。」開始（high，換算、遲到、SPSC 局部 xhigh，估 4～5 h）。開始時定下：①`Submitter::Play` 不是 `noexcept`，在生產者端以 `GYO_ASSERT` 驗證片段與增益；`Render` 改呼叫 `VoiceMixer` 不檢查的 `noexcept` 版本。②提交端的佇列在建立混音器時全部配置好，`CreateSubmitter` 以 atomic 領取一格，任何時候都可呼叫（不必限制在輸出開啟前）。③提交端與混音器以 `shared_ptr` 共用狀態，混音器先銷毀也安全（音效執行緒不持有參考）。④樣本位置改用有號整數，錨點之前的時間（例如第一個區塊之前的事件）才能判為遲到。
- 2026-10-30：**Design Invariant 5 的修訂（v8-engine-audio-invariant5，使用者同意）**：原文「同錨點下兩起點的差＝round(Δ×48000)」在三個以上請求時做不到（各自四捨五入，round(a)−round(b) 可和 round(a−b) 差 1）。使用者選「改成誤差小於 1 樣本」：每個起點是時間戳相對錨點的偏移四捨五入到最近的樣本，同錨點下兩起點的差與 Δ×48000 相差不到 1 個樣本。緩的面：原文要求恰好相等的情況現在容許差 1；締的面：明確規定每個起點本身的位置；守衛：逐一檢查起點等於各自偏移的四捨五入。
- 2026-10-30：`v8-engine-audio-schedule` 完成：公開 `Mixer`、`Submitter`、時間戳換算；`gyo_audio_tests` 32 案；xhigh 審查的確定問題（註解與契約）已修、測試缺口已補；`ctest --preset core` 35／35；dev_log：[2026_10_30_engine_audio_schedule](../../../dev_logs/2026_10_30_engine_audio_schedule.zh-Hant.md)。四平台 CI 未跑。
- 2026-10-30：使用者說「開始 sdl」，開始 `v8-engine-audio-sdl`（high，估 3～5 h）。途中使用者補充：「保持原則，sdl時不會直接被外部調用的。」做法：①後端不提供 `*Native` target，SDL 只在 `engine/audio/backend/sdl/src` 內；L1 也不 include SDL、不呼叫 SDL（驅動以 CTest 的環境變數選擇，子系統計數以行為檢查）。②照既有的 component 機制新增 `SDL_AUDIO`（產品在 project.json 宣告才建置與連結；不隱含 `SDL_PLATFORM`），full 測試設定檔加入它。③`SdlAudioOutput::Open` 接收 `Mixer` 的所有權（取代 PLAN「Mixer 必須比輸出活得久，以 GYO_ASSERT 檢查」：所有權讓順序不會錯，也不必在解構子 assert）；提交端與混音器共用狀態，開啟失敗時仍可送出（無聲）。
- 2026-10-30：`v8-engine-audio-sdl` 完成：`GYO::AudioBackendSDL`、component `SDL_AUDIO`、G1～G3 擴充、`audio_sdl.*` 3 個 CTest、量測程式；`ctest --preset test` 97／97、core 35／35；macOS 的區塊大小已量（dev_log 的表），Windows 未量；dev_log：[2026_10_30_engine_audio_sdl](../../../dev_logs/2026_10_30_engine_audio_sdl.zh-Hant.md)。
- 2026-10-30：使用者決定「預設 60 ms」：`MixerConfig::scheduleDelay` 預設改為 60 ms，加一案守住預設值；依賴預設 0 的兩案改為明寫 0。core 35／35、audio 相關 5／5。
- 2026-10-30：使用者說「開始 record」，開始 `v8-engine-audio-record`（medium；分析程式 high，估 2～4 h）。L2 只記錄，不是判定，所以不事先宣告門檻（AGENTS §14.1 的宣告留給消費端的判定）。做法：①程式 `gyo_audio_onset_record`（不是 CTest）以 `Time::Waiter` 跑 30 FPS 的幀迴圈，在 60 Hz Tick 格點上以 6、7、5 Tick 循環的間隔產生事件，在事件之後的下一幀才送出，時間戳用事件的 Tick 時間；每幀記下 `(Now, renderedFrames)` 估計裝置速率（不新增 API）。②驅動與 hint 由 Python 腳本以環境變數設定（程式與腳本都不呼叫 SDL）：`disk`、每塊 480、timescale 1；另跑一次預設裝置（只有計數與回呼統計，沒有檔案）。③分析：在檔案裡找起音，和事件逐一對應，報告間隔誤差（對 Δt×48000 與以估計速率修正後兩組）、對 Tick 格點與幀格點的距離、收支。
- 2026-10-30：`v8-engine-audio-record` 停止：30 秒紀錄的收支一致（299／299），真實裝置 299 個全部準時；但 disk 驅動在 macOS 上比 Engine 時鐘慢約 7% 而且會漂移，速率修正後的間隔誤差最大 10.9 ms，分不出 Tick 格點和幀格點（121／198）。PLAN「每塊 480 就能準確計時」的前提不成立（AGENTS §14：原因改變計畫的前提）。dev_log：[2026_10_30_engine_audio_record](../../../dev_logs/2026_10_30_engine_audio_record.zh-Hant.md)。
- 2026-10-30：使用者選「A：記錄錨點」。做法：`SdlAudioOutputConfig::anchorLogCapacity`（0＝不記錄）；回呼在渲染前把 `(anchor, 該塊第一個 frame)` 寫進預先配置的 SPSC 環，滿了丟棄並計數；讀取端 `TakeAnchors` 只有一個執行緒。分析時以「送出之後的第一個錨點」（及下一個，因送出與回呼可能同時）重建 `F0 + floor((at−T0)×48000+½) + delay`，和檔案裡的起音逐一比對。
- 2026-10-30：`v8-engine-audio-record` 完成：錨點紀錄（`anchorLogCapacity`、`TakeAnchors`）與 L1；30 秒 L2（只記錄）299／299 起音落在重建的 frame、Engine 時間的間隔誤差最大 0.019 ms、奇數 Tick 198／198；真實裝置 299 個全部準時。給消費端：L2 的判定用錨點重建，不要用 disk 驅動的檔案時間軸（macOS 上慢約 7% 且漂移）。
- 2026-10-30：使用者說「繼續」，進入消費端的 `v8-product-sfx` 的事前準備（未動產品程式）。
  - 使用者的決定：①本機射擊以按下事件的 `InputEvent::timestamp` 為時間戳；②遠端射擊、命中、受擊以 SnapshotTimeline 把事件 Tick 換成顯示時間；③腳步依距離觸發，加上落地聲。
  - 資產：使用者提供 4 個音效（射擊、受擊、換彈、腳步），原檔是 44.1 kHz、32 位元。使用者原話：「這個你先轉好，需求加到 assets editor 中。」以 `scripts/convert_wav.py` 轉成 48 kHz PCM16（窗化 sinc、固定種子的三角抖動，可重現；1 kHz 正弦驗證頻率、振幅、長度），原檔放 `assets/object_fps_pvp/audio/source/`（不登錄 catalog、不打包），說明在 `assets/object_fps_pvp/audio/README.md`（授權待使用者補上）。更正（同日）：產品的內容契約要求資產根目錄下每個檔案都在 catalog，`audio/source/` 與 README 讓 `object_fps_pvp.asset_catalog` 失敗，已移出 repo；來源與轉換記在產品批的 dev_log（`2026_10_30_pvp_v8_product_sfx`）。
  - 需求已傳給工具線會話（`docs/tools/plans/v8/` 的 owner），記進 `v8-tool-assets-editor`。
  - 待決：命中確認與遠端射擊要用哪個音效（使用者只提供 4 個）。
- 2026-10-30：使用者說「開PR推送」。併入 origin/master 後本機 test 102／102、core 37／37，推送並開 PR（Engine 四批與消費端的音效批同一個 PR）。
- 2026-10-30：`audio_sdl.disk` 在 macOS arm64 CI 偶發失敗（錨點記錄在 `TIMESCALE=0` 下被不等待的 disk 驅動填滿）：測試環境改為 `TIMESCALE=0.1` 並加入 100 ms 停頓的回歸測試；dev_log：[2026_10_30_engine_audio_disk_flake](../../../dev_logs/2026_10_30_engine_audio_disk_flake.zh-Hant.md)。
- 2026-10-31：`v8-engine-audio-windows-blocks`（只量測）：Windows 11、i7-8750H、Realtek 內建喇叭（推定為預設裝置）、WASAPI。SDL 預設區塊就是 480，回呼最長間隔最大 11.0 ms → 需要約 44.4 ms，60 ms 足夠；真實裝置兩輪 299／299 準時。disk 驅動有 116～208 ms 的停頓，第一輪 anchored match 297／299（原因未切分；使用者選「A：照現狀記錄」，見決策紀錄 `v8-engine-audio-windows-disk`）。dev_log：[2026_10_31_engine_audio_windows_blocks](../../../dev_logs/2026_10_31_engine_audio_windows_blocks.zh-Hant.md)。
- 2026-10-31：工具線轉來資產工具 `audio_editor` 預覽的需求：停止已送出的聲音、輸出執行中換片段、讀播放位置。這碰到 audio.md 的 Replacement Criteria 1、2 與 Invariant 7。使用者在「修補現有 Mixer」與「重建控制層」之間選「重建控制層」（保留樣本域與時間換算），並核准以 ultracode 規劃。workflow `v8-engine-audio-control-plan`（run `wf_38a2c8c8-6db`）：3 個提案、1 個審查者、1 個對抗式檢查（blocker 1、major 7、minor 12，全部納入）。計畫：[CONTROL](CONTROL.md)；dev_log：[2026_10_31_engine_audio_control_plan](../../../dev_logs/2026_10_31_engine_audio_control_plan.zh-Hant.md)。分支 `claude/v8-engine-audio-control`（未推送）。核准前不改 audio.md 與程式。
- 2026-10-31：使用者「Approve as recommended」，9 項全部照建議（決策紀錄）。依 `-plan` 批的範圍：audio.md 寫入核准的 Invariants 3、4、6、7、8、10、11 與 RC 1～8，尚未實作的部分標「planned」並寫明由哪一批成立；PLAN.md 的範圍加註。偏離計畫一處：`docs/architecture.md` 的 Audio 列與段落描述現有程式，移到 `-live` 批再改（CONTROL 的分批表已更新）。
- 2026-10-31：使用者說「Start baseline」，開始 `v8-engine-audio-control-baseline`（high，估 1～1.5 h）。做法：①特性測試放進 `gyo_audio_tests`（新檔 `CharacterizationTests.cpp`），只用公開 `Mixer`：多個片段、兩個提交端、跨錨點、遲到、佇列滿、聲部滿、飽和、主音量變更，輸出與統計取 FNV-1a 雜湊，在現有程式上錄下（特性測試，不是 Red）。②「不配置」守衛另開執行檔 `gyo_audio_alloc_tests`（替換全域 `operator new`／`delete` 會影響整個執行檔），以 thread_local 旗標只計 `Render` 期間；並以一案示範守衛數得到配置（檢出力）。
- 2026-10-31：`v8-engine-audio-control-baseline` 完成：特性測試的雜湊 `12184034990701221815`（macOS x86_64 錄製，四平台待 CI）、`gyo_audio_alloc_tests`；core 38／38、突變 2／2（`au-ctl-alloc-in-render` 的第一版因最佳化省略配置而存活，改寫突變後被殺）。之後雜湊不同就停下回報，不重錄。dev_log：[2026_10_31_engine_audio_control_baseline](../../../dev_logs/2026_10_31_engine_audio_control_baseline.zh-Hant.md)。
- 2026-10-31：使用者說「開始」，開始 `v8-engine-audio-control-stop`（high，換算與佇列順序局部 xhigh 用 `xhigh-reviewer`，估 4～5 h）。做法：①環的元素從 `PlayRequest` 改成內部的 `Command`（播放、停止、全部停止），入列共用一個函式，所以既有的佇列突變仍然唯一；停止的換算是獨立的一行（突變能只打壞停止）。②`VoiceMixer` 只加停止 frame 與不透明的 cookie，以及依 cookie（或前綴）停止的函式；handle 的知識留在 `Mixer`。③先寫一個「停止入列但不生效」的骨架，讓新測試 Red，再實作。
- 2026-10-31：`v8-engine-audio-control-stop` 完成：`SoundHandle`、`Stop`／`StopAll`、停止的計數與規則（Invariant 10）。core 38／38、突變 40／40（相關的 core、sched、ctl）、TSan 3 次無警告＋4／4。xhigh 審查沒有 blocker；major 2 個（測試缺口）與 minor 全部處置，其中 D3（已開始、在區塊開頭停止的聲部立刻釋放）改了行為但輸出不變。和計畫的差異：結束陣列延到 `-clips`；宣告的 `au-ctl-late-stop-unclamped` 是等價突變，換成 `-uncounted` 與 `-boundary`。test preset 有 3 案在負載 158 下逾時，逐一重跑通過（判為環境）。dev_log：[2026_10_31_engine_audio_control_stop](../../../dev_logs/2026_10_31_engine_audio_control_stop.zh-Hant.md)。
- 2026-10-31：使用者說「開始 clips」，開始 `v8-engine-audio-control-clips`（high，回收順序局部 xhigh 用 `xhigh-reviewer`，估 4～6 h）。做法：①`ClipId` 改 64 位：bank 片段維持 1～N；執行中的片段把 generation（≥1）放在高 32 位、`(提交端索引+1)<<16 | 槽` 放在低 32 位，所以 bank 的 `Contains` 自然不認它。②樣本域只多一個不透明的租約標記：`ScheduledPlay` 帶片段的 view 與標記，`VoiceMixer` 把結束（含被停止釋放）的聲部的標記寫進建立時配置、容量為 `maxVoices` 的陣列，`Mixer` 在每個停止命令與每次 `Render` 後取出，處理租約與交還（計畫的「結束陣列」在這批做）。③驗證抽成內部的 `ValidateClip`，`ClipBank::Add` 與 `LoadClip` 共用，既有突變 `au-clip-rate-unchecked` 的字串不變。④ASan 另建 `build/target/_build/audio-asan`（只建 audio 目標）。
- 2026-10-31：`v8-engine-audio-control-clips` 完成：64 位 `ClipId`、每個提交端的片段槽、`LoadClip`／`UnloadClip`、租約與交還（Invariant 7 的生命期規則）。core 38／38、test 109／109、突變 57／57、TSan 3 次無警告＋6／6、ASan 3 次無報告＋1／1（ASan 對「回收不等交還」3／3 報 heap-use-after-free）。xhigh 審查沒有 blocker；major 1 個（多聲部的租約計數沒有守衛）與 minor 全部處置。新設 `build/target/_build/audio-asan`。dev_log：[2026_10_31_engine_audio_control_clips](../../../dev_logs/2026_10_31_engine_audio_control_clips.zh-Hant.md)。
- 2026-10-31：使用者說「開始 playhead」，開始 `v8-engine-audio-control-playhead`（xhigh，估 3～4 h；收尾的對抗式檢查用 Sonnet 5.5，決策 `-gears`）。做法：①`PlayheadBoard<Hook>`（`engine/audio/src`）：每個聲部一對 atomic（tag、state）；寫端只有 `Assign`（tag 清 0 → 寫 state → 寫 tag）、`Publish`、`Clear`，讀端只有 `Read`；Hook 在每個 store 之後與每個 load 之前被呼叫，正式建置是空操作。②`Mixer` 在每次 `Render` 結尾同步：逐一看聲部，和音效執行緒私有的「已公布 tag」陣列比對，換人就 `Assign`、同一個就 `Publish`、空了就 `Clear`；音效執行緒從不讀 board。③確定性的交錯測試：寫端照真正的轉換（`Clear`、`Assign`、`Publish`）執行，讀端在每次 load 之前把 board 設成「寫端前 n 個 store 之後」的狀態（從頭重放前 n 個 store，以例外停在第 n 個；只在測試的 Hook 允許例外），n 不遞減，窮舉所有組合。
- 2026-10-31：`v8-engine-audio-control-playhead` 完成：`PlayheadBoard`、`Mixer::PlayheadOf`、窮舉交錯測試（182 組）、CTest `gyo_audio_board_readers`（Invariant 4「音效執行緒不讀 board」的原始碼檢查）。core 39／39、test 110／110、突變 70／70、TSan 5 次無警告＋6／6、ASan 3 次無報告＋1／1。Sonnet 5.5 的對抗式檢查推翻不了主張；xhigh 審查沒有 blocker，major 3 個（Mixer 層的聲部重用、非第 0 個聲部、grep 守衛沒有實作）全部處置。和計畫的差異：`-playhead-no-bounds-check` 換成 `-no-validity-check`（實作掃描 tag，不以 handle 當索引）；`au-ctl-board-state-relaxed` 依計畫不列入必殺。dev_log：[2026_10_31_engine_audio_control_playhead](../../../dev_logs/2026_10_31_engine_audio_control_playhead.zh-Hant.md)。
- 2026-10-31：使用者說「開始 live」，開始 `v8-engine-audio-control-live`（medium，測試程式 high，估 2～3 h）。做法：①dummy 驅動：載入、播放、等到 Playing、停止、等到停止生效、卸載、等到能重新載入、播新片段（只靠 5 秒的掛起守衛，沒有時間上界）。②disk 驅動：開啟後載入的片段聽得到，停止 frame 以錨點紀錄重算，接受「送出前最後一個錨點」與「之後第一個錨點」兩個候選（同 record 批）。③只會被 disk 測試殺掉的突變：送進 `Render` 的錨點比記進紀錄的晚 1 ms（`au-sdl-render-anchor-shifted`）。④`docs/architecture.md` 的 Audio 列與段落；PR 線合併前的完整突變在背景跑一次（D184）。
- 2026-10-31：`v8-engine-audio-control-live` 完成：dummy 驅動上停止、換片段、播放頭；disk 驅動上開啟後載入的片段聽得到，停止 frame 等於以錨點重算的值（連跑 30 次通過）；突變 `au-sdl-render-anchor-shifted`。PR 線合併前的完整突變（D184）：`mutations.json` 82／82、TSan 6／6、ASan 1／1；test 110／110、core 39／39。`docs/architecture.md` 的 Audio 列與「audio control layer」一段已補。dev_log：[2026_10_31_engine_audio_control_live](../../../dev_logs/2026_10_31_engine_audio_control_live.zh-Hant.md)。控制層的分支 `claude/v8-engine-audio-control`（未推送）；四平台 CI 未跑。
- 2026-11-04：#138 合併後的 master CI（run 41775642108，linux-x64）在 disk 守衛「stops it at its mapped frame」失敗。使用者說「在這裡切分」，開始 `v8-engine-audio-disk-stop-window`（high，估 2 h）。切分：Test 自身，環境觸發，實作照契約。主因是 SDL 在 `Open` resume 前把靜音寫進 disk 檔（檔案比 mixer 多一個 block）；次要是測試執行緒在 sentAt 與入列之間被耽擱。使用者先選「照選項 1 修」（放寬範圍），查出主因後停下（AGENTS §14：原因改變前提），再選「標記加放寬」。
- 2026-11-04：`v8-engine-audio-disk-stop-window` 實作完成、**判定變更待使用者核准**（Design Invariant 10 的守衛，AGENTS §14.4）：測試在 mixer 的 frame 0 放標記並扣掉檔案開頭，候選範圍延伸到 `Stop()` 返回後第一個 block，遲到計數須和結果一致；新增暫停 1 ms／3 ms 一案；`au-sdl-*` 突變 13／13；閒置 200、滿載 100 次通過。驗證者指出未守住的一面：後端在串流開頭加入的固定延遲（V1）。分支 `claude/v8-engine-audio-disk-stop-window`。dev_log：[2026_11_04_engine_audio_disk_stop_window](../../../dev_logs/2026_11_04_engine_audio_disk_stop_window.zh-Hant.md)。
- 2026-11-04：使用者「核准並開 PR」：判定變更核准，接受「後端在串流開頭加入的固定延遲不再被 disk 守衛抓到」（列入未結事項）。推送並開 PR。（2026-11-12 圖書管理員補註：後續：disk-stop-window 已隨 PR #148 合併，`4a88f67f`）
- 分支：`claude/v8-engine-audio-95a496`（已合併，PR #112）；後續在 `claude/v8-product-sfx-l2`（切自消費端的 v8 計畫分支，未推送）。（2026-11-12 圖書管理員補註：後續：sfx-l2 已隨 PR #113 合併，`d8cca12a`；Engine 的 audio-control 已隨 PR #139 合併，`8a713b1e`）
- 2026-11-13：`v8-arch-audio-playhead-test-fix`（架構師的任務卡）：舊的 TSan 輪詢案在 CI 曾一個音都沒讀就通過，換成確定性的逐區塊案與 TSan 壓力案（獨立 CTest `gyo_audio_playhead_stress`，TSan 建置每輪上限 60 s、其餘 20 s）；DI 4 守衛文字經使用者核准；並行下同一音的讀取順序仍靠 board 窮舉交錯測試與 review。dev_log：[2026_11_13_arch_audio_playhead_test_fix](../../../dev_logs/2026_11_13_arch_audio_playhead_test_fix.zh-Hant.md)。

## 代號對照

| 代號 | 白話 |
|---|---|
| `v8-engine-audio-plan` | 建本計畫夾、定介面與約束（本批） |
| `v8-engine-audio-core` | 片段庫、聲部與離線混音 |
| `v8-engine-audio-schedule` | 提交佇列與「時間戳 → 樣本位置」 |
| `v8-engine-audio-sdl` | SDL 輸出後端 |
| `v8-engine-audio-control` | 控制層重建：停止、執行中換片段、播放頭（[CONTROL](CONTROL.md)） |
| `v8-engine-audio-control-plan` | 控制層重建的計畫與 Invariants 修改案 |
| `v8-engine-audio-control-baseline` | 先固定 PvP 形狀的輸出與「音效執行緒不配置」守衛 |
| `v8-engine-audio-control-stop` | 聲音代號與停止 |
| `v8-engine-audio-control-clips` | 執行中載入、卸載與回收片段 |
| `v8-engine-audio-control-playhead` | 公布播放位置 |
| `v8-engine-audio-control-live` | SDL 上的驗證與收尾 |
| `v8-engine-audio-record` | disk 驅動的量測（只記錄）與收尾 |
| `v8-engine-audio-disk-stop-window` | disk 守衛的停止 frame 偶發失敗：開頭標記與 block 範圍 |
| `v8-engine-audio-producers` 等 | 2026-10-30 核准的 6 項決策（決策紀錄） |

## 閱讀入口

1. [進度與執行規則](README.md)。
2. [批次計畫](PLAN.md)：範圍、公開介面草案、Design Invariants（草案）、Replacement Criteria、分批、驗收。
3. 本文件：等使用者決定的事、研究事實、消費端的壓力摘要。
4. 相關契約：[time.md](../../time.md)（時間基準）、[platform-sdl.md](../../platform-sdl.md)（SDL 隔離與 Invariant 1、2、8）、[error-handling.md](../../error-handling.md)。

## 等使用者決定

目前沒有。

### `v8-engine-audio-control-*`：控制層重建計畫的 9 項（2026-10-31 提出；同日全部照建議核准，見決策紀錄）

每項第一個選項是建議。機制與證據見 [CONTROL](CONTROL.md) 標示的節。

| 代號 | 問題 | 選項與取捨 | 證據 |
|---|---|---|---|
| `v8-engine-audio-control-invariants` | Design Invariants 與 Replacement Criteria 的修改 | **A（建議）照 CONTROL 的修改案**：3、4、6 加嚴；7 放寬一面（輸出執行中可以載入，由生命期規則與守衛接手原本保護的性質）；8 拆成兩句；新增 10（停止）、11（handle 不混淆）；RC1、RC2 改寫，新增 RC7、RC8。B：逐項修改後再核准。C：延後 | CONTROL「Design Invariants 與 Replacement Criteria 的修改案」 |
| `-stop-timing` | 停止什麼時候生效 | **a（建議）帶時間戳，和播放同一套換算**：Invariant 8 保持純粹，但延遲等於 `scheduleDelay`（工具可調低自己的）。b：在取出它的區塊立刻生效：延遲小一點，但 Invariant 8 要退成「給定每個命令被哪個區塊取出」。c：兩者都提供 | CONTROL「成熟方案的參考」（Web Audio、FMOD、miniaudio、Unity 都用帶時間的停止） |
| `-clip-model` | 執行中的片段放哪裡 | **a（建議）每個提交端自己的槽，卸載走同一個環**：順序只靠一個 SPSC 環與一個 release／acquire 旗標。b：混音器共用池、另開控制環與 mutex：任何提交端都能播任何片段，但要證明跨環的順序。c：任何執行緒都能釋放（旗標＋epoch）：讓競態成為合法結果。d：整個混音器熱抽換：重設 `renderedFrames`、切斷錨點紀錄、所有聲音中斷 | CONTROL「機制」；綜合計畫的 D3、D4 |
| `-playhead-hook` | 播放頭的順序怎麼驗證 | **a（建議）在 board 留 Hook 範本參數，做確定性的交錯測試**：正式程式多一個測試接縫（正式建置是空操作），但殺得掉「寫端順序錯」的突變。b：只用 TSan 壓力測試：機率性，殺不掉寫端順序的突變 | CONTROL 風險 2；對抗式檢查 M5 |
| `-stop-click` | 停止時要不要淡出 | **a（建議）硬切**，聽過再說。b：固定約 64 frame 的整數斜坡：屬於 RC2 的「淡出」，而且要重新證明切法無關 | CONTROL 風險 5 |
| `-clipid-width` | `ClipId` 的寬度 | **a（建議）64 位、不透明**：PvP 不受影響（只當不透明 id 用）。b：維持 32 位、16 位 generation：同一個槽重載 65,536 次後會繞回 | CONTROL「公開介面草案」 |
| `-l2` | 要不要新的 L2 | **a（建議）不要**：disk 驅動的 L1 就是精度檢查，CI 是主要標準。b：重跑一次 `onset_record`，只記錄：需要一台機器的時間 | CONTROL `-live` 批 |
| `-pr-line` | PR 怎麼開 | **a（建議）和工具線的 `v8-tool-audio-editor-edit` 同一條 PR 線，Engine 的批次先做**：子系統和第一個消費端一起合併的慣例。b：Engine 單獨開 PR：會合併一個還沒有消費端在用的 API | README「執行規則」 |
| `-gears` | 檔位與引擎 | **A（建議）照 CONTROL「分批」的樹**：引擎全部繼承；`-playhead` 的對抗式檢查另外用不同的引擎（Sonnet 5.5，低於主對話，所以不需要另外同意；目的是避免同一引擎共有盲點）。B：全部同一引擎 | `agents/effort-gearbox.md`「エンジン」 |

此外，「重新檢視前提」（AGENTS §14）的選項是：不做執行中的片段，工具每次改設定就重建混音器與輸出。這和 F2「不重建輸出」衝突，使用者已選擇重建控制層，所以不建議；列出只為完整。

### 之前的待決事項（已決定）

### `v8-engine-audio-l2-premise`：起音量測的做法（2026-10-30 提出；同日決定 A，見決策紀錄）

- 現象：disk 驅動以每塊之後的 `SDL_Delay(10)` 模擬即時；macOS 上每次晚醒約 0.75 ms，裝置慢約 7%，而且會漂移。混音器以錨點和名目 48000 換算，起點因此偏差 7% ×（事件到錨點的距離＋delay），約 1～4 ms；加上漂移，最大 10.9 ms。
- 影響：消費端原本要以 disk 驅動判定「起音間隔對應射擊 Tick，而不是 33 ms 的幀格點」，這需要誤差小於約 8 ms，disk 驅動在 macOS 上做不到。
- 選項：
  - **A（建議）加一個診斷：輸出記錄每次回呼的錨點 `(T0, F0)`**（有上限的環，只供紀錄與驗收）。分析時用錨點重建每個請求「應該」落在的 frame，逐一比對起音，預期誤差 0 frame，和 disk 的計時無關；間隔也能以錨點換回 Engine 時間。代價：後端多一個中立的診斷 API（約 1～1.5 h），需要 audio.md 補契約。
  - B：保留現狀，消費端的門檻納入模型項（速率誤差 × 距離），並改在 Linux／Windows 的 disk 驅動上量（晚醒較小時誤差較小，未量）。
  - C：消費端的 L2 改為離線：把真實的事件時間戳與假錨點餵給 `Mixer::Render`，不經裝置；量得到換算，量不到裝置。
  - D：調 `SDL_AUDIO_DISK_TIMESCALE` 補償：只能以整數毫秒調，macOS 的晚醒又會變，不建議。
- 證據：[record 的 dev_log](../../../dev_logs/2026_10_30_engine_audio_record.zh-Hant.md)；主 checkout 的 `build/target/_build/test/logs/audio-onset-record-20261030/`。


### `v8-engine-audio-delay-default`：`scheduleDelay` 的預設值（2026-10-30 提出；同日決定 A，見決策紀錄）

- 機制：請求的時間戳是事件發生的時刻。消費端最晚在下一幀才送出（30 FPS 時最多 33.3 ms），音效執行緒最晚在下一次回呼才取出（macOS 預設區塊最多 21.5 ms，每塊 480 時 10.9 ms）。要準時，`scheduleDelay` 至少是兩者之和；不夠時聲音貼在區塊開頭播放，連射間隔就被打亂（計入 `playedLate`）。
- 取捨：`scheduleDelay` 也是本機射擊聽到聲音的延遲下限。
- 數據（macOS Intel、CoreAudio）：30 FPS＋預設區塊 ≈ 55 ms；30 FPS＋480 ≈ 44 ms；60 FPS＋預設 ≈ 38 ms；60 FPS＋480 ≈ 28 ms。Windows 未量。
- 選項：**A（建議）預設 60 ms**：30 FPS 與 SDL 預設區塊下不遲到；消費端可依自己的幀率與區塊調低。B：預設維持 0，要求消費端一定要設定：忘了設定時每個聲音都遲到（只表現在計數）。C：等 Windows 量完、或等 `v8-engine-audio-record` 的 L2 再定。
- 證據：[sdl 的 dev_log](../../../dev_logs/2026_10_30_engine_audio_sdl.zh-Hant.md) 的表；`tests/common/audio_sdl/BlockRecord.cpp`。

### 已決定（2026-10-30 核准前的原文）

下表是 2026-10-30 核准前的原文（每項附機制、取捨、證據位置；第一個選項是建議），保留作為決策的依據；結果見決策紀錄。

| 代號 | 問題 | 選項與取捨 | 證據 |
|---|---|---|---|
| `v8-engine-audio-producers` | 播放請求從幾個執行緒來、怎麼進音效執行緒 | **A（建議）每個生產者執行緒一個提交端**：建立混音器時固定上限（預設 4），每個提交端是 SPSC，混音器在回呼裡依序取出。無鎖、簡單、可證明；代價是生產者要在開始前登記，且同一時刻的兩個請求跨提交端時，取出順序不代表時間順序（起點仍由時間戳決定，不受影響）。<br>B 只有一個 SPSC：消費端要自己把各執行緒的事件匯到一個執行緒，等於把佇列做在產品裡。<br>C 無鎖 MPSC：任何執行緒都能送；正確性更難證明，需要更多 xhigh 時間（估 +2～3 h） | 消費端的 Client 有主執行緒、模擬、網路三個角色（`apps/object_fps_pvp/src/Pvp/ClientSimulationRole.cpp:150`、`ClientConnection.cpp`）；本機射擊與套用 snapshot 的事件可能出在不同角色 |
| `v8-engine-audio-clip-format` | 片段資料怎麼交給混音器、非 48 kHz 怎麼辦；`SoundLoader` 的測試誰補 | **A（建議）**：`GYO::Audio` 自己的 `ClipBank` 複製 PCM16；非 48 kHz 回錯；消費端把 `SoundAsset` 的欄位交進來；`SoundLoader` 的測試在 `v8-engine-audio-core` 順手補（約 0.5 h，因為這是第一次有人用它）。<br>B：`GYO::Audio` 依賴 `GYO::Engine` 直接收 `SoundAsset`：少一層轉交，但新增 Audio → Engine 的邊，離線測試要連整個 Engine。<br>C：加重新取樣：資產可以任意取樣率，但多一段要驗證的 DSP；消費端已決定以腳本產生 48 kHz WAV（消費端 v7 D38，待它確認） | `engine/asset/include/engine/asset/loaders/SoundLoader.hpp:16-21`、`engine/asset/src/loaders/SoundLoader.cpp`（沒有檢查取樣率）；repo 內沒有任何使用者或測試（`grep -rn SoundLoader apps tests engine`） |
| `v8-engine-audio-delay` | 排程延遲 `D`（加在每個起點上的常數）預設多少 | **A（建議）可設定，預設值在 `v8-engine-audio-sdl` 量完 macOS 與 Windows 的實際區塊大小後提案**（只記錄，例如兩個區塊長）。<br>B 現在固定（例如 30 ms）。<br>取捨：`D` 大，本機射擊聽起來延遲多；`D` 小，晚到的請求變多，遲到的聲音貼在區塊開頭，連射間隔就被破壞。`D` 必須至少涵蓋「事件發生 → 下一幀送出 → 下一次回呼」，30 FPS 時光是幀量化就有最多 33 ms | PLAN「時間戳換算成樣本位置」；區塊大小的預設見下面研究事實 2 |
| `v8-engine-audio-late` | 遲到的請求怎麼處理 | **A（建議）立刻在區塊開頭播放，計入 `playedLate` 與 `maxLateness`**：玩家仍聽得到，計數讓 L2 看得出來。<br>B 遲到超過某個上限就丟棄並計數：避免很舊的聲音（例如卡頓後一次湧入的腳步聲）疊在一起；上限要另外定。可以等 L2 或消費端的批次觀測到需要時再加 | — |
| `v8-engine-audio-l2` | L2 怎麼處理 `disk` 驅動的計時誤差；Engine 是否有自己的 L2 | **A（建議）**：Engine 有自己的 L2（只記錄），固定 `SDL_AUDIO_DEVICE_SAMPLE_FRAMES=480`（10 ms 整，不截斷），並以記下的錨點估計速率、報告修正前後兩組誤差；消費端的 L2 判定門檻在消費端的音效批開始前宣告。<br>B：只有消費端的 L2：少 2～3 h，但門檻沒有 Engine 端的來源，速率誤差會混在產品的量測裡。<br>這一項是 L2 的「構想」，不是判定；門檻依 AGENTS §14.1 在看結果前另外宣告 | 研究事實 3 |
| `v8-engine-audio-gears` | 分批、檔位與引擎 | 照 PLAN「分批」：四批都是 high（或 medium），schedule 局部 xhigh 用 `xhigh-reviewer`，引擎全部繼承（Opus 5.5）；沒有高於主對話的項目。是否需要 ultracode：不建議（介面與風險集中在 schedule 一批，xhigh 審查者 1 人已足夠） | `agents/effort-gearbox.md`；消費端計畫的 audio-line 列（已核准「局部 xhigh 用 `xhigh-reviewer`（引擎繼承）」） |

本計畫的範圍（PLAN「不做」）若要調整，例如 v8 就要迴圈或停止聲音，另提給使用者決定；那會改變 Replacement Criteria 2 與介面形狀。

## 決策紀錄

| 日期 | 決策 | 來源 |
|---|---|---|
| 2026-10-08 | （繼承）Engine 子系統的分配包含 Audio；每個 Engine 子系統與它的第一個消費端放在同一個 PR | 消費端 v7 D27；時間、執行緒與 Trace 計畫 |
| 2026-10-08 | （繼承）audio 計畫夾在音效批開始時建立；2026-10-14 改為在消費端 v8 的音效批開始時建立 | 消費端 v7 D28、D76 |
| 2026-10-30 | （繼承）消費端 v8 把音效排第一優先；Engine 部分分為 plan → 實作兩批，實作局部 xhigh 用 `xhigh-reviewer`（引擎繼承） | 消費端 v8 計畫的 audio-line |
| 2026-10-30 | `v8-engine-audio-producers`＝A：每個生產者執行緒一個 SPSC 提交端，建立混音器時固定上限（預設 4） | 使用者：「audio 計畫的 6 項待決事項都照建議核准」 |
| 2026-10-30 | `v8-engine-audio-clip-format`＝A：`ClipBank` 複製 PCM16，非 48 kHz 回錯，`GYO::Audio` 不依賴 `GYO::Engine`；`SoundLoader` 的測試在 `v8-engine-audio-core` 補 | 同上 |
| 2026-10-30 | `v8-engine-audio-delay`＝A：`scheduleDelay` 可設定，預設值在 `v8-engine-audio-sdl` 量完 macOS 與 Windows 的區塊大小後提案 | 同上 |
| 2026-10-30 | `v8-engine-audio-late`＝A：遲到的請求在區塊開頭立刻播放，計入 `playedLate` 與 `maxLateness`，不丟棄 | 同上 |
| 2026-10-30 | `v8-engine-audio-l2`＝A：Engine 有自己的 L2（只記錄），固定 `SDL_AUDIO_DEVICE_SAMPLE_FRAMES=480`，以錨點估計速率並報告修正前後的誤差；消費端 L2 的門檻在消費端音效批開始前宣告 | 同上 |
| 2026-10-30 | `v8-engine-audio-invariant5`：audio.md Design Invariant 5 改為「每個起點＝偏移四捨五入；同錨點兩起點的差與 Δ×48000 相差不到 1 樣本」 | 使用者（AskUserQuestion 選「改成誤差小於 1 樣本（建議）」） |
| 2026-10-30 | `v8-engine-audio-invariant5-clamp`：xhigh 審查後，Invariant 5 加上「對錨點前後 1 小時內的時間戳；超過的偏移夾在 1 小時」，捨入寫明 floor(x+½)（負數也往 +∞） | 使用者（AskUserQuestion 選「加限定語並寫明捨入（建議）」） |
| 2026-10-30 | `v8-engine-audio-far-ahead`：太遠未來的請求一取出就算準時並佔住聲部（可能讓混音器飢餓）；先不改行為，記為未結事項，等 sdl 批定 delay 或消費端觀測到時再決定是否加前瞻上限 | 使用者（AskUserQuestion 選「先記錄，等壓力（建議）」） |
| 2026-10-30 | `v8-engine-audio-delay-default`＝A：`MixerConfig::scheduleDelay` 的預設為 60 ms（30 FPS＋macOS 的 SDL 預設區塊不遲到；消費端可調低）。Windows 的區塊大小未量 | 使用者：「預設 60 ms」 |
| 2026-10-30 | `v8-engine-audio-l2-premise`＝A：輸出端以有上限的環記錄每次回呼的錨點 `(T0, F0)`（只供紀錄與驗收），起音量測以錨點重建預期的 frame 逐一比對 | 使用者：「A：記錄錨點」 |
| 2026-10-31 | `v8-engine-audio-windows-disk`＝A：Windows 上 disk 驅動有 116～208 ms 的停頓，30 秒紀錄第一輪 297／299 起音落在重建的 frame（第二輪 299／299），原因未切分；照現狀記錄，Windows 的 disk 結果不當判定，不加診斷、不改量法 | 使用者：「A：照現狀記錄」 |
| 2026-10-31 | 工具預覽的增強採「重建控制層」（保留樣本域與時間換算），規劃用 ultracode | 使用者：「Rebuild control layer」、AskUserQuestion 選「ultracode（建議）」 |
| 2026-10-31 | `v8-engine-audio-control-invariants`＝A：照 CONTROL 的修改案（3、4、6 加嚴；7 放寬一面；8 拆成兩句；新增 10、11；RC1、RC2 改寫，新增 RC7、RC8） | 使用者：「Approve as recommended」（9 項全部照建議） |
| 2026-10-31 | `-stop-timing`＝a：停止帶時間戳，和播放同一套換算 | 同上 |
| 2026-10-31 | `-clip-model`＝a：每個提交端自己的片段槽，卸載走同一個環 | 同上 |
| 2026-10-31 | `-playhead-hook`＝a：board 留 Hook 範本參數，做確定性的交錯測試 | 同上 |
| 2026-10-31 | `-stop-click`＝a：硬切，聽過再說 | 同上 |
| 2026-10-31 | `-clipid-width`＝a：`ClipId` 64 位、不透明 | 同上 |
| 2026-10-31 | `-l2`＝a：不加新的 L2 | 同上 |
| 2026-10-31 | `-pr-line`＝a：和工具線的 `v8-tool-audio-editor-edit` 同一條 PR 線，Engine 的批次先做 | 同上 |
| 2026-10-31 | `-gears`＝A：照 CONTROL「分批」；`-playhead` 的對抗式檢查用另一個引擎（Sonnet 5.5） | 同上 |
| 2026-11-04 | `v8-engine-audio-disk-stop-window`：Design Invariant 10 的 disk 守衛改為「以 mixer frame 0 的標記扣掉檔案開頭、候選為 sentAt 前最後一個到 `Stop()` 返回後第一個 block、遲到計數須一致」；接受後端在串流開頭加入的固定延遲不再被抓到 | 使用者：「核准並開 PR」 |
| 2026-10-30 | `v8-engine-audio-gears`：照 PLAN「分批」的檔位與引擎（全部繼承，schedule 局部 xhigh 用 `xhigh-reviewer`），不用 ultracode | 使用者：「audio 計畫的 6 項待決事項都照建議核准」 |

## 研究事實（2026-10-30）

1. **SDL 版本**：`third_party/sdl3/CMakeLists.txt:10` 是 `release-3.4.0`；以下行號取自主 checkout 的 `build/target/_build/test/_deps/sdl3-src`（版本號 3.4.0，`include/SDL3/SDL_version.h:56,65`）。
2. **預設區塊大小**：`src/audio/SDL_audio.c:151-165` 的 `SDL_GetDefaultSampleFramesFromFreq`：有 `SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES`（`SDL_hints.h:345`）就用它，否則 48 kHz 時是 1024 樣本（21.33 ms）。實際裝置可能改變它（CoreAudio、WASAPI 各自決定），所以 `D` 的預設要實測。
3. **`disk` 驅動的計時**：`src/audio/disk/SDL_diskaudio.c:123` 的 `io_delay = sample_frames * 1000 / freq`（整數毫秒，截斷），`:125-131` 以 `SDL_AUDIO_DISK_TIMESCALE`（`SDL_hints.h:467`）縮放；`:35` 每塊之後 `SDL_Delay(io_delay)`（相對等待）。1024 樣本時延遲 21 ms 比實際 21.33 ms 短約 1.6%；`SDL_Delay` 的晚醒又讓它變慢。`SDL_AUDIO_DISK_TIMESCALE=0` 時不等待，適合只檢查結構的 L1。輸出檔名由 `SDL_AUDIO_DISK_OUTPUT_FILE`（`SDL_hints.h:454`）指定；驅動由 `SDL_AUDIO_DRIVER`（`:481`）選；也有 `dummy` 驅動（`src/audio/dummy`）。
4. **SDL 子系統的 owner**：Engine 內唯一的 `SDL_InitSubSystem` 是 `engine/platform/sdl/src/SdlPlatform.cpp:105`（VIDEO）。platform-sdl.md Invariant 8 規定各子系統由 owner 以參考計數初始化，所以 AUDIO 由音效後端擁有，不經 `SdlPlatform`。
5. **G3 的清單**：`tests/common/platform_sdl/CMakeLists.txt:82-86` 對 platform、main 與各後端呼叫 `gyo_expect_private_sdl`；新後端加進這份清單即可，不需要改 G3 的規則。
6. **`SoundLoader`**：`SoundLoader.cpp` 接受 PCM（格式 1）、16 位元、1 或 2 聲道，取樣率照讀不檢查；`engine/CMakeLists.txt:57` 編進 `GYO::Engine`。repo 內沒有程式或測試使用它。
7. **時間基準的型別**：`Engine::Time::TimePoint`／`Duration`（`engine/time/include/engine/time/MonotonicClock.hpp:19-22`），錯誤型別的寫法照 `Waiter.hpp:12-25`（`Base::Error<Code>` 加 `ToString`）。

## 消費端的壓力摘要

- 提出需求的消費端是一個 4 人連線 FPS，Client 以 30 FPS 以上繪製，模擬是 60 Hz 的固定步。它要的聲音：本機射擊（輸入事件的時間戳）、命中確認、受擊、換彈、遠端射擊、腳步。
- 它的原計畫（v7 交接「P6：音效」，2026-10-14 移到 v8）：中立混音器（PCM16、48 kHz、自己的樣本計數、即時安全的有界 SPSC、依時間戳換算樣本位置）＋SDL 後端（`SDL_OpenAudioDeviceStream` 的回呼）；L2 以 `SDL_AUDIO_DRIVER=disk` 在 30 FPS 連射，檢查起音間隔對應射擊 Tick，而不是 33 ms 的幀格點。本計畫照這個規格展開，沒有改變它。
- 音效資產的來源：消費端傾向以腳本程序產生 48 kHz WAV（可重現、授權單純），在它的音效批開始前確認。本計畫因此不做重新取樣（`v8-engine-audio-clip-format`）。
- 伺服器端程序沒有聲音；它的連結閉包不含音效 target 是消費端的檢查。

## 未結事項

- **太遠未來的請求佔住聲部**（`v8-engine-audio-far-ahead`，2026-10-30 使用者決定先記錄）：請求在取出時就計為準時；時間戳在未來（最多 1 小時，例如 `TimePoint::max()` 或錯誤的時間）時佔住一個聲部到那時。預設 32 個聲部，32 個這種請求就讓混音器只剩 `droppedNoVoice`。若要加前瞻上限，會在收支（Invariant 6）加第 5 種分類。
- **後端在串流開頭加入的固定延遲沒有守衛**（`v8-engine-audio-disk-stop-window`，2026-11-04 使用者接受）：disk 守衛以標記扣掉檔案開頭，分不出 SDL 在 resume 前寫的靜音與後端多塞的 frame（驗證者的 V1）。延遲不在 Invariants 3、10 的契約裡；要守它需要看得到 SDL 串流的測試或 Engine 的變更。
- **記憶體順序的守衛只在本機 TSan**：一般建置與 macOS 預設的 TSan 都抓不到環的 release／acquire 放寬；要 `TSAN_OPTIONS=ignore_interceptors_accesses=0`（`scripts/mutations-tsan.json`）。CI 沒有 TSan job。

- 真實裝置上的區塊大小、回呼抖動、裝置切換（拔耳機）時 SDL 的行為：在 `v8-engine-audio-sdl` 只記錄，Windows 在 CI 以外的實機只做 CI 做不到的項目。

## 時間紀錄

| 批次 | 估時 | 實際 | 備註 |
|---|---|---|---|
| `v8-engine-audio-plan` | 3～5 h（開始時重估：3 h，範圍明確、只寫文件） | 約 1.5 h（核准與記錄另約 0.2 h） | 閱讀 v8／v7 計畫、`SoundLoader`、SDL 隔離契約與 SDL 3.4 的音效驅動原始碼 |
| `v8-engine-audio-core` | 3～4 h | 約 1.5 h | 建置與突變在背景約 20 分鐘 |
| `v8-engine-audio-schedule` | 4～5 h | 約 2.5 h | 含 xhigh 審查約 18 分鐘、兩次 Invariant 5 的決定 |
| `v8-engine-audio-sdl` | 3～5 h | 約 2 h | 含完整 test preset 的建置與 CTest |
| `v8-engine-audio-record` | 2～4 h | 約 2.3 h | 第一輪 1.3 h（停在 `v8-engine-audio-l2-premise`）＋錨點 1 h |
| `v8-engine-audio-control-plan` | 2～3 h | 約 2 h | workflow 約 22 分鐘（5 個 agent）＋整理與寫文件 |
| `v8-engine-audio-control-baseline` | 1～1.5 h | 約 0.7 h | 含 core 建置、CTest 約 1 分鐘、突變 2 次 |
| `v8-engine-audio-control-stop` | 4～5 h | 約 2.5 h | 含 xhigh 審查約 13 分鐘、突變 3 輪（背景） |
| `v8-engine-audio-control-clips` | 4～6 h | 約 3 h | 含 xhigh 審查約 12 分鐘、ASan 建置、突變 3 輪（背景） |
| `v8-engine-audio-control-playhead` | 3～4 h | 約 2.5 h | 含 xhigh 審查約 10 分鐘、Sonnet 檢查約 2 分鐘、突變 3 輪（背景） |
| `v8-engine-audio-control-live` | 2～3 h | 約 1 h | 含完整突變（背景，約 25 分鐘） |
| `v8-engine-audio-disk-stop-window` | 2 h（切分）＋1.5 h（修正） | 約 1.5 h＋約 1.5 h | 含驗證者約 10 分鐘、突變（背景）；中途因主因改變停下一次 |
