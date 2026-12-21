<!-- batch: 2026_12_05_gyo2_connect_optional_images -->
# 2026-12-05 object_connect 的游標圖與貼圖可缺（`v8-product-connect-optional-images`，A3）

Owner：「任務卡」寫死必填的修正（GYO2 重建主會話 `local_cb825af5` 開）。分支 `claude/gyo2-required-assets-fix`（PR #433）。作者 Opus 5.5／high。宣告：[required-assets-fix-declaration.zh-Hant.md](../architecture/target/v2/required-assets-fix-declaration.zh-Hant.md)（第 4.2 節 C1、C2；第 6 節 A3 一列）。

## 前提

1. 動工前核准：「#433 核准」（HANDOFF `v8-arch-gyo2-approve-433`）。
2. 範本：同一個函式裡音效原本就是「缺了就 warn、保持安靜」。
3. 宣告第 4.2 節：`AssetReadyFailure` 的資訊不足以分開時要停下回報、不在 Engine 加欄位。查過 `AssetSnapshot::WithDependencies`（`engine/modules/asset/src/AssetSnapshot.cpp:24-85`）：每條失敗的邊各一筆，`parent` 是引用它的那個資產。地圖表本身失敗時 `parent` 是關卡表，貼圖失敗時 `parent` 是 node 表或地圖表——夠分，沒有動 Engine。

## 做了什麼

### C2：地圖與節點的貼圖

- `LoadGameData`：必要的一組只剩關卡表、node 表、字型。失敗依 `parent` 分兩類：`parent` 是 node 表或某張地圖表（`LevelTable::maps` 的 id）＝圖的失敗；其他＝必要的失敗，照舊 `Failed`。
- 等待條件從 `complete` 改成「三個都 Loaded、依存都結束（`dependenciesFinished`）」，圖失敗不再擋住。
- 圖的失敗在載入完成時 `LogWarning` 一次（一行列出全部）。繪圖端本來就會替沒有的圖畫程序生成的圖（`MakeTextures` 只為讀得到的圖做 texture）。

### C1：游標圖

- 三張游標圖移出必要的一組，照音效的寫法等它們都結束（`allFinished`），失敗的 `LogWarning` 一次。
- `GameContent::cursorShown`：每個圖示的圖讀到了沒有。`PresentMenus` 只在那個圖示的圖讀到時才把 `custom` 設成 true，否則系統游標照常顯示（原本游標圖缺了會連系統游標也藏起來，畫面完全沒有游標）。

## 測試（object_connect runtime 26 案全過）

- 新增「a node picture that does not load is drawn by the game, and the game plays」：拿掉 `heart.png`（nodes.csv 的）與 `kidney.png`（地圖的）→ 載入完成、texture 剩 5 張、第一關能玩（[oc-picture-optional]）。
- 新增「a map that does not load still ends the World, naming it」：拿掉 `data/maps/stage_02.csv` → World 結束、錯誤點名 stage_02（[oc-map-required]）。
- 新增「a cursor picture that does not load: the system's cursor shows for that icon, the game's for the others」：拿掉 `mouse_icon_02.png`（Interactive）→ 在可按的項目上 `custom` false、`cursorVisible` true；在空隙上（Normal）照舊是遊戲的游標（[oc-cursor-optional]）。
- log 實際輸出（測試時看到）：圖、游標圖各一行 Warning。

## 改判定（宣告第 6 節 A3）

| 判定 | 守的性質 | 放寬 | 收緊 | 證據 |
|---|---|---|---|---|
| 新增：缺一張游標圖／一張貼圖 | 遊戲不因圖缺件而起不來 | 圖的失敗不再是 `Failed` | 地圖 CSV 缺了照舊 `Failed`（新案例鎖住）；缺圖的圖示用系統游標（新案例鎖住） | 新案例 |

既有判定沒有改：原本沒有案例鎖住「缺圖＝`Failed`」。

## 突變

object_connect 沒有突變清單（宣告第 6 節 A3 的證據只列新案例）。為了確認新案例抓得到核心邏輯，在暫存區寫了一份臨時清單，用同一支執行器跑（不加進 repo）：

- `oc-picture-failure-required`（圖的失敗當成必要的）：killed。
- `oc-cursor-shown-ignored`（不看 `cursorShown`）：killed。
- `oc-map-failure-picture`（把關卡表也算成「圖的 parent」，地圖表的失敗被當成圖的）：**survived**。等價突變：之後「關卡表裡的地圖沒有載入」那一步照樣 `Failed` 並點名那張地圖，守的性質（缺地圖時 World 結束、說出是哪張）不變。不補案例。

## 未跑／未確認

- 宣告第 7 節「本機實際開一次 object_connect、拿掉一個檔」：**沒跑**。自動測試走了同一條載入路徑，log 那一行在測試輸出裡看到了。
