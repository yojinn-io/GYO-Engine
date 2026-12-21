<!-- batch: 2026_12_09_gyo2_safehouse_phase2 -->
# 2026-12-09 安全屋第二期（`v8-product-safehouse-spike`）

Owner：任務卡「安全屋第二期」（主會話開）。分支 `claude/gyo2-safehouse-phase2-86c01b`（開向 `gyo2`，PR #463）。作者 Opus 5.5／high。宣告：[safehouse-phase2-declaration.zh-Hant.md](../architecture/target/v2/safehouse-phase2-declaration.zh-Hant.md)。

## 前提

1. 動工前核准：使用者本人在本卡說「照建議，核准」（宣告 head `98cf6dcc7`；Q-E2-1 A、Q-E2-2 A、Q-E2-3 B、D20 A）。
2. 開工時 `gyo2` 是 `6431888d3`。
3. 算力：Mac（Intel，`test` preset）；L1 三平台由 CI 跑。

## S0 Match 換 World 的試做（`v8-product-safehouse-spike`）

### 做了什麼

- **只寫測試，不改出貨的程式**（S0-J1）。
- **測試支援**（`tests/object_fps_pvp/world/WorldTestSupport.hpp`）：`BuiltEachTime` 讓 World 的 options 在每次建 World 時才套用測試的改動（`ReplaceWorld` 照同一份描述重建，所以改動要在建的時候讀）；`BuildMatch` 的 `adjust` 改用它，`BuildClient` 加同形的 `options`。段的選擇器是 `Leg`＋`LegOf`。既有的 `adjust` 都冪等，行為不變。
- **world 層**（`tests/object_fps_pvp/world/LegSwitchTests.cpp`）：`LegSession`（Match＋最多四個 Client，各自持有自己的段；Client 照「同一幀／晚 N 幀／不換」跟著換，記下收到的世代與拒絕計數）。三案：A → B → A 同一幀跟隨（S0-a、d、e、f(i)）；晚 10 幀與不換（S0-f (ii)、(iii)）；保留座位、新連線、離開的 user（S0-b、c）。另一案 `measure: legs:*` 是本機量測（S0-g），不在 CTest（名字不是 `world:*`）。
- **client 層**（`tests/object_fps_pvp/client/ClientTests.cpp` 末尾）：完整 Client 連著時 Match 換 World，記下現有的路做了什麼（S0-h）。

### 結果（細節在宣告第 2.6 節）

- S0-a、c、d、e 通過；S0-b 和 E2-J4 的預期相同。
- Client 換到哪一段，從它自己收到的 `MatchInfo` 反查（審查第 3 項之後）：**收到 `ServerWorldReplaced` 時還不知道新的一段**，新的 `MatchInfo` 晚 3 幀才到。E2-e 改讀成「通知與新的 `MatchInfo` 都到了就換」。
- S0-f：世代 1 → 2 → 3，Client 收到 2、3；`SpawnRejected` 在 (i)、(ii)、(iii) 都是 0，停止條件沒觸發。
- **發現**：不換 World 的 Client 看不出 Match 換了地圖。`FollowMatchContent`（`games/object_fps_pvp/src/world/PvpWorld.cpp:1560-1606`）在地圖讀完、比對一致時設 `same = true`，之後不再比對；所以 (iii) 的舊 World 留著 A 的擺設、`ContentMismatch` 一直是 None，完整的 Client（S0-h）停在安全屋的畫面，當成自己的角色不是 Match 的那一個（4 對 2），畫面仍顯示「在玩」，沒有回大廳也沒有錯誤。E2 的 Client 跟隨要讀 `ServerWorldReplaced`。
- S0-g：250 m 的圖換一次 Match 約 391 ms、Client 約 407 ms（同步的資產工作）；小圖約 2 ms。Q-E2-2 不需要預載。

### 實作時的判斷

- 開始前每條連線只看得到自己的角色（`ShowPlayers`）。第一版拿 Client 的角色和 Match 的全部比，在 `Waiting` 時失敗；改成「`Playing` 比全部，`Waiting` 比自己的」。
- 第一版的「到齊」只看 Client 收到的 `MatchInfo` 與角色，晚 10 幀的案在 Client 換 World 之前就成立（舊 World 已收到 B 的 `MatchInfo`）；加上「Client 自己的 World 已建在這一段」。
- 讀圖量測前先看 250 m 圖的大小（6.8 MB，只用 CPU，既有 CTest 已在讀它），判斷不是「長時間滿載」，照跑：整個量測 5 秒、最大常駐 235 MB。

### 純粹 Code Review 之後

pure-code-reviewer（Fable 5.2／high），範圍 `84778a3c2..af3c3df1f` 的測試檔，13 項；處理表在宣告第 2.6 節末。改了的：S0-b、S0-h 寫成斷言；S0-h 讀 Sim 的 Resource 前先確認畫面；Client 從自己的 `MatchInfo` 決定換到哪一段（不再由測試抄給它）；S0-h 換之前關掉另一個沒跟上的 Client（它讓第一次觀察的 `OwnPlayer` 是 0，關掉後是 4）；第二案改成不等人；被拒斷言理由 `LeftMatch`；`Connect` 重設 slot；量測的查找移出計時；不用 net 的 `Detail::MountedAt`。重複與命名（8、9 與 13 的其餘）留給 E2 擴充這些測試時收。

### 驗證（Mac Intel，`test` preset）

- 新案例：world `world: legs:*` 3 案全過；client `client: legs:*` 1 案過（現況寫成斷言）；量測一案。
- 突變（D184）：既有突變中 find 落在新測試走到的程式，指到新測試重跑 3 個：2 killed、1 存活（`nt-epoch-taken-from-message`：換段時 epoch 相同，守衛在 net 自己的測試）。目錄不改。
- 建置：object_fps_pvp 的 world、client、logic 測試、core script、Match、Client、services，本專案的編譯警告 0（連結器只有第三方 dxc 的重複函式庫提示）。
- CTest `-R object_fps_pvp -LE network`：15/15 通過。
- L1：run 48120827014（手動 dispatch，head `e37c24464`）：`L1 / linux-x64`、`L1 / windows-x64`、`L1 / macos-arm64` 都 success，CI gate success。

## 本機紀錄

主 checkout 的 `build/evidence/gyo2-safehouse-phase2/`：`s0-world-legs.log`、`s0f-iii.log`、`s0g-load-times.log`、`s0h-client-path.log`、`s0-mutants.json`、`mut.log`、`ctest.log`。
