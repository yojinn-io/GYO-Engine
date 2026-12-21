<!-- batch: 2026_12_10_gyo2_ui_node_model_research -->
# 2026-12-10 UI 元素在 runtime 該不該是實體：研究（`v8-research-ui-node-model`）

Owner：研究卡「UI 節點模型」（GYO2 重建主會話開出，HANDOFF `v8-arch-gyo2-1210-ui-node-model-research`）。分支 `claude/gyo2-ui-node-model-research-a12de7`（開向 `gyo2`）。作者 Opus 5.5／high。研究頁：[ui-node-model-research.zh-Hant.md](../architecture/target/v2/research/ui-node-model-research.zh-Hant.md)。

## 前提

1. 使用者在 side chat 質疑「但是這個有一個結構，資料驅動只是存儲方式而已，在runtime時的結構也是Engity嗎？」，決定「選 3，開研究卡」。前提改成「存儲格式 ≠ runtime 結構」：`gyo.ui` 照舊，只比載入之後的結構。
2. 開工時 `gyo2` 是 `364be0557`。只研究、不改程式與 `gyo.ui`。

## 做了什麼

- 讀 GYO 的 `ui`、`world_ui`、`ui_render`、`tests/common/ui`、產品端（`object_fps_pvp`）的用法，列出 (甲) 提供的與寫死「元素不是實體」的九處（研究頁第 2 節）。
- 子代理三個（都是 Opus／high、只讀）：Bevy `6a911653f`、Godot `94fc09c` 讀源碼；Unity 讀公開文件（沒有下載源碼）。主筆抽查了關鍵行（研究頁標〔抽查〕的）。
- 逐條重看 `ui.zh-Hant.md` 第 3.1 節 (甲) 的四條理由（研究頁第 4 節），逐項估 (乙) 的膠水（第 5 節），列影響面（第 6 節）與 A／B／C 三個選項（第 7 節）。

## 發現

- **Bevy 拿掉了 `UiSurface`**（`2e26874eb`）：另一棵要和實體樹同步的 taffy 樹，說明寫「長期是 bug 的來源」；改成 taffy 直接讀元件。這是反對「混合／鏡像」（選項 C）的主要證據。
- **Bevy 刪了 `Interaction`、`FocusPolicy`、`focus.rs`**（`571276a75`），互動全走 picking。`ui.zh-Hant.md` 第 3 節表引的 `UiSystems::Focus`、`Interaction` 在這一版已不存在（現行文件的錯，和選項無關）。
- 熱重載：Bevy 的 `bevy_world_serialization` 整份 despawn 再 spawn（`world_asset_spawner.rs:365-372`）；Godot Editor 整棵子樹重建；UI Toolkit 的 Live Reload 重建整個 UI。(乙) 不需要「比對差異」的同步層，也就不碰 Kernel RC 27（`Children` 不能重排）。
- 四家載入後都是「每個元素一個 runtime 物件」；Godot 只有 `ItemList`／`Tree` 刻意不用節點。GYO (甲) 的「一份文件一個 runtime、元素只是資料」沒有對應。
- UI-RC1 的第二個條件（在單一元素上掛作者的東西）在 picking Q2＝C 定案時已成立。

## 結論（交使用者）

推薦 B（改 (乙)，約 60 h、對 A 淨增約 53 h）；A 留 (甲)（文件 1 h）；C 混合（約 16 h，Bevy 拿掉的形，不推薦）。影響：picking Q1、P3、P4；#472 不必改、B 在它合併後開始；#474 第二段晚開始，晚多少要對照 Kernel 傳播卡的工時。

## 時間

約 2.5 h（估 4–6 h）。

## 修訂 1：選 B、寫事前宣告（`v8-arch-gyo2-ui-node-entities`）

- 使用者「選 B，我順便問一下，這樣做有什麼好處？」（主會話轉交，HANDOFF `v8-arch-gyo2-1210-482-ui-node-model-b`）。研究頁記下決定與比過的 A／C。
- 新增[事前宣告](../architecture/target/v2/ui-node-entities-declaration.zh-Hant.md)與[動工前核准頁](../architecture/target/v2/ui-node-entities-start-approval.zh-Hant.md)：四批約 66 h、停止條件、改判定的檢證預告（只換驅動方式的期望值不改；刪 misuse 一案）、模型／檔位、和 #472／#481／picking／#474 的先後。
- 同一變更改 `ui.zh-Hant.md`：第 3 節表的 Bevy 引用、第 3.1 節、UI-RC1。
- 寫宣告時查到的更正：`world_performance_overlay` 也呼叫 `EvaluateLayout`；`UiSystems::Focus` 的 label 還在（刪的是 `focus.rs`／`Interaction`）；GYO 的 observer 是全域的，作者在單一元素上用「標記元件＋全域 observer 篩 `Target()`」。估時 60 → 66 h（多出的呼叫處＋同一幀的版面查詢）。
- 時間：約 1.5 h。

## 修訂 2：外觀預設值放資料（宣告修訂 1）

- 主會話轉交：使用者 2026-12-10「選 B」，「預設值放在資料、Engine 帶預設資料檔」適用所有 Module（HANDOFF `v8-arch-gyo2-1210-defaults-in-data-all-modules`；批次表〈每批的設計審查〉第 6 項）。要宣告判斷 UI-RC4 的外觀值要不要一起搬，並改 UI-RC4 的文字。
- 判斷：搬，放進本份（新 B4，12 h；舊 B4 改 B5；合計 66 → 78 h，停止門檻 117 h）。理由：本份改寫的繪製、文字框程式就是這些值所在的地方，分開做要改兩次同一批函式。
- 逐檔查 `ui`、`world_ui`、`ui_render`：除 UI-RC4 點名的五類，另找到執行期才套的 `gyo.ui` 沒寫時的值（文字顏色、圖片 tint、placeholder 透明度）與省略號（`UiTextEllipsis.cpp:13-14`），一起搬；「至少 1 像素」這類下限與 reader 的結構性預設不搬（理由寫在宣告第 3.9 節）。
- 檔名與讀法照 picking #479 研究頁第 4.6 節（`world_ui/data/*.defaults.json`、逐欄覆蓋、Engine 那份寫齊、錯誤不退回）；作者那份未讀好不畫根（不收備援值，停止條件第 7 條）。新 DI UI-11、新測試 `[ui-appearance]`；既有繪製案期望值不變＝逐像素相同的證據。
- 參考：Bevy 與 Godot 的預設外觀都寫在程式（`bevy_text/src/cursor.rs:32-40`、`scene/theme/default_theme.cpp:425-434`），本份照使用者的規則偏離；換的方式同 Godot 的專案主題（`theme_db.cpp:57`），逐根／逐元素覆蓋留給 UI-RC4。
- 同一變更改 `ui.zh-Hant.md` 的 UI-RC4（與設計審查表 N1 的處置註記）、動工前核准頁。
- 時間：約 1 h。
