# docs/architecture/target/v2：GYO2 線的文件

`gyo2` 分支上重建通用引擎（`v8-arch-rebuild`）的文件都放這裡（使用者 2026-11-14，`v8-arch-gyo2-docs-target-v2`）。
2026-11-14 以前 Kernel 研究線（改造舊架構）的計畫、規格與紀錄在 [`../../plans/kernel/`](../../plans/kernel/README.md)，是參考，不是這條線的現況。

**先讀**：[HANDOFF.md](HANDOFF.md)（現況與 2026-12-21 之後的決定）；之前的決定在 [handoff-2026-11-14_2026-12-21.zh-Hant.md](handoff-2026-11-14_2026-12-21.zh-Hant.md)。

## 給作者看的

- [orchestration.zh-Hant.md](orchestration.zh-Hant.md)：編排層（`engine/orchestration`）的 Design Invariants O-1～O-11 與 Replacement Criteria（`v8-arch-gyo2-orchestration-skeleton` 合併前核准定稿；`v8-arch-gyo2-time-events` 改 O-1、O-4、O-11；`v8-arch-gyo2-authority-rollback` 在 O-2 補 `ModuleBuffer`（建 World 時 Module 之間、作者與 Module 之間的共用處）、加 RC-O10，最終文字使用者 2026-11-22 核准）。
- [world-time.zh-Hant.md](world-time.zh-Hant.md)：時間 Module（`engine/modules/world_time`）——Resource、System、取樣、和讀檔／回滾／權威的交界、Design Invariants（型別 1～3、WT-1～WT-6）與 Replacement Criteria（`v8-arch-gyo2-time-events`，最終文字在合併前核准定稿；`v8-arch-gyo2-authority-rollback` 補 WT-1 的 `Resimulation` 每次準備放 false、WT-5 的伺服器權威 tick 寫者檢查，型別 3 改成逐型別雜湊，最終文字使用者 2026-11-22 核准）。
- [authority.zh-Hant.md](authority.zh-Hant.md)：權威 Module（`engine/modules/authority`）——權威登記、策略的插口、伺服器權威策略的啟動檢查（AU-E1～AU-E9，含從 Kernel 搬來的 Z6、Z8、D-E15）、一致性指紋、digest、G-5 的匯出；Design Invariants DI-A 1～12 與 Replacement Criteria（`v8-arch-gyo2-authority-rollback`，最終文字使用者 2026-11-22 核准）。
- [rollback.zh-Hant.md](rollback.zh-Hant.md)：回滾 Module（`engine/modules/rollback`）——`RollbackStrategy` 的契約、公開登記、官方策略（記錄、判斷、還原、重跑、輸入的歷史、權威值的入口）；Design Invariants R-1～R-8（R-7 取代 Kernel 的 D-E16）與 Replacement Criteria（含從 Kernel 搬來的「回滾等價破裂」；`v8-arch-gyo2-authority-rollback`，最終文字使用者 2026-11-22 核准）。
- [audio.zh-Hant.md](audio.zh-Hant.md)：混音器 Module（`engine/modules/audio`）——clip、voice、提交口與它的執行緒契約、時間點的換算、後端要求的介面；Design Invariants 1～11 與 Replacement Criteria 1～9（`v8-arch-gyo2-audio-review` 從 master 的 `audio.md` 搬來改寫，最終文字在合併前核准定稿）。
- [image.zh-Hant.md](image.zh-Hant.md)：圖片 Module（`engine/modules/image`）——一種像素排法（RGBA8、第 0 列在最上面、列距＝寬×4，R2b 照它讀）、`image`／`png` 的 Data Contract 與 `PngLoader`（stb_image 只在 `src/adapters/stb_image/`）；Design Invariants IM-1～IM-4 與 RC-IM1～RC-IM3（`v8-arch-gyo2-sdl-i`，最終文字在合併前核准定稿）。
- [boot-logo.zh-Hant.md](boot-logo.zh-Hant.md)：Engine 的啟動 Logo（`engine/modules/boot_logo`，`default=follow`）——預設顯示 Engine 的 Logo、作者換圖換色或關掉、最短時間與作者的 `Hold`、淡出、Object_PvP 的開始畫面；Design Invariants BL-1～BL-6 與 Replacement Criteria（`v8-arch-gyo2-boot-logo`，最終文字在合併前核准定稿）。
- [model.zh-Hant.md](model.zh-Hant.md)：模型 Module（`engine/modules/model`）——模型的 CPU 資料（節點、材質、蒙皮網格、片段）、骨骼動畫第 1 層的純函式（`SampleClip`、`Blend`、`ComputeModelSpace`、相對 rest 的 `Retarget`）、`model`／`fbx` 的 Data Contract 與 `FbxLoader`（ufbx v0.23.1 只在 `src/adapters/ufbx/`）；不依賴 render／GPU／SDL，Match 也能用；Design Invariants MD-1～MD-6 與 RC-MD1～RC-MD4（`v8-arch-gyo2-model`，最終文字在合併前核准定稿）。
- [json.zh-Hant.md](json.zh-Hant.md)：JSON Module（`engine/modules/json`）的 Design Invariants J-1～J-9 與 Replacement Criteria（最終文字在 `v8-arch-gyo2-json-module` 合併前的合併前核准定稿）。
- [text.zh-Hant.md](text.zh-Hant.md)：text Module（`engine/modules/text`）——字型的資料契約 `"font"`、FreeType／HarfBuzz／libunibreak 三個 adapter、Design Invariants TX-1～TX-10 與 Replacement Criteria、使用的一方要照做的四件（CCR-14～16）、授權告示的義務（`v8-arch-gyo2-sdl-t`，最終文字在合併前核准定稿）。
- [default-fonts.zh-Hant.md](default-fonts.zh-Hant.md)：Engine 的預設字型（`engine/modules/default_fonts`、`world_default_fonts`，12-17）——BIZ UDPGothic＋Noto Sans CJK TC 嵌進程式、`world_ui` 的 `UiText` 與 `world_imgui` 的預設 fallback、作者怎麼換、來源與授權
- [logging.zh-Hant.md](logging.zh-Hant.md)：日誌（`engine/modules/logging`、`engine/modules/world_logging`）——入口 ①②③④⑥、E0 的致命路徑、JSON lines 資料契約、Design Invariants LG-1～LG-11（LG-9 退役）與 Replacement Criteria。trace 是另一個 Module（下一列）。
- [trace.zh-Hant.md](trace.zh-Hant.md)：trace（Base 的門面 `Trace.hpp`、`engine/modules/trace`）——每執行緒的段堆疊、父子、計時、路徑，經日誌寫出；Kernel 與編排層發的段；Design Invariants TR-1～TR-7 與 Replacement Criteria（最終文字在 `v8-arch-gyo2-trace` 的合併前核准定稿）。
- [animation.zh-Hant.md](animation.zh-Hant.md)：動畫的選擇與組合（`engine/modules/animation`、`animation_model`）——Profile 與規則片段（`gyo.animation_profile`、`gyo.animation_rules` v1）、`Compile`（序號、正規順序、平手與壓制循環的拒絕）、`Resolve`（每層選規則、壓制、淡入淡出、`PlaybackPlan`，不配置）；Design Invariants AN-1～AN-5（`v8-arch-gyo2-animation-profile`，M2a 起逐批補，草稿，最終文字在合併前核准定稿）。
- [picking.zh-Hant.md](picking.zh-Hant.md)：指標交互 Module（`engine/modules/picking`）——指標與輸入、backend 的命中、16 個指標事件（繼承 `PointerEventHead`：target 與 `ChildOf` 祖先 `path`；Trigger 送 struct 本身、Message 是一個 `PickingMessage`）、`StepPicking`（純函式：合併排序、擋住、hover、進出、按、click 與連擊、門檻、拖、放下、取消、只取消拖、離開、抓住）與查詢；World 端 `world_picking`（輸入的對應、指標位置、四個公開 Set、兩路送出、`PickingInteraction`、開關 `PickingSwitch` 與停用、重新開啟的收尾、設定資料檔 `gyo.picking_settings`、指標射線 `PointerRays`、backend 的掛載 `BackendMount`）；backend `sprite_picking`（2D sprite）與 `physics_picking`（3D collider）；Design Invariants PK-1～PK-14（`v8-arch-gyo2-picking-p1`、`-p2`、`-p5-p6`，草稿，最終文字在合併前核准定稿）。
- [timeline.zh-Hant.md](timeline.zh-Hant.md)：時間軸 Module（`engine/modules/timeline`）——曲線軌、片段軌與標記的純資料、`Validate`、取樣與播放頭（`Advance`、`Seek`、`Skip`）、Data Contract `gyo.timeline` v1 與 loader；World 端 `world_timeline`（播放器、綁定、種類的登記口與 6 個內建種類、標記／結束／片段的 Message）與膠水 `timeline_model`（片段軌跟著 model 的節點）；key 搜尋與事件越過和 model 共用 `engine/math/scalar/Keyframes.hpp`；Design Invariants TL-1～TL-5（`v8-arch-gyo2-cutscene`，草稿，最終文字在合併前核准定稿）。
- [world-inspection.zh-Hant.md](world-inspection.zh-Hant.md)：維修通道（`engine/modules/world_inspection`）——作者選用，只讀 Kernel 的公開讀取面，把登記表與 World 的計數一筆一件事寫成日誌紀錄；Data Contract（`contract` 1）、Design Invariants WI-1～WI-6 與 Replacement Criteria（草稿，最終文字在 `v8-arch-gyo2-maintenance-channel-module` 的合併前核准定稿）。
- [shell.zh-Hant.md](shell.zh-Hant.md)：命令層（`engine/modules/shell`）——作者選用、`library_only`；每個操作登記一次（名字＋參數描述＋處理函式），同一份參數描述推出呼叫時的檢查、JSON Schema 與 CLI 轉換；錯誤兩層（`ShellFailure` 與處理函式自己的錯誤原樣）；Design Invariants SH-1～SH-6（定稿案，等 `v8-arch-gyo2-shell` 的合併前核准）。
- [asset.zh-Hant.md](asset.zh-Hant.md)：資產（`engine/modules/asset`、`engine/modules/world_asset`）——id、catalog 的 Data Contract（格式、Version、Validation Rule (A)(B)）、World 外的 `AssetStore`（照 Bevy 的演算法）、每個 World 的 `AssetRequests` 與 `AssetView`、狀態與就緒查詢、錯誤與件數、雜湊函式；Design Invariants AS-1～AS-13 與 Replacement Criteria（`v8-arch-gyo2-asset`，取代 `target/assets.zh-Hant.md`；最終文字使用者 2026-11-23 合併前核准）。
- [state-machine.zh-Hant.md](state-machine.zh-Hant.md)：狀態機 Module（`engine/modules/state_machine`）——名字表、封閉的型別、要求、套用的 System、子狀態、條件的 Design Invariants 與寫法。
- [entity-ids.zh-Hant.md](entity-ids.zh-Hant.md)：預設的實體配發器 `entity_ids`（`RangeAllotter`）的 Design Invariants EI-1～EI-3 與 Replacement Criteria（`v8-arch-gyo2-world-gen`，使用者 2026-11-22 合併前核准）。
- [transform.zh-Hant.md](transform.zh-Hant.md)：姿態 `transform`（`Transform`、`GlobalTransform`、沿 Kernel 的父子傳播）的用法、Design Invariants TF-1～TF-5 與 Replacement Criteria（`v8-arch-gyo2-sdl-transform-camera`，SDL 線子批 X1；X2 加父子傳播 `v8-arch-gyo2-sdl-transform-hierarchy`；最終文字在合併前核准）。
- [camera.zh-Hant.md](camera.zh-Hant.md)：相機 `camera`（元件、投影、2D／3D、推導值、目標大小的副本、座標換算）的用法、Design Invariants CM-1～CM-5 與 Replacement Criteria（同上）。
- [voxel-map.zh-Hant.md](voxel-map.zh-Hant.md)：分塊地圖 Module `voxel_map`（`gyo.voxel_map`／`gyo.voxel_region` v1，wire 同 master；region 兩步驗證、展開、兩個 loader）的契約、VM-1～VM-7 與 RC（`v8-arch-gyo2-big-map-s1`）。
- [navigation.zh-Hant.md](navigation.zh-Hant.md)：尋路：Module `navigation`（`gyo.nav_mesh`／`gyo.nav_tile` v1、最近可走點、找路）、`voxel_map_editor` 的 `bake-nav`／`verify-nav`、Recast Plugin 的契約、NV-1～NV-5 與 RC（`v8-arch-gyo2-navigation`）。
- [big-map-declaration.zh-Hant.md](big-map-declaration.zh-Hant.md)：大地圖線的事前宣告（分層重劃、別家對照、地圖來源、量測、loading、分段）與 S1、S2 小宣告（`v8-arch-gyo2-big-map`）。
- [overhead-ui-declaration.zh-Hant.md](overhead-ui-declaration.zh-Hant.md)：Object_PvP 頭頂 UI（名字與血條）的事前宣告（螢幕空間 vs billboard、`Overhead` 標記、照 Overwatch 的顯示方針與隱藏條件、測試與分批；敵方玩家不顯示、怪物顯示；`v8-arch-gyo2-overhead-ui`，修訂 3：玩家與隊友只顯示名字、靶子當驗證對象、`JudgeShots` 只記打到的實體；已核准，第 1～4 步實作中，和宣告不同處在第 11 節）。
- [overhead-ui-followup-declaration.zh-Hant.md](overhead-ui-followup-declaration.zh-Hant.md)：#372 的後續（11-30 試玩的兩件）：頭頂名字在遠處太顯眼（修訂 1：使用者選 A＋D，準心對到才顯示、隨距離縮小）、擊殺時準心變紅（Client 從已複製的權威資料推，不改協議；爆頭改黃）；`v8-arch-gyo2-overhead-ui-followup`，已核准並實作；和宣告不同處在第 10、12 節，改判定在第 11 節。
- [save-version.zh-Hant.md](save-version.zh-Hant.md)：存檔版本 `save_version`（純程式庫、預設不帶）的 Design Invariants SV-1～SV-3 與 Replacement Criteria（`v8-arch-gyo2-restore-impl`，使用者 2026-11-22 合併前核准）。
- [sdl.zh-Hant.md](sdl.zh-Hant.md)：SDL 的 Plugin（`plugins/sdl*`）——列與依賴、目錄的形、只建被選的 Plugin（`GYO_PLUGINS`）、SDL 3.4.0 的取得與補丁、Design Invariants SDL-1、SDL-2（子批 P `v8-arch-gyo2-sdl-p` 開頁；W、A、R2a 各自補）。
- [ink.zh-Hant.md](ink.zh-Hant.md)：ink 的 Plugin（`plugins/ink`，`library_only`）——inkcpp d38608d 的取得、台本的工具端（inklecate 1.1.1）、對話的介面（台詞、選項、指令、種子、存讀與遷移）、錯誤、存檔的位元組、inkcpp 的缺陷 D1～D3、Design Invariants INK-1～INK-6 與 Replacement Criteria（`v8-arch-gyo2-ink-spike`，最終文字在合併前核准）。
- [system-contract-page.zh-Hant.md](system-contract-page.zh-Hant.md)：System 契約的說明頁——怎麼寫一個 System、錯誤怎麼回報、要注意的地方、生成的元件與寫者。寫的是 `claude/gyo2-mechanism` 上能跑的程式。
- [diagrams/mechanism-runtime.svg](diagrams/mechanism-runtime.svg)：圖一，一個 Product 的機制全貌（11 月 11 日的圖，只換名字）。
- [diagrams/control-plane-revised.svg](diagrams/control-plane-revised.svg)：圖二，基礎的 System 契約（11 月 11 日的圖，換名字並調整）。
- [diagrams/engine-module-map.ja.svg](diagrams/engine-module-map.ja.svg)：圖三，Engine 全體構成圖（日語，2026-12-18）——Product、Plugin、Engine Module（按領域分欄，按「純程式庫／World 端／描畫 World 端」分列，標出兩個接縫）、編排層、ECS、Core；右側是 Module 審核的觀點 A～D 與 R1～R5。由 `config/modules.csv`、`config/plugins.csv` 生成。

## 用詞與命名

- [rebuild-vocabulary.zh-Hant.md](rebuild-vocabulary.zh-Hant.md)：同詞異義表（v2 與使用者的回覆；v3 待寫）。
- [rebuild-naming.zh-Hant.md](rebuild-naming.zh-Hant.md)：命名（N17～N24；採 11 月 11 日命名規範的第 1 到 4 條）。

## 設計與判斷

- [rebuild-concept.zh-Hant.md](rebuild-concept.zh-Hant.md)：概念層的重構稿。
- [rebuild-judgment-rules.zh-Hant.md](rebuild-judgment-rules.zh-Hant.md)：舊設計去留的判斷機制。
- [rebuild-entity-order.zh-Hant.md](rebuild-entity-order.zh-Hant.md)：Entity 的順序。
- [rebuild-diagram-review.zh-Hant.md](rebuild-diagram-review.zh-Hant.md)：11 月 11 日三張圖的重新評審（用詞、思路、資料的流向）。
- [rebuild-1111-decisions-status.zh-Hant.md](rebuild-1111-decisions-status.zh-Hant.md)：11 月 11 日那批機制的決定在 gyo2 上的現況。
- [rebuild-time-design.zh-Hant.md](rebuild-time-design.zh-Hant.md)：時間、固定步、runner、跨時鐘事件的設計 v2（修訂 4）。主要的決定已定（第 0 節，使用者 2026-11-14）；第 2 節以後的選項表是決定之前寫的，留作紀錄。
- [kernel-nested-schedule-declaration.zh-Hant.md](kernel-nested-schedule-declaration.zh-Hant.md)：事前宣告（K0）：獨占 World 的 System 可以跑一張 schedule。使用者 2026-11-16 核准，#239 已實作。
- [time-types-declaration.zh-Hant.md](time-types-declaration.zh-Hant.md)：事前宣告（T1）：累加器與時間的型別。修訂 2 草稿，**由 time-events 宣告取代**（`v8-arch-gyo2-t1-closed-by-time-events`），留作紀錄。
- [nested-queue-spike-synthesis.zh-Hant.md](nested-queue-spike-synthesis.zh-Hant.md)：巢狀時延後的變更怎麼放——三個探索（兩個試做、一個掃描）的統合。草稿，待對抗檢查與使用者判。
- [stamp-order-spike-synthesis.zh-Hant.md](stamp-order-spike-synthesis.zh-Hant.md)：外層刪除、裡面用同一個編號生成——「用 stamp 分先後」三個探索的統合。草稿，待對抗檢查與使用者判。
- [module-audit-standard.zh-Hant.md](module-audit-standard.zh-Hant.md)：Module 級的機制與設計審核的標準與規範（成熟引擎的五個做法 R1～R5；四類問題：膠水、硬編碼、魔術數、Engine 裡的遊戲功能 case；步驟、發現的格式、嚴重度；使用者 2026-12-18 定案，審核在搬 master 後開始）。
- [module-audit-pilot.zh-Hant.md](module-audit-pilot.zh-Hant.md)：Module 審核的試審第一版（world_time、ui＋world_ui、net；2026-12-18）——總表、要使用者決定的 U1～U7、可以排修的、跨 Module 的共同模式、標準的校正建議 S1～S13。

## 計畫與批次的紀錄

- [gyo2-to-master-declaration.zh-Hant.md](gyo2-to-master-declaration.zh-Hant.md)：`v8-arch-gyo2-to-master` 的事前宣告（gyo2 搬到 master 的準備：兩邊的差距、搬法 M1～M4（建議 M2）、CI 與分支設定、搬遷前健檢 5735 條的範圍與成本、純程式碼審查的 A／B／C 處理表、修正批次與研究卡；交使用者核准，搬遷等其他卡收完後才做）。
- [mouse-sensitivity-declaration.zh-Hant.md](mouse-sensitivity-declaration.zh-Hant.md)：`v8-arch-gyo2-mouse-sensitivity` 的事前宣告（object_fps_pvp 設定頁加滑鼠靈敏度：倍率×基準常數、設定檔加可省略的 `mouseSensitivity` 不升版本、滑桿範圍只放 UI；上段，使用者 2026-12-16 動工前核准「照建議，都核准」）。
- [mouse-sensitivity-merge-approval.zh-Hant.md](mouse-sensitivity-merge-approval.zh-Hant.md)：`v8-arch-gyo2-mouse-sensitivity` 的合併前核准頁（和宣告的出入、審查提出但建議不改的四項、待開卡）。
- [boot-logo-declaration.zh-Hant.md](boot-logo-declaration.zh-Hant.md)：`v8-arch-gyo2-boot-logo` 的事前宣告（修訂 1，使用者 2026-11-28 動工前核准「照建議，核准」；Q1 條件式預設帶、Q4 取代 PvP 的開始畫面、Q5 PvP 先開窗在 Logo 期間讀資料）。
- [transform-camera-declaration.zh-Hant.md](transform-camera-declaration.zh-Hant.md)：`v8-arch-gyo2-sdl-transform-camera`（SDL 線子批 X1：`transform`＋`camera`）的事前宣告（修訂 1，使用者 2026-11-23 動工前核准「照建議，第 1 題選乙，同意副本」）。
- [transform-hierarchy.zh-Hant.md](transform-hierarchy.zh-Hant.md)：`v8-arch-gyo2-sdl-transform-hierarchy`（SDL 線子批 X2：`transform` 的父子傳播）的一頁短說明（設計取捨、和 Bevy／Unity 的對照、後果、量測的判斷）。
- [state-machine-declaration.zh-Hant.md](state-machine-declaration.zh-Hant.md)：`v8-arch-gyo2-state-machine` 的事前宣告（修訂 8，2026-11-22 核准）。
- [global-audit.zh-Hant.md](global-audit.zh-Hant.md)：全局計畫審計（2026-11-14）——這條線的起點。
- [rebuild-declaration.zh-Hant.md](rebuild-declaration.zh-Hant.md)：`v8-arch-rebuild` 的事前宣告（階段 R0～R6）。
- [rebuild-r0-carry-list.zh-Hant.md](rebuild-r0-carry-list.zh-Hant.md)：R0 帶過去清單（已核准）。
- [rebuild-r0b-report.zh-Hant.md](rebuild-r0b-report.zh-Hant.md)：R0b 的報告（刪除舊實現；第 3 節是 R0b-3 的判定變更）。
- [json-module-declaration.zh-Hant.md](json-module-declaration.zh-Hant.md)：`v8-arch-gyo2-json-module` 的事前宣告（JSON Module；修訂 1，使用者 2026-11-20 動工前核准）。
- [json-module-merge-approval.zh-Hant.md](json-module-merge-approval.zh-Hant.md)：`v8-arch-gyo2-json-module` 的合併前核准頁（判定的結果、判定 3 的更正、突變的數目、和宣告不同的地方）。
- [text-declaration.zh-Hant.md](text-declaration.zh-Hant.md)：`v8-arch-gyo2-sdl-t` 的事前宣告（SDL 線子批 T：text Module；修訂 1，使用者 2026-11-23 動工前核准「照建議，1 選丁，2 同意下載，3 門檻照建議」）。
- [text-merge-approval.zh-Hant.md](text-merge-approval.zh-Hant.md)：`v8-arch-gyo2-sdl-t` 的合併前核准頁。
- [logging-declaration.zh-Hant.md](logging-declaration.zh-Hant.md)：`v8-arch-gyo2-logging` 的事前宣告（第 6 組：日誌機制；修訂 1，使用者 2026-11-20 動工前核准「照建議，全部核准」；修訂 2 記日誌後退出、不去重；修訂 3 異常分級之後的改寫、日誌和 trace 分成兩個 Module）。
- [logging-merge-approval.zh-Hant.md](logging-merge-approval.zh-Hant.md)：`v8-arch-gyo2-logging` 的合併前核准頁。
- [shell-merge-approval.zh-Hant.md](shell-merge-approval.zh-Hant.md)：`v8-arch-gyo2-shell` 的合併前核准頁（DI 定稿、和宣告的出入、審查提出但建議不改的三項、待開卡清單、R8 的 `jsonschema` 對照）。
- [trace-declaration.zh-Hant.md](trace-declaration.zh-Hant.md)：`v8-arch-gyo2-trace` 的事前宣告（修訂 1，使用者 2026-11-21 動工前核准「照建議，全部核准」）。
- [cutscene-merge-approval.zh-Hant.md](cutscene-merge-approval.zh-Hant.md)：`v8-arch-gyo2-cutscene` Engine 五批的合併前核准頁（和宣告的偏差、DI 的最終文字、設計審查與驗證；等使用者核准）。
- [cutscene-product-deploy-shot-declaration.zh-Hant.md](cutscene-product-deploy-shot-declaration.zh-Hant.md)：`v8-arch-gyo2-cutscene` 產品批 `product-deploy-shot`（安全屋出發的過場）的小宣告——S1 合併後的接線點、出發規則（U5 B：「生存」各顧各的，`departure` 規則種類）；U1～U8 已定，2026-12-05 動工前核准。修訂 3（2026-12-06，待核准）：第 8 節「過場與 loading 原則」——推翻 J4、拿掉過場長度與出發 tick、Client 回報「好了」、R1 B 的紀錄只留 `gate`；A（#443 做的）與 B（另開批）；待決 V1～V4。
- [cutscene-declaration.zh-Hant.md](cutscene-declaration.zh-Hant.md)：`v8-arch-gyo2-cutscene` 的事前宣告（修訂 2，九題已定；使用者 2026-12-02 動工前核准「#415 #416 #417 #418 #419 #420 核准」）。
- [world-inspection-declaration.zh-Hant.md](world-inspection-declaration.zh-Hant.md)：`v8-arch-gyo2-maintenance-channel-module` 的事前宣告（修訂 1，使用者 2026-12-01 動工前核准「#407 核准」）。
- [trace-merge-approval.zh-Hant.md](trace-merge-approval.zh-Hant.md)：`v8-arch-gyo2-trace` 的合併前核准頁。
- [os-wait-declaration.zh-Hant.md](os-wait-declaration.zh-Hant.md)：`v8-arch-gyo2-os-wait` 的事前宣告（core/time 的等待改呼叫 core/os 的 `WakeSignal`；W3 的分析；修訂 3，使用者 2026-11-21 動工前核准「照建議，全部核准，開始」）。
- [os-wait-merge-approval.zh-Hant.md](os-wait-merge-approval.zh-Hant.md)：`v8-arch-gyo2-os-wait` 的合併前核准頁。
- [os-wake-test-backoff-declaration.zh-Hant.md](os-wake-test-backoff-declaration.zh-Hant.md)：`v8-arch-gyo2-os-wake-test-backoff` 的事前宣告（WakeSignalTests「loses no signal」的退避：原案自旋 65536 次後才 yield；修訂 4 撤回：問題只在本機 Intel Mac 滿載時出現，CI 與 Linux 沒有；只拿掉 #289 的 Note）。
- [os-src-platform-declaration.zh-Hant.md](os-src-platform-declaration.zh-Hant.md)：`v8-arch-gyo2-os-src-platform` 的事前宣告（core/os 的平台程式集中到 `src/sys/`，macOS 與 Linux 不同的步驟走抽象類別 `Detail::Platform`；修訂 3）。
- [hook-flush-declaration.zh-Hant.md](hook-flush-declaration.zh-Hant.md)：`v8-arch-gyo2-hook-flush` 的事前宣告（hook 的紀錄在 schedule 跑完時套用；修訂 3，使用者 2026-11-15 核准）。
- [spawn-reject-declaration.zh-Hant.md](spawn-reject-declaration.zh-Hant.md)：`v8-arch-gyo2-spawn-reject` 的事前宣告（同步點丟掉不能生成的那一筆；修訂 2，使用者 2026-11-15 核准）。
- [kernel-app-boundary-declaration.zh-Hant.md](kernel-app-boundary-declaration.zh-Hant.md)：`v8-arch-gyo2-kernel-app-boundary` 的事前宣告（統合）：Kernel 只做 ECS、另立編排層、每層的職責清單、跨份的關聯表、確認清單 13 件；修訂 38，使用者 2026-11-17 核准（c1be70eb）。推導與四家對照在[設計稿](kernel-app-boundary-draft.zh-Hant.md)。
- [authority-module-declaration.zh-Hant.md](authority-module-declaration.zh-Hant.md)：`v8-arch-gyo2-authority-module` 的事前宣告（權威 Module：策略 interface、伺服器權威策略、代為登記、digest；不數寫者；邊界統合的子份）；修訂 4 與之後的改動，使用者 2026-11-17 核准（7f9bbb85）。
- [rollback-module-declaration.zh-Hant.md](rollback-module-declaration.zh-Hant.md)：`v8-arch-gyo2-rollback-module` 的事前宣告（回滾 Module：`RollbackStrategy` interface、第一版官方實作、P2P 佔位、要 Kernel 給的原語；邊界統合的子份，修訂 4 使用者 2026-11-17 核准（7dfd7167）；修訂 5、6 照第四輪檢查與窄複查改，使用者 2026-11-17 核准（9418fcf1））。
- [event-cursor-declaration.zh-Hant.md](event-cursor-declaration.zh-Hant.md)：`v8-arch-gyo2-event-cursor` 的事前宣告（事件：保留式改名 `Message` 與游標修剪，推送式 `Event`＋`Observer`；邊界統合的子份）；修訂 4 與修訂 5、6，使用者 2026-11-17 核准（758f651f）。
- [event-cursor-reeval-declaration.zh-Hant.md](event-cursor-reeval-declaration.zh-Hant.md)：`v8-arch-gyo2-event-cursor-reeval` 的事前宣告（被條件長期擋住或不常跑的 `Message` 讀者：查證後判為作者的問題，Kernel 不改，說明頁寫寫法、Kernel 加 RC 24）；修訂 3，使用者 2026-11-22 核准。
- [kernel-res-changed-declaration.zh-Hant.md](kernel-res-changed-declaration.zh-Hant.md)：`v8-arch-gyo2-kernel-res-changed` 的事前宣告（`Res`／`ResMut` 的 `Changed()`：比掛載的上次跑、寫入就算；同值不寫的規則登記 CCR-8）。使用者 2026-11-23 核准（3.1 選 (a)）。
- [kernel-summary-messages-declaration.zh-Hant.md](kernel-summary-messages-declaration.zh-Hant.md)：`v8-arch-gyo2-kernel-summary-messages` 的事前宣告（World 摘要與訊息：序號與游標是歷史的計數，回滾重跑或外部事件會讓同樣的狀態得到不同摘要）。使用者 2026-11-23 選 (b)。
- [kernel-relationship-declaration.zh-Hant.md](kernel-relationship-declaration.zh-Hant.md)：`v8-arch-gyo2-kernel-relationship`（子批 KR）的事前宣告（照 Bevy 把父子關係放進 Kernel：`ChildOf`／`Children`、兩邊一致的維護在套用步驟、連帶刪除、回滾與讀檔裡的父子）。使用者 2026-11-23 動工前核准（Q1～Q4 照建議）。
- [kernel-relationship-merge-approval.zh-Hant.md](kernel-relationship-merge-approval.zh-Hant.md)：KR 的合併前核准頁（R-1 同值再插入算不算拆開、條文的最終文字、和宣告的偏差、判定的變更、審查）。
- [kernel-relationship-general-declaration.zh-Hant.md](kernel-relationship-general-declaration.zh-Hant.md)：`v8-arch-gyo2-kernel-relationship-general` 的事前宣告（Kernel 的通用 Relationship：作者宣告自己的關係、目標被刪時拿掉或一起刪、一對一、`ChildOf` 變成關係表的一列；背包 `ItemIn` 是第一個使用者）。修訂 4（修訂 3 經使用者 2026-11-29 動工前核准；修訂 4 補實作結果）。實作完成，等合併前核准。
- [restore-entry-declaration.zh-Hant.md](restore-entry-declaration.zh-Hant.md)：`v8-arch-gyo2-restore-entry` 的事前宣告（讀檔一律在新的 World、編號兩種寫法、hook 照常觸發；讀檔放編排層的生成世界）；修訂 11，使用者 2026-11-17 核准（ec31e863）。
- [threads-io-review-declaration.zh-Hant.md](threads-io-review-declaration.zh-Hant.md)：`v8-arch-gyo2-threads-io-review` 的重審報告兼事前宣告（threads 加 `WorkerPool`、`RoleThread` 不改名；io 拿掉沒有使用者的部分與 `Vfs`、補 `TooLarge` 與多執行緒讀的契約）；修訂 1，使用者 2026-11-22 動工前核准（74d38577）。
- [orchestration-skeleton-declaration.zh-Hant.md](orchestration-skeleton-declaration.zh-Hant.md)：`v8-arch-gyo2-orchestration-skeleton` 的事前宣告（編排層的骨架：登記單位、`Product`、遊戲初始化與每幀清單、runner、準備、替換與帶過去、動態插入的警告、Module／Plugin 登記檔、Kernel 拿掉開局與登記單位、scenario test 第一段）；修訂 7，使用者 2026-11-18 動工前核准。
- [orchestration-skeleton-merge-approval.zh-Hant.md](orchestration-skeleton-merge-approval.zh-Hant.md)：同一批的合併前核准資料（判定的結果、照 G-7 改寫的第 7.1、7.2 節、第 10 節的最終文字、和宣告不同的地方、要你判的一件）。
- [time-events-declaration.zh-Hant.md](time-events-declaration.zh-Hant.md)：`v8-arch-gyo2-time-events` 的事前宣告（第 3 批：時間 Module `engine/modules/world_time`、Kernel 拿掉時鐘、保留式 `Message` 與游標、推送式 `Event`＋`Observer`、編排層的預設骨架、scenario 第 2 段）；修訂 4，使用者 2026-11-19 動工前核准。
- [asset-declaration.zh-Hant.md](asset-declaration.zh-Hant.md)：`v8-arch-gyo2-asset` 的事前宣告（asset Module：作者只用 catalog 的 id、資產管理在 World 外、照 Bevy 的演算法、依賴由 Engine 推出）；修訂 3，使用者 2026-11-22 動工前核准（55a14825）；實作完成，使用者 2026-11-23 合併前核准；實作時的調整在第 30 節。
- [os-user-data-declaration.zh-Hant.md](os-user-data-declaration.zh-Hant.md)：`v8-arch-gyo2-os-user-data` 的事前宣告（core/os 加「這個使用者的資料目錄」：一個公開出口、三個平台注入 base；Q1 名字一層、Q2 新建的層 0700）；修訂 1，使用者 2026-11-22 動工前核准（「Q1 (b)、Q2 (a)，開始」）。
- [display-name-declaration.zh-Hant.md](display-name-declaration.zh-Hant.md)：Object_PvP 玩家顯示名稱的事前宣告（OS 層的 `Machine::HostName`、`settings.json` 的 `name` 覆寫、名字規則、登入→房間→Match→Client 的路、hash 的影響、隱私、A/B 與分批；`v8-arch-gyo2-display-name`，2026-11-28 核准、已實作，結果在第 13 節）。
- [world-gen-merge-approval.zh-Hant.md](world-gen-merge-approval.zh-Hant.md)：同一批的合併前核准資料（守衛搬家的 1～5、和宣告的偏差、Design Invariants 的最終文字、設計審查與 §14.4 檢證的結論）；使用者 2026-11-22 核准「照建議，全部核准」。
- [world-gen-declaration.zh-Hant.md](world-gen-declaration.zh-Hant.md)：`v8-arch-gyo2-world-gen` 的事前宣告（第 5 批：生成世界——每個 World 建好就從「生成中」開始、生成期間每幀照跑、作者用 run 條件 `WhileGenerating()`／`AfterGenerating()` 分開生成與遊戲邏輯、沒人 `Hold()` 就結束；預設的實體配發器 `entity_ids` Module、`RangeAllotter` 搬出 Kernel）；修訂 2，使用者 2026-11-22 動工前核准（「照建議，全部核准」）。
- [audio-review-declaration.zh-Hant.md](audio-review-declaration.zh-Hant.md)：`v8-arch-gyo2-audio-review` 的重審報告與事前宣告（第 6 批 audio 重審：`Submitter` 不綁執行緒、時間點的邊界；修訂 2，使用者 2026-11-22 動工前核准「照建議，全部核准」；之後 `world_audio` 撤掉（`v8-arch-gyo2-world-audio-withdrawn`），作者的寫法併進 [audio.zh-Hant.md](audio.zh-Hant.md) 第 5 節，clip 的來源與音效 loader 歸 audio 那一側的小批）。
- [audio-review-merge-approval.zh-Hant.md](audio-review-merge-approval.zh-Hant.md)：同一批的合併前核准頁（拿掉 `gyo_audio_board_readers` 的 1～5、和宣告的偏差、Design Invariants 的最終文字、判定的結果）。
- [audio-clip-loader-declaration.zh-Hant.md](audio-clip-loader-declaration.zh-Hant.md)：`v8-arch-gyo2-audio-clip-loader` 的事前宣告（audio 那一側的小批：clip 改成共用的不可變值、拿掉 `ClipBank` 與 clip 格、混音器的參照留在提交口這一側；音效 loader `WavLoader` 與 `sound`／`wav` 的 Data Contract；`GYO::Audio` 連 `GYO::Asset`；修訂 2，使用者 2026-11-23 動工前核准「照建議，全部核准」）。
- [kernel-mutation-prune-report.zh-Hant.md](kernel-mutation-prune-report.zh-Hant.md)：`v8-arch-gyo2-mutation-prune` 的盤點與退役表（Kernel 突變清單 777 個的分類、退役候選與緩的面、增長判準草案；使用者 2026-11-18 核定，777 → 714）。
- [kernel-mutation-subsumption-report.zh-Hant.md](kernel-mutation-subsumption-report.zh-Hant.md)：同一批第 3 步的 subsumption 檢查（714 個逐個跑全部 Kernel 測試、最小集合 469、退 51 個；使用者 2026-11-19 核准，714 → 663）。
- [scripts/base_mutations.json](scripts/base_mutations.json)：GYO2 線 Base 的突變清單（`bs-`，`IdIssuer`／`CurrentThreadSerial`；2026-11-19 從 Kernel 的清單搬來，`v8-arch-gyo2-move-bs-mutants`）。
- [ink-spike-declaration.zh-Hant.md](ink-spike-declaration.zh-Hant.md)：`v8-arch-gyo2-ink-spike` 的事前宣告（Ink＋inkcpp 的單機 spike；第 11 節使用者的決定、第 12 節實作時發現的事）。
- [arena-rules-split-declaration.zh-Hant.md](arena-rules-split-declaration.zh-Hant.md)：`v8-arch-gyo2-arena-rules-split` 的事前宣告（arena 檔只留地圖類並加選填的 `scene`；移動速度、跳高、重力進模式配置的 `movement` 表，墜落傷害進新的 `damage` 表，身體尺寸進角色資料；arena `sets` 的去留；核心 PvP 用權威 digest 的 A/B 證明不變）。
- [weapon-model-apply-declaration.zh-Hant.md](weapon-model-apply-declaration.zh-Hant.md)：`v8-arch-gyo2-weapon-model-apply` 的事前宣告（使用者重新匯出的模型套進 `assets/object_fps_pvp`：手臂、槍、片段分檔，第一人稱取樣片段檔一次、照骨名複製給槍與手臂；`Player_V20` 改用 V08 色塊貼圖；Patchwood AK 的手臂縮放對不上；貼圖改用 FBX 的依路徑引用；核心 PvP 用權威 digest 的 A/B 證明不變）。
- [inventory-integration-declaration.zh-Hant.md](inventory-integration-declaration.zh-Hant.md)：`v8-arch-gyo2-inventory-integration` 的統合宣告（物品、裝備與武器規則表的共用形狀 S1～S10 由誰定、I1、存檔批、撿起、換槍、商人、模式配置各依賴什麼與先後；改共用形狀只在這一份）。
- [inventory-i1-declaration.zh-Hant.md](inventory-i1-declaration.zh-Hant.md)：`v8-arch-gyo2-inventory-i1` 的事前宣告（第 1 步＝原 W1 武器規則表 `weapons/weapons.json`；物品定義表、物品實體、裝備欄 `ItemIn`、`ActiveItem`、進場的「身上」的 Match 端入口；核心 PvP 的射釘槍變成實體，結果逐位元相同；原檔名 `weapon-data-declaration`）。
- [net-relationship-declaration.zh-Hant.md](net-relationship-declaration.zh-Hant.md)：`v8-arch-gyo2-net-relationship` 的事前宣告（關係的網路同步：收到的來源一律插入、改值走結構、目標側不複製；作者選的關係讓來源的可見性跟著目標；目標不在那個 Client 時不送來源；一則結構更新＝一次 commit（伺服器淨結果＋替換）；K3 等目標；協議雜湊收關係的宣告）。修訂 9（動工前已核准，Q-E 選 A；替換的範圍定 A），實作完成、等合併前核准（第 15 節實作紀錄）。
- [save-loadout-declaration.zh-Hant.md](save-loadout-declaration.zh-Hant.md)：`v8-arch-gyo2-save-loadout` 的事前宣告（存檔批：Client 存檔分「身上」「倉庫」、單機讀寫、聯機上繳等 Match 回覆才刪、結算回傳；net 補遊戲登記的 Client → Match 可靠訊息；撤掉 Gateway D7 的存檔服務）
- [disconnect-keep-seat-declaration.zh-Hant.md](disconnect-keep-seat-declaration.zh-Hant.md)：`v8-arch-gyo2-disconnect-keep-seat` 的事前宣告（斷線保留座位：連線結束不刪角色、同一 userId 在模式規則表 `seat` 的保留時間內重連接回原本的角色、逾時才算中途退出；Engine 不加機制；Client 自動重連與當掉重開的入口；存檔批 #404 與統合宣告的牽動）。修訂 3：Q1～Q7 與主動退出都已定（`-keep-seat-q1-q3-q6`、`-keep-seat-voluntary-leave`、`-voluntary-leave-fix`、`-keep-seat-q2-q4-q5-q7`）；Q7 併進存檔批 #404，照 #404 第 6.11 節另交核准。修訂 5：秒數與 net 連線設定放設定檔（`-keep-seat-seconds-in-config`、`-keep-seat-net-settings-and-tradeoff`）、敵對式檢查已處理。
- [map-is-map-declaration.zh-Hant.md](map-is-map-declaration.zh-Hant.md)：`v8-arch-gyo2-map-is-map` 的事前宣告（地圖就是地圖：scene 的物件一律照地圖放、System 不帶模式條件，#367 的玩法組機制刪除；一局的規則＝共通＋「單人／多人」端軸＋「生存／合作」隊伍軸，模式清單 `modes/` 拆成 `rules/`、`plays/`、`teams/`；單人只有生存、地圖不限；`MatchInfo` 的 `modeId` 改 `teamId`；訓練圖的「不存檔、無限重生」推薦由遠征的段帶「場地規則」；修訂 1）。
- [shell-declaration.zh-Hant.md](shell-declaration.zh-Hant.md)：`v8-arch-gyo2-shell` 的事前宣告（命令層 `shell`：Engine 的選用 Module，每個操作登記一次〔名字＋參數描述＋處理函式〕，參數描述推出檢查、JSON Schema、CLI 轉換；錯誤兩層；voxel_map_editor 與 audio_editor 的操作表；MCP 不做；修訂 1：動工前已核准〔Q1＝A〕，第 1～4 步的實作差異 R1～R8；修訂 2：兩個工具的操作表 R9～R15；修訂 3：兩種審查後的修正 R16～R22）。

## dev_log

- [2026_11_14_arch_global_audit.zh-Hant.md](../../../dev_logs/2026_11_14_arch_global_audit.zh-Hant.md)：全局計畫審計。
- [2026_11_14_gyo2_mechanism_skeleton.zh-Hant.md](../../../dev_logs/2026_11_14_gyo2_mechanism_skeleton.zh-Hant.md)：機制的骨架跑通。
- [2026_11_14_gyo2_r0b3_ci.zh-Hant.md](../../../dev_logs/2026_11_14_gyo2_r0b3_ci.zh-Hant.md)：R0b-3（守衛與 CI 政策的調整），PR #225 併入。
- [2026_11_14_gyo2_initial_value.zh-Hant.md](../../../dev_logs/2026_11_14_gyo2_initial_value.zh-Hant.md)：漏斗工具 `Registrar::InitialValue`。
- [2026_11_14_gyo2_strict_order.zh-Hant.md](../../../dev_logs/2026_11_14_gyo2_strict_order.zh-Hant.md)：歧義的嚴格模式 `Registrar::RequireExplicitOrder`。
- [2026_11_15_gyo2_funnel_check.zh-Hant.md](../../../dev_logs/2026_11_15_gyo2_funnel_check.zh-Hant.md)：漏斗工具的對抗檢查與區規則，PR #229 併入（標記為需要產品測試）。
- [2026_11_15_gyo2_hook_flush.zh-Hant.md](../../../dev_logs/2026_11_15_gyo2_hook_flush.zh-Hant.md)：hook 的紀錄在 schedule 跑完時套用（清空輪、兩層上限、指紋升版）。
- [2026_11_15_gyo2_spawn_reject.zh-Hant.md](../../../dev_logs/2026_11_15_gyo2_spawn_reject.zh-Hant.md)：同步點丟掉不能生成的那一筆（三條斷言改成丟掉、留明細與總數、LIM-7、指紋升版）。
- [2026_11_16_gyo2_nested_schedule.zh-Hant.md](../../../dev_logs/2026_11_16_gyo2_nested_schedule.zh-Hant.md)：K0，獨占 World 的 System 可以跑一張 schedule（巢狀執行、`ExclusiveWorld<…>` 的閉包與帶寫入的宣告、開局由 Kernel 跑、指紋升版）。
- [2026_11_18_gyo2_kernel_subtract_structure.zh-Hant.md](../../../dev_logs/2026_11_18_gyo2_kernel_subtract_structure.zh-Hant.md)：Kernel 減法・結構段（改名 `WorldExecutor`、兩步登記、唯讀登記表、`ExclusiveWorld` 全讀寫與當場改、`KernelSettings` 可寫、拿掉執行期攔截與歧義偵測、執行緒改成綁執行緒的 Resource、指紋升版；S10 停下待定）。
- [2026_11_18_gyo2_orchestration_skeleton.zh-Hant.md](../../../dev_logs/2026_11_18_gyo2_orchestration_skeleton.zh-Hant.md)：編排層的骨架（四步：編排層本體、Kernel 減法、登記檔、scenario 第一段；進行中）。
- [2026_11_19_gyo2_mutation_prune.zh-Hant.md](../../../dev_logs/2026_11_19_gyo2_mutation_prune.zh-Hant.md)：Kernel 突變清單的盤點與退役（第 2 步：直接退 41、合併進接手 22、改寫 3；第 3 步：subsumption 檢查後合併 51 個；777 → 663）。
- [2026_11_19_gyo2_summary_padding.zh-Hant.md](../../../dev_logs/2026_11_19_gyo2_summary_padding.zh-Hant.md)：World 摘要的 padding（Kernel 的 `RangeAllotter` 補 0 欄位與編譯期檢查；未完全解決，正式解法逐型別雜湊在第 4 批）。
- [2026_11_20_gyo2_time_events.zh-Hant.md](../../../dev_logs/2026_11_20_gyo2_time_events.zh-Hant.md)：第 3 批，時間 Module＋事件（`Message` 與游標、拿掉 Kernel 的時鐘、編排層的預設骨架、`engine/modules/world_time`、推送式 `Event`／`Observer`、scenario 第 2 段；等合併前核准）。
- [2026_11_16_gyo2_module_plugin_definition.zh-Hant.md](../../../dev_logs/2026_11_16_gyo2_module_plugin_definition.zh-Hant.md)：Module／Plugin 的定義改成「誰維護、介面是誰的」，AGENTS §6 與 v2 文件對齊。
- [2026_11_16_gyo2_test_debts.zh-Hant.md](../../../dev_logs/2026_11_16_gyo2_test_debts.zh-Hant.md)：Kernel 測試的三筆舊帳（四個對不上的突變、刪除實體時 OnRemove 的先後、還沒搬的 world-exec 突變）。
- [2026_11_20_gyo2_json_module.zh-Hant.md](../../../dev_logs/2026_11_20_gyo2_json_module.zh-Hant.md)：JSON Module（`v8-arch-gyo2-json-module`）。
- [2026_11_23_gyo2_sdl_t_text.zh-Hant.md](../../../dev_logs/2026_11_23_gyo2_sdl_t_text.zh-Hant.md)：SDL 線子批 T，text Module（`v8-arch-gyo2-sdl-t`）。
- [2026_11_20_gyo2_error_levels.zh-Hant.md](../../../dev_logs/2026_11_20_gyo2_error_levels.zh-Hant.md)：異常分級（Kernel 不再印錯誤、編排層不再記警告、P12、P15；級別與命名的條文草稿）。
- [2026_11_20_gyo2_logging.zh-Hant.md](../../../dev_logs/2026_11_20_gyo2_logging.zh-Hant.md)：日誌機制（`v8-arch-gyo2-logging`；trace 另一個 Module）。
- [2026_11_22_gyo2_exchange_guards.zh-Hant.md](../../../dev_logs/2026_11_22_gyo2_exchange_guards.zh-Hant.md)：第 5 批第 0 步，Kernel「拿掉的名字不回來」與權威 Module 的連結集（PR #268 併入）。
- [2026_11_22_gyo2_exchange.zh-Hant.md](../../../dev_logs/2026_11_22_gyo2_exchange.zh-Hant.md)：第 5 批，Product 一份的共用處、交換函式的登記、多個 World 的執行緒與 Extract 的契約（`v8-arch-gyo2-exchange`，PR #270）。
- [2026_11_21_gyo2_trace.zh-Hant.md](../../../dev_logs/2026_11_21_gyo2_trace.zh-Hant.md)：trace（`v8-arch-gyo2-trace`）。
- [2026_11_21_gyo2_stale_mutants.zh-Hant.md](../../../dev_logs/2026_11_21_gyo2_stale_mutants.zh-Hant.md)：os-subsystem 清單裡 6 個在基準上跑不起來的突變（改寫 6、敵對式檢查後新增 4；`v8-arch-gyo2-stale-mutants`）。
- [2026_11_21_gyo2_os_wait.zh-Hant.md](../../../dev_logs/2026_11_21_gyo2_os_wait.zh-Hant.md)：core/time 的等待改呼叫 core/os（`v8-arch-gyo2-os-wait`）。
- [2026_11_21_gyo2_os_src_platform.zh-Hant.md](../../../dev_logs/2026_11_21_gyo2_os_src_platform.zh-Hant.md)：core/os 的平台程式集中到 `src/sys/`（`v8-arch-gyo2-os-src-platform`）。
- [2026_11_22_gyo2_authority_rollback.zh-Hant.md](../../../dev_logs/2026_11_22_gyo2_authority_rollback.zh-Hant.md)：第 4 批，權威 Module＋回滾 Module（`v8-arch-gyo2-authority-rollback`；Kernel 的區、寫者數量、C 指紋、Z6、Z8、D-E15、D-E16 拿掉，判定 5 在 Linux 實機通過；第 8 步的審查與完整突變後，使用者 2026-11-22 核准）
- [2026_11_22_gyo2_namespace_root.zh-Hant.md](../../../dev_logs/2026_11_22_gyo2_namespace_root.zh-Hant.md)：namespace 的根統一成 `GYO::`，`naming_guard` 守 N17 的根（`v8-arch-gyo2-namespace-root`）。
- [2026_11_22_gyo2_stale_cleanup.zh-Hant.md](../../../dev_logs/2026_11_22_gyo2_stale_cleanup.zh-Hant.md)：三個 include 守衛補 `..`、刪 15 份 master 時代的突變清單、文件路徑補層名（`v8-arch-gyo2-stale-cleanup`）。
- [2026_11_22_gyo2_naming_cleanup.zh-Hant.md](../../../dev_logs/2026_11_22_gyo2_naming_cleanup.zh-Hant.md)：命名收尾（`v8-arch-gyo2-naming-cleanup`；`naming_guard` 搬到 `tests/common/naming/`、共用讀法與 `gyo_expect_links` 搬到 `tests/common/support/`、`engine/` 改短名、測試輔助 namespace 收斂成 `GYO::Test::<單位>`、`Detail` 對齊 N13）。
- [2026_11_22_gyo2_n13_short_names.zh-Hant.md](../../../dev_logs/2026_11_22_gyo2_n13_short_names.zh-Hant.md)：`engine/` 剩下的全名照 N13「引用別的單位」改成短名（`v8-arch-gyo2-n13-short-names`；IO 指自己的拿掉、Kernel 寫 `Engine::Base::`、`HashValue` 寫 `Kernel::Hasher`；巨集保留全限定）。
- [2026_11_22_gyo2_world_gen.zh-Hant.md](../../../dev_logs/2026_11_22_gyo2_world_gen.zh-Hant.md)：第 5 批 生成世界（生成中、`WorldGeneration`、`WhileGenerating()`／`AfterGenerating()`）與預設的實體配發器 `entity_ids`（`RangeAllotter` 搬出 Kernel）；使用者 2026-11-22 合併前核准，合併待使用者說。
- [2026_11_22_gyo2_au_z6_survivor.zh-Hant.md](../../../dev_logs/2026_11_22_gyo2_au_z6_survivor.zh-Hant.md)：權威 Module 的突變 `au-z6-skipped-counted` 存活的原因（61d6f72c 起突變指定的 AU-E8 一例因 Resource 輸入另有歷史而失去檢出力）與修正（突變改接既有的 `every mount skipped`；`v8-arch-gyo2-au-z6-survivor`）。
- [2026_11_22_gyo2_audio_review.zh-Hant.md](../../../dev_logs/2026_11_22_gyo2_audio_review.zh-Hant.md)：第 6 批 audio 重審。
- [2026_11_22_gyo2_event_cursor_reeval.zh-Hant.md](../../../dev_logs/2026_11_22_gyo2_event_cursor_reeval.zh-Hant.md)：事件游標的重評——帶條件或不常跑的讀者交給作者、System 契約說明頁第 15 節、Kernel RC 24、CCR-7（`v8-arch-gyo2-event-cursor-reeval`）。
- [2026_11_22_gyo2_asset.zh-Hant.md](../../../dev_logs/2026_11_22_gyo2_asset.zh-Hant.md)：asset Module（`asset` 函式庫＋`world_asset`；catalog 的 Data Contract、World 外的 `AssetStore`、`AssetView` 與套用點、突變 108 個全部 killed；`v8-arch-gyo2-asset`，使用者 2026-11-23 合併前核准）。
- [2026_11_22_gyo2_threads_io_review.zh-Hant.md](../../../dev_logs/2026_11_22_gyo2_threads_io_review.zh-Hant.md)：threads、io 重審（`v8-arch-gyo2-threads-io-review`；`WorkerPool`、io 縮減、`TooLarge`、io DI 5 刪除與 DI 6）。
- [2026_11_22_gyo2_os_user_data.zh-Hant.md](../../../dev_logs/2026_11_22_gyo2_os_user_data.zh-Hant.md)：core/os 加 `OS::Files::UserDataDirectory`（`v8-arch-gyo2-os-user-data`；三個平台經 `Detail::Platform::UserDataBase()` 注入 base、組合只寫一次；名字一層、新建的層 0700）。
- [2026_11_22_gyo2_state_machine.zh-Hant.md](../../../dev_logs/2026_11_22_gyo2_state_machine.zh-Hant.md)：狀態機 Module（第 5 批，宣告修訂 8）。
- [2026_11_22_gyo2_restore_impl.zh-Hant.md](../../../dev_logs/2026_11_22_gyo2_restore_impl.zh-Hant.md)：第 5 批 讀檔的實作（讀檔宣告修訂 12：沿用既有案例、補四個生成期間的讀檔案例、說明頁第 15 節）與存檔版本 `save_version`（純程式庫、預設不帶）。
- [2026_11_23_gyo2_kernel_res_changed.zh-Hant.md](../../../dev_logs/2026_11_23_gyo2_kernel_res_changed.zh-Hant.md)：Resource 的變更偵測——`Res`／`ResMut` 的 `Changed()`、Kernel DI-KS 28、System 契約說明頁第 18 節、CCR-8。
- [2026_11_23_gyo2_kernel_summary_messages.zh-Hant.md](../../../dev_logs/2026_11_23_gyo2_kernel_summary_messages.zh-Hant.md)：World 摘要版本 4——訊息只收留著的筆數與內容，不收寫入序號、紀錄的序號與游標表（使用者選 (b)；Kernel DI-KS 10、27，RC 25）。
- [2026_11_23_gyo2_compile_fail_judgement.zh-Hant.md](../../../dev_logs/2026_11_23_gyo2_compile_fail_judgement.zh-Hant.md)：負向編譯樣本的判法——「靜態斷言失敗＋標記在同一行」做成共用函式 `tests/common/support/ExpectStaticAssert.cmake`，Kernel、world_logging、world_asset 三處改用（asset 宣告第 15 節第 12 項）。
- [2026_11_23_gyo2_audio_clip_loader.zh-Hant.md](../../../dev_logs/2026_11_23_gyo2_audio_clip_loader.zh-Hant.md)：audio 那一側的小批（clip 改成共用的不可變值、拿掉 `ClipBank` 與 clip 格、參照表與回收環；`WavLoader` 與 `sound`／`wav` 的 Data Contract；`GYO::Audio` 連 `GYO::Asset`）。
- [2026_11_23_gyo2_os_test_timeout.zh-Hant.md](../../../dev_logs/2026_11_23_gyo2_os_test_timeout.zh-Hant.md)：os 測試在本機偶爾跑很久或逾時的原因（`v8-arch-gyo2-os-test-timeout`；加逐案計時的觀測；時間花在「loses no signal」案例自己的 signaller 每回合 yield、負載下讓出 CPU，不在 WakeSignal；改不改測試交使用者）。
- [2026_11_23_gyo2_sdl_transform_camera.zh-Hant.md](../../../dev_logs/2026_11_23_gyo2_sdl_transform_camera.zh-Hant.md)：SDL 線子批 X1，`transform`＋`camera` Module（`v8-arch-gyo2-sdl-transform-camera`；突變 45/45、合併前核准頁 [transform-camera-merge-approval.zh-Hant.md](transform-camera-merge-approval.zh-Hant.md)）。
- [2026_11_23_gyo2_sdl_transform_hierarchy.zh-Hant.md](../../../dev_logs/2026_11_23_gyo2_sdl_transform_hierarchy.zh-Hant.md)：SDL 線子批 X2，`transform` 的父子傳播（`v8-arch-gyo2-sdl-transform-hierarchy`）。
- [2026_11_23_gyo2_kernel_relationship.zh-Hant.md](../../../dev_logs/2026_11_23_gyo2_kernel_relationship.zh-Hant.md)：Kernel 的關係與父子（子批 KR）——`ChildOf`／`Children`、第 5b 步、連帶刪除（深度優先、先拆再刪）、`Restore` 的兩件、`RejectedRelationship`；Kernel DI-KS 29～33、RC 26、27；說明頁第 19 節。
- [2026_11_23_gyo2_build_games_dir.zh-Hant.md](../../../dev_logs/2026_11_23_gyo2_build_games_dir.zh-Hant.md)：建置層認 `games/`，建置與 CI 的 app 改叫 game（`projects.csv`→`games.csv`、`GYO_GAMES`、KIND game、打包清單 4、工具描述 2、身分標頭改巨集）；四個守衛的掃描根；複製整合的 mirror 修正；LIM-9。
- [2026_11_23_gyo2_os_wake_test_backoff.zh-Hant.md](../../../dev_logs/2026_11_23_gyo2_os_wake_test_backoff.zh-Hant.md)：「loses no signal」退避的調查與撤回（`v8-arch-gyo2-os-wake-test-backoff`；65536 次自旋在 6 次參考量測中讓本機 Mac 的拖延消失（改後都 ≤ 1.4 s），但閒置時檢出力可能變弱；問題在 CI 與 Linux 上沒有，使用者決定撤回，只拿掉 #289 在案例裡的 Note）。
- [2026_11_23_gyo2_mech_cleanup.zh-Hant.md](../../../dev_logs/2026_11_23_gyo2_mech_cleanup.zh-Hant.md)：累積的機械式清理（`v8-arch-gyo2-mech-cleanup`；master 路徑的突變 74 個退役（其中 `tt2-flush-no-wait` 改寫進 logging 清單）、確認前批已做掉的三件、兩份 dev_log 補已合併）。
- [2026_11_23_gyo2_kernel_diagnostics_exchange.zh-Hant.md](../../../dev_logs/2026_11_23_gyo2_kernel_diagnostics_exchange.zh-Hant.md)：Kernel 診斷紀錄接上交換函式「出」（`WorldLogging::ForwardKernelDiagnostics`；O-3、O-11、O-12、LG-1 對「誰取」改成一致，使用者同意修訂 1）。
- [2026_11_25_gyo2_big_map_s1_s2.zh-Hant.md](../../../dev_logs/2026_11_25_gyo2_big_map_s1_s2.zh-Hant.md)：大地圖線 S1 `voxel_map` Module 與 S2 可見性（`visibility` Module、`Queue3d` 依相機清單剔除）。
- [2026_11_23_gyo2_sdl_i_image.zh-Hant.md](../../../dev_logs/2026_11_23_gyo2_sdl_i_image.zh-Hant.md)：SDL 線子批 I（`v8-arch-gyo2-sdl-i`；image Module＋stb_image v2.34 adapter，下載經使用者同意；Object_Connect 的 11 張 PNG 在本機載過、和獨立解碼器的像素總和一致）。
- [2026_11_24_gyo2_model.zh-Hant.md](../../../dev_logs/2026_11_24_gyo2_model.zh-Hant.md)：model Module（`v8-arch-gyo2-model`；ufbx v0.23.1 adapter，下載經使用者同意；PvP 的 4 個 FBX 在本機載過：骨架 77／65／53、片段 43＋5、retarget 43/43）。
- [2026_11_27_gyo2_ink_spike.zh-Hant.md](../../../dev_logs/2026_11_27_gyo2_ink_spike.zh-Hant.md)：Ink spike 的 I1、I2（`v8-arch-gyo2-ink-spike`）。
- [2026_11_29_gyo2_kernel_relationship_general.zh-Hant.md](../../../dev_logs/2026_11_29_gyo2_kernel_relationship_general.zh-Hant.md)：Kernel 的通用 Relationship（`v8-arch-gyo2-kernel-relationship-general`）——作者用 `Registrar::Relationship<R>()` 宣告自己的關係、`Detach`／`Despawn`、一對一（`Displaced`）、關係表（`ChildOf` 第 0 列）；Kernel DI-KS 9、12、15、29～33 改寫、DI-KS 34、RC 30 新增；說明頁第 19.1 節；權威 A/B 逐位元組相同。
- [2026_12_02_gyo2_save_loadout.zh-Hant.md](../../../dev_logs/2026_12_02_gyo2_save_loadout.zh-Hant.md)：存檔批（`v8-arch-gyo2-save-loadout`，PR #404；併入 #406 斷線保留座位）——net 的 Client 訊息與協議版本 6、Client 存檔 `save.json`、聯機上繳與結算回傳、`ResumeMatch` 與主動離開、撤掉 Gateway D7；K1～K4 完成，K5 取消（座位保留到這一局結束，2026-12-04）。
- [2026_12_03_gyo2_cutscene.zh-Hant.md](../../../dev_logs/2026_12_03_gyo2_cutscene.zh-Hant.md)：過場的機制（`v8-arch-gyo2-cutscene`；`audio-offset`、`timeline-core` 起，各批完成時追記）。
- [2026_12_06_gyo2_d3d12_pipeline.zh-Hant.md](../../../dev_logs/2026_12_06_gyo2_d3d12_pipeline.zh-Hant.md)：Windows（Direct3D 12）的 PSO 建立失敗（`v8-arch-gyo2-d3d12-pipeline`）——DXIL 那條路補回 FS 被 DXC 刪掉的輸入（A5′-name）、point shadow fallback 改走 scratch＋copy（B1）、debugger capture 腳本（C1）。

## 沒有搬過來的

- 圖三 `networking-systems.svg` 沒有改過，留在 [`../../plans/kernel/diagrams/`](../../plans/kernel/diagrams/)；網路的圖等機制完成後再處理（`v8-arch-gyo2-network-diagram-after-mechanism`）。
- 規格（`spec.zh-Hant.md`）、mechanism、blueprint、networking、spike-report 等 11 月 11 日到 13 日的文件留在 `plans/kernel/`，本資料夾的文件引用它們時連到那裡。
- [recovered-from-stale-cards.zh-Hant.md](recovered-from-stale-cards.zh-Hant.md)：從前提已變的任務卡（狀態機、重新評估 Loading）回收的資源，以及哪些舊設計不要帶進來（2026-11-17）。
- [rebuild-batch-plan.zh-Hant.md](rebuild-batch-plan.zh-Hant.md)：GYO2 批次表（2026-11-17 重排，取代時間設計第 11 節的表）：設計段（2026-11-17 完成）、統合核准之後的實作段、不擋路的小事。
