# Module 審核：試審第一版（world_time、ui＋world_ui、net）

狀態：**第一版；全部排在搬 master 之後**（2026-12-18 使用者：「這些東西先記住排在搬到master後面」）。使用者原話：「先出一版，我會去看的。而且我們會圍繞這些設計進行套路。可以的話，給出一個整體架構圖（日文）。」

- 標準：[module-audit-standard.zh-Hant.md](module-audit-standard.zh-Hant.md)（第 8 節 Q6 定的三個試審對象）。
- 全體構成圖：[diagrams/engine-module-map.ja.svg](diagrams/engine-module-map.ja.svg)。
- 審的程式：`815c2a176`（gyo2 `89d913bd9` 加上本卡的文件 commit，程式和 gyo2 相同）。net 通道的 #530 還沒合併，不在範圍內。
- 審核者：3 個 Opus／high 的 general-purpose 子 agent，只讀，每個 Module 一個。沒有建置，沒有跑測試。
- 詳細報告：主 checkout 的 `build/evidence/v8-arch-gyo2-module-audit-pilot/`，有 `world_time.md`、`ui_world_ui.md`、`net.md` 三份。git 不追蹤這個目錄。
- 本卡抽查：每份報告的主要事實（檔名與行號）各抽 3～5 項，都成立。只有一處數字不同：net 報告說 `Replication.cpp` 有 24 個 `if (rolling…)` 分支，我用 `grep -c "if (rolling"` 數到 20，可能是寫法不同的分支沒算進去。結論不受影響。

---

## 1. 總表

| Module | 發現 | 機制級 | 作者級 | 整潔級 | D 類 | 另列：DI／說明落差 |
|---|---|---|---|---|---|---|
| world_time | 8 | 0 | 2 | 6 | 0 | 1（算在 8 項裡） |
| ui＋world_ui | 11 | 2 | 3 | 6 | 0 | 7（另列，不算在 11 項裡） |
| net | 13 | 1 | 6 | 6 | 0 | 1（算在 13 項裡） |
| 合計 | 32 | 3 | 11 | 18 | 0 | — |

三份報告計 DI 落差的方式不一致，是因為標準沒有給這種落差類別（第 4 節 S1）。

**D 類 0 項的意思**：net 裡從功能卡帶進來的機制有 `Placed`／`WhenHidden`、`ClientMessage`、`FollowTarget`、`SpawnBytesPerTick`、`ReplicateDiff`、`PeerControls`。這些都在 Unity Netcode、lightyear 或 replicon 找到同樣形狀的機制，Q4 的輔助判斷也判為通用。換句話說，這三個 Module 沒有發現「遊戲功能放進 Engine」。不過靠名字找 D 類找不到，因為名字都已經一般化了，只能追來歷（S10）。

## 2. 要使用者決定的事

這幾項碰到已核准的 DI 或資料契約，照標準第 6 節交使用者，卡片不自己判。

| # | 發現 | 問題（先講遊戲例子） | 別家怎麼做 | 審核者的建議 |
|---|---|---|---|---|
| U1 | MA-ui-1（B2，機制級） | 作者想要勾選框或下拉選單，只能改 Engine。元件種類是封閉的 8 種（`UiDocument.hpp:177`），處理分支散在 7 個檔案 | Bevy 的 `bevy_ui_widgets`、Godot 的 `ClassDB`：都是開放登記 | 開放登記；但這會動到照 master 定的 `gyo.ui` 資料契約，開不開、什麼時候開，交使用者 |
| U2 | MA-world_ui-1（A5，機制級） | 滑桿「被抓住」的狀態和「放開算最後一次移動」的規則，放在橋接 world_ui（`WorldUiModule.cpp:329` `heldSliders`）；熱重載接回編輯、清單列數這兩條規則，ui 和 world_ui 各有一份 | Bevy `slider.rs`、Godot `Slider::gui_input`：一個 widget 的規則和狀態放在一處 | 只搬規則，不合併 Module：ui 輸出「要抓住」的請求，world_ui 只翻譯事件並照做 |
| U3 | MA-ui-2（C1，作者級） | 字級預設 16（`UiDocument.hpp:142`）和文字對齊的預設寫在程式裡，不在 `ui_appearance` 資料裡；寫回文件時又一律寫出，等於把 16 凍進每份文件 | Godot 放在預設主題，Bevy 用 `RemSize` Resource | 搬進外觀資料；但 DI 第 4.8 節寫「結構性預設不搬」，要使用者判字級算不算結構性 |
| U4 | MA-world_time-3（整潔級） | `TimeConfig` 用 `char[64]` 存名字、用 `uint8_t` 存布林，原本是為了「摘要照原始位元組雜湊」；第 4 批改成逐型別雜湊後，這個理由已經不在了 | — | 拿掉這些形狀，改用 `std::string`／`bool`（Kernel 已有 `HashValue(std::string)`） |
| U5 | MA-world_time-4（整潔級） | `pausable=false` 多了一個 System 簽名和三處分支，production 沒有任何地方用它；它的作用是擋誤用，和 AGENTS §3 衝突 | — | 拿掉 |
| U6 | MA-net-7（作者級） | 複製資料寫進回滾的轉換，散在 Client 套用路徑約 20 個 `if (rolling…)` 分支裡（`Replication.cpp` 1360～2530），作者沒有可以替換的寫入點；碰到 D-5／R-8 的決定 | replicon 有名字的接縫（`receive_markers.rs:18-34`、`:120`） | 收成一個有名字的寫入點（R4） |
| U7 | MA-net-4（作者級） | 對時的追趕控制器（跳、死區、加減速）被 Object_PvP 照抄一份（`Interpolation.hpp:18-52`，註解自己寫「net Module's ClockSyncSettings has the same ones」）；可能碰到 Q7 的決定 | lightyear 的 `TimelineSync`（`sync.rs:44`）：輸入和內插兩條時間軸共用同一個控制器 | 把控制器公開成共用的機制，遊戲改用它 |

## 3. 不必等決定、可以排修的

| 發現 | 級 | 內容 |
|---|---|---|
| MA-net-1 | 機制級 | `mtu` 名義上可以設，實際上只有 `Connection` 照它；收件緩衝固定 2048（`NetService.cpp:16`），值的一則固定 1100（`Replication.cpp:100`）。照讀程式推論，`mtu` 設超過 2048 時，UDP 的大封包會被當成 `DatagramTooLarge` 丟掉（**未實測**）。lightyear 由 Link 宣告 MTU（`mtu.rs:1-5`），replicon 由 backend 給 `max_size` |
| MA-net-2 | 作者級 | net 的 System 寫死掛在預設 schedule 上（`Replication.hpp:873`、`:1377` 等），不跟隨 `WorldTimeOptions`；world_time 和 rollback 都跟隨 |
| MA-world_time-2 | 作者級 | 沒有地方能查「這個 World 的固定步 schedule 叫什麼」：rollback 自己讀 options 兩次（`Registrations.cpp:210`、`RollbackModule.cpp:42`），net 直接寫死（`Replication.hpp:1567`）。MA-net-2 的根因在這裡 |
| MA-world_time-1 | 作者級 | 只給整數奈秒，沒有秒的換算：「1 秒＝10⁹ 奈秒」在 5 個 Module 各寫一份（boot_logo、performance_overlay、performance_overlay_render、world_performance_overlay，加上 world_time 自己的私有版），games 至少 16 處 `/1e9`。Bevy 有 `delta_secs()`（`time.rs:285`） |
| MA-net-3 | 作者級 | net 沒有公開的 System set 標籤，作者沒辦法把自己的 System 排在 net 的前後；GYO 其他 Module、replicon、lightyear 都有 |
| MA-ui-3 | 作者級 | 遊戲在兩處自己寫「視區像素 → 設計單位」的換算，其中一處把 `ToViewportPixels` 整個抄了一遍 |
| MA-world_ui-2 | 作者級 | 鍵對應可以關掉，但它連帶包著 UI-5 的「組字中的鍵歸輸入法」，關掉鍵對應時這條也一起關掉了 |
| 其餘整潔級 18 項 | 整潔級 | 照標準 Q7 列進〈後續小事〉，下次動到該 Module 時一起改（明細在三份報告的發現表） |

## 4. 跨 Module 的共同模式

只看一個 Module 看不出來，三份並排才看得到的：

1. **同一個換算或工具有好幾份**：奈秒與秒的換算 5 份；net 裡兩組 little-endian 讀寫器、三份 splitmix64；遊戲照抄 Engine 的演算法兩處（視區換算、對時控制器）。成因是提供方沒有公開，使用方只好各寫一份。
2. **跟隨 world_time 設定的方式不一致**：rollback 跟隨，net 寫死。成因是 world_time 沒有提供查詢介面（MA-world_time-2）。
3. **「純程式庫」並不純**：ui 收 `Kernel::Query`、自己定義元件（`UiNode.hpp:90-92`）；net 有一半是純程式庫（transport、codec），卻整個登記成 World Module。構成圖「純程式庫／World 端」的分列，假設了每個 Module 只屬於一列，和實際情況不合。
4. **DI 和程式的落差**：ui 有 7 條，例如 DI 第 1 節的依賴漏了 picking／world_picking，`config/modules.csv:29` 還寫著已退場的 runtime；world_time、net 各 1 條。
5. **預設值的出處沒寫在程式裡**：world_time 的 5 步／250 ms／64 Hz，net 的 `ClockSyncSettings`。出處在 DI 或 HANDOFF 裡，程式裡沒有；有些可能是沿用舊 PvP 的值，沒有和別家比過（Godot 8 步、Bevy 在 64 Hz 下約 16 步）。

## 5. 標準的校正建議

試審的目的之一是校正標準。三份報告共提了 29 條（world_time 10、ui 9、net 10），合併後如下。每一條都附本卡的建議；使用者定了之後再改標準。

| # | 校正 | 依據 | 本卡建議 |
|---|---|---|---|
| S1 | 加 E 類「DI／說明落差」，分成程式錯、DI 過時、註解過時三種（處理的人不同：程式錯開修正卡，DI 過時交主會話，註解過時隨下次修改） | 三份都有，三種計法 | 採用 |
| S2 | 嚴重度：A5（橋接帶狀態，或同一規則兩邊各一份）比照 A1 算機制級；另加一軸「影響範圍」（MA-net-1 是機制級，但只影響調大 mtu 的作者；作者級的 MA-net-6 卻是每個用預算的遊戲都會碰到） | ui、net | 採用；影響範圍寫在發現格式裡，不改級別的定義 |
| S3 | A1／A2 擴大：不限「同一對 Module」，改成「同一個轉換、演算法或工具有多份實作」，發現記在提供方；另加「通用工具放錯層」（例：`FlatMap`、`FieldCodec` 放在 net 裡） | world_time、net | 採用 |
| S4 | Q2 的前提要補：「純程式庫」可以知道哪些型別（例：能不能收 `Kernel::Query`）；另外「機制 Module 寫進另一個機制 Module」（net 寫回滾的 inbox）也需要判法 | ui、net | **要使用者決定**：這是分層的定義，不是審核細則 |
| S5 | 加信號「理由已失效的形狀」（例：U4） | world_time | 採用，歸 A 類之外的通用信號 |
| S6 | 「沒有人用的機制」：沒人用本身不算發現；沒人用、而且作用是擋誤用的才算 | world_time | 採用（和 AGENTS §3 一致） |
| S7 | B4（用字串分派）和 Kernel 用字串當 System 身分的設計衝突：字串身分歸 Kernel 的審核，Module 審核只看「同一個字串手寫兩次以上」 | world_time | 採用 |
| S8 | 根因和症狀在不同 Module 時：發現記在根因那一邊，嚴重度看症狀那一邊（例：MA-world_time-2 與 MA-net-2） | world_time | 採用 |
| S9 | C 類：有具名常數卻寫字面的算發現，不受 0／1 門檻豁免；C2 的「能覆蓋」指 Module 的 Options 上有入口（R1）；資料讀取器給可省略欄位的預設，照 Q3 判（規則值或外觀值屬 C1）；預設沿用某個產品的值時，要寫出來並和別家比較 | 三份 | 採用 |
| S10 | D 類加信號「由功能卡帶進來」：用宣告或 `git log` 追來歷，因為名字已經一般化，靠名字掃不出來 | net | 採用 |
| S11 | 掃描：排除 enum 初始值和位移量（net 的 192 筆候選裡約 120 筆是這類雜訊）；主動到 games 找照抄 Engine 演算法的註解 | net | 採用 |
| S12 | Bevy 和 Godot 做法不同時怎麼裁決 | ui | 不另立規則：照批次表〈每批的設計審查〉第 5 項，以 Bevy 為主，偏離時寫衝突點 |
| S13 | 構成圖：net 跨兩列、ui 懂 ECS，圖的分列要不要改 | ui、net | 等 S4 定了再改圖 |

## 6. 下一步（搬 master 之後）

使用者 2026-12-18：「這些東西先記住排在搬到master後面」。這一頁的所有項目都排在搬 master 之後，現在不決定、不修正：

1. 使用者看第 2 節 U1～U7 與第 5 節 S4，做決定。
2. 依決定修訂標準（S1～S13）和構成圖。
3. 第 3 節的修正和 U 項的結論排成修正卡；全量審核用修訂後的標準進行（主會話開卡）。

這一頁到時候當成那幾張卡的起點。
