# 合併前核准：過場的 Engine 五批（`v8-arch-gyo2-cutscene`）

更新：2026-12-03。**狀態：等使用者合併前核准。合併要使用者另外說「合併」。** 宣告：[cutscene-declaration.zh-Hant.md](cutscene-declaration.zh-Hant.md)（修訂 2，使用者 2026-12-02 動工前核准「#415 #416 #417 #418 #419 #420 核准」，HANDOFF `v8-arch-gyo2-approve-415-420`）。dev_log：[2026_12_03_gyo2_cutscene.zh-Hant.md](../../../dev_logs/2026_12_03_gyo2_cutscene.zh-Hant.md)。產品批 `product-deploy-shot` 不在本頁：等安全屋 S1。

## 1. 做了什麼

| 批 | 內容 | 頁 |
|---|---|---|
| `audio-offset` | `PlayRequest::clipOffset`：從 clip 中段開始播；loop 只有第一輪從偏移 | [audio.zh-Hant.md](audio.zh-Hant.md) 第 2 節、DI 10、RC 2、RC 6 |
| `timeline-core` | core 的 `engine/math/scalar/Keyframes.hpp`（model 與 timeline 共用 key 搜尋、wrap、事件越過）；`timeline` Module：資料、`Validate`、取樣、播放頭 | [timeline.zh-Hant.md](timeline.zh-Hant.md) 第 1、2 節 |
| `timeline-contract` | `gyo.timeline` v1 的 codec 與 loader | 同上第 3 節 |
| `world-timeline` | `world_timeline` Module：播放器、綁定、種類的登記口、6 個內建種類、標記／結束／片段的 Message | 同上第 4 節 |
| `model-node-track` | 膠水 Module `timeline_model`：`model.node` 片段軌讓實體跟著 model 的節點（Blender 的相機） | 同上第 4.1 節 |

## 2. 和宣告不同、卡片自己判的（要核准）

1. **種類的登記口是型別**：`RegisterTimelineKind<K>(setup)`，K 帶 `kName`、`Value`、`Target`、`bool Write(...)`。宣告寫 `RegisterTimelineKind<Value, Component>(setup, "kind", 寫法)`；GYO 的 System 不能帶捕獲（`engine/ecs/kernel/include/engine/kernel/SystemTraits.hpp:16-19`），名字與寫法只能在型別上。形同 Bevy 的 `BlendableProperty`（`bevy_animation/src/animation_curves.rs:190-203`）。
2. **失敗的告知放在 `TimelineStatus::issues`，不寫日誌**：宣告寫「logging 的 warn」。狀態元件是 Engine 已有的做法（`UiRootState`），日誌會每幀重複。代價：沒有人讀 issues 時看不到（產品要讀）。
3. **片段的進出帶原因**（`Time`、`Run`、`Jump`、`Replace`、`Loop`），暫停也發離開：混音器不跟遊戲暫停（audio DI 3），音效要知道停與續的時點；原因讓骨骼的使用者能分辨「暫停」與「結束」（設計審查 DR-3）。`Loop` 繞過結尾時全部先離開再進入（DR-2）。第一次給 timeline 的進入也記成 `Replace`。
4. **作者直接寫 `playhead.time` 是跳躍**，等於 `Seek(t, Silent)`（正式規則，DR-8）。
5. **`camera.letterbox` 的值是寬高比**：`Letterbox` 是 width:height（`Camera.hpp:106-109`），不是宣告寫的「比例」。
6. **熱重載的判定**：timeline 的位址（只比較，不解參照）與 `AssetView::Revision`；作者的 `shared_ptr` 由 `TimelineStatus` 另外握一份，舊位址不會被新的佔用（DR-1 的修正）。`AssetView` 沒有 `Handle` 版的 `Life`，不用 `Detail` 的 API。
7. **`model.node` 的節點：片段加選填欄位 `node`**（省略＝軌的 `binding`）。原本用綁定名找節點，批 5 的設計審查 DM-4 指出把「寫給誰」與「讀哪個節點」綁成一個名字；格式還沒發佈，現在加最便宜（發佈後再加要升版本）。這是 `gyo.timeline` v1 的欄位，交核准。
8. **模型空間用 TRS 一層層組**（均勻縮放精確，同 model 的 IK），不從矩陣分解：Math 沒有分解函式，model 的公開介面不碰（宣告第 8 節）。批 5 的設計審查 DM-2 指出「節點的模型空間姿勢」因此有三份（`ComputeModelSpace`、IK 的 `FrameOf`、`timeline_model` 的 `ModelSpaceOf`），建議在 model 加一個公開函式統一——**要改 model 的公開介面，交使用者決定（第 7 節第 4 件）**。
9. **`timeline_model` 的測試用 model 既有的合約檔 `skinned_bar.fbx`**（Blender 做的）的骨頭 `Upper`，不另做相機 FBX；相機的軸向慣例留給產品批在實機看。
10. **`Timeline::Place` 公開**：熱重載時留住時刻是播放頭的規則，`world_timeline` 呼叫它（DR-7）。
11. **宣告裡的 Bevy 引用寫反了**：宣告第 5.2、5.6 節寫「補發／不補發＝`set_seek_time`／`seek_to`」，實際是 `seek_to` 會觸發、`set_seek_time` 不觸發（`bevy_animation/src/lib.rs:713-728`）。程式與 timeline 頁照實際；宣告是核准過的文字，沒有改，在此記下。
12. **片段軌也可以由自己取樣的 System 寫**：`world_timeline` 的 `TimelineOf`、`TimelineSystemOptions` 公開（原本在 `Detail`，`timeline_model` 借用；DM-1）。
13. **`model.node` 在最後一個片段結束後停在它的 end**（同曲線保持最後一個 key；DM-3）；**`NoSource`**：片段指的 asset 載入失敗或沒有那個片段、節點（DM-5）。

## 3. Design Invariants 與 Replacement Criteria 的最終文字（要核准）

- timeline 頁的 **TL-1～TL-5**（新）：照 [timeline.zh-Hant.md](timeline.zh-Hant.md)〈Design Invariants〉。
- audio 頁：**DI 10** 補「起始偏移 o 的 voice 恰好貢獻 [start, min(start + clip frames − o, stop))」；**RC 2** 補「暫停與跳轉由使用者以 `Stop`＋帶偏移的 `Play` 模擬，混音器不長出 seek」；**RC 6** 補起始偏移的重驗。

## 4. 設計審查（Opus／high，唯讀）

報告：主 checkout `build/evidence/v8-arch-gyo2-cutscene/design-review-batches-1-4.md`（批 1～4）、`design-review-batch-5.md`（批 5）。批 1～4：blocker 1／should 3／nit 5，處理：

| id | 處理 |
|---|---|
| DR-1 blocker（換 timeline 後解參照舊的 raw pointer，可能 use-after-free） | 改：在播的片段記（軌、片段）索引，離開不讀 timeline；舊位址只比較；作者的 `shared_ptr` 另握 |
| DR-2 should（Loop 繞圈時片段內時刻跳回卻不通知） | 改：繞圈時離開再進入，`cause=Loop`；測試與突變 `wtl-loop-no-restart` |
| DR-3 should（離開分不出原因） | 改：`TimelineSegmentCause` |
| DR-4 should（告知散在兩處） | 改：`UnknownKind`、`WrongType`、`NoBinding` 集中到 `AdvanceTimelines`，種類的 System 只判 `NoTarget` |
| DR-5、DR-6 nit（Bevy 引用） | 改引用（宣告的同一處見第 2 節第 11 條） |
| DR-7 nit（`Place` 兩份） | 改：`Timeline::Place` |
| DR-8 nit（跳躍兩個入口、記憶在公開元件） | 文件寫明直接寫時刻＝Silent 跳躍；記憶留在公開元件（`UiRootState` 先例），註解寫明不是作者寫的 |
| DR-9 nit（播放語意在 core math） | 不改（宣告 5.1 核准）。**建議主會話在 HANDOFF 記搬家條件**：出現第三個使用者，或 math 又要加播放規則時，改成 library_only 的 `curve` Module |

批 5（`timeline_model`）：blocker 0／should 5／nit 1，處理：

| id | 處理 |
|---|---|
| DM-1 should（借用 `world_timeline` 的 `Detail`） | 改：`TimelineOf`、`TimelineSystemOptions` 公開（第 2 節第 12 條） |
| DM-2 should（節點的模型空間姿勢三份） | 交使用者（第 7 節第 4 件） |
| DM-3 should（播完或 Skip 後相機停在半路） | 改：最後一個片段結束後停在它的 end；測試「tm-end-held」、突變 `tm-end-not-held` |
| DM-4 should（節點＝綁定名） | 改：片段的選填欄位 `node`（第 2 節第 7 條）；突變 `tm-node-ignored`、`tc-node-not-written` |
| DM-5 should（載入失敗不告知；缺片段記成 NoTarget） | 改：`NoSource`；突變 `tm-failed-model-silent` |
| DM-6 nit（一直握著 Handle） | 頁面寫明（第 4.1 節）：播完仍要取樣終點，不放 |

純淨 Code Review（Fable／high）由主會話照 navigator 排，範圍是本線 `engine/` 與 `tests/` 的 diff。

## 5. 驗證

- **本機**（macOS 26.7.1，x86_64，`test` preset）：
  - `1bac9ecaa`（批 1～4）：完整建置無警告（`_deps` 以外），`ctest -L "cpu|shader"` 288／288 通過。
  - `c6c5ef867`（審查修正＋批 5）：完整建置，`ctest -L "cpu|shader"` 289／289 通過（多的一個是 `timeline_model.module`）。
  - 批 5 審查修正之後（本次提交）：完整建置無警告，`ctest -L "cpu|shader"` 289／289 通過。
- **突變**：
  - 各批相關的（新加的、find 在改動範圍的、殺它的測試被改的）：audio 3／3、model 15／15、timeline 20／20、world_timeline 18／18（`wtl-` 12、`tm-` 6，批 5 審查修正後重跑）。wrong_failure 三次（`wtl-runs-while-paused`、`tm-no-parent-chain`、`tm-clip-time-ignores-offset`）都是 expect 指到沒失敗的那一行；實際在前一行失敗，改指那一行後 killed。
  - **合併前的完整重跑**（D184，`c6c5ef867`，改動檔案上的全部既有突變）：model 36／36、audio 85／85、timeline 19／19、world_timeline 15／15；`config/modules.csv` 上的 6 條（authority、camera、entity_ids、orchestration、rollback、transform 各 1）5／6。沒殺的 `ei-not-default` 是 build_failed：`gyo2` 的 `net` 列預設帶上、又依賴 `entity_ids`，把 `entity_ids` 改成預設不帶時 configure 就失敗（`GyoUnitRegistry.cmake:192`）。本線沒動這兩列，這條突變在 `gyo2` 上已經過時，轉主會話。audio 的 `mutations-asan.json`、`mutations-tsan.json` 各 1 條要 sanitizer 建置，沒跑。
- **Linux**：沒有跑（本線都是 `cpu` 測試，沒有 Linux 專屬的程式）。
- **L1 三平台**：`c6c5ef867` 手動 dispatch（run 46929728046），linux-x64、windows-x64、macos-arm64 都 success。批 5 審查修正之後的 head 要再跑一次。
- **沒驗的**：asset 的 `Revision` 那一半熱重載只用換 `shared_ptr` 驗（同一段程式）；DR-1 的 use-after-free 沒在 AddressSanitizer 下重現過，修正是照程式邏輯拿掉解參照；FBX 相機的軸向慣例留給產品批。

## 6. 突變的數量（mutation README 第 8 條）

本線新加的突變：audio 2（`au-offset-*`）、timeline 20（`tl-` 14、`tc-` 6）、world_timeline 12（`wtl-`）、timeline_model 6（`tm-`），合計 40；改了 find 的既有突變：model 15、audio 1。新的 Design Invariants 是 TL-1～TL-5 五條（上限 25），audio 改 DI 10、RC 2、RC 6。超過的理由：timeline 這一頁同時是三個 Module（函式庫、World 端、膠水）的契約，突變多半守宣告第 10 節逐批的判定（每種錯誤碼、各插值、Seek 兩種、Skip 只發 on_skip、片段進出的每種原因）與第 3、4 節的規則，不是同一條 DI 的重複；每條的 `what` 寫了它抓、別條抓不到的錯。

## 7. 要使用者決定的

1. 第 2 節的 13 條（照現狀核准，或指出要改的）。
2. 第 3 節的最終文字。
3. 第 6 節超過上限的理由。
4. **DM-2**：要不要在 model 加一個公開函式（例：`Model::NodeModelSpace(nodes, pose, node)`，均勻縮放時精確），讓 IK 的 `FrameOf` 與 `timeline_model` 都呼叫它。A：加（動 model 的公開介面，宣告第 8 節列在「不碰」；要另開一批或在本 PR 補）／B：照現狀（同一套知識在 model 與 timeline_model 各一份，結果一致）。卡片推薦 A，另開一批：本 PR 不再擴大範圍。
