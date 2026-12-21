<!-- batch: 2026_12_19_gyo2_health_h_close -->
# 2026-12-19 健檢 H 收尾（`v8-arch-gyo2-health-h-close`）

Owner：任務卡「健檢 H 收尾」（GYO2 主會話開）。分支 `claude/health-h-close-c9cb23`，開向 `master`，基礎 `59df6e32c`（#539 搬 master 之後）。作者 Opus 5.5。核准頁：[health-h-close-merge-approval.zh-Hant.md](../architecture/target/v2/health-h-close-merge-approval.zh-Hant.md)。

## 前提

1. 健檢 H 的存活突變，佇列卡已經分類（主 checkout `build/evidence/v8-arch-gyo2-mutation-queue/`）。主會話定了：契約要補 3 條、其餘照清單維護。
2. 停止條件：`nt-k3` 要改判、`g8-bare` 要改條文時，先交主會話；要改 Engine 程式時停下。
3. 突變照 12-17 原則，只跑改過的。能在 Mac 本機跑的就在本機跑；Linux 主機由主會話排時段。
4. 文件位置：照 `docs/architecture/target/v2/` 現行位置寫。搬 master 準備卡後來發了通知，文件位置沒有變。

## 做了什麼

- **先拿實際輸出**：寫了一支擷取腳本，在舊清單上逐條跑，記下實際輸出（證據在 `capture/`）。`or-gi-error-ignored`、`g8-beforeswap-failure-swaps` 撞到的都是「被打斷的 World 只能讀」那個斷言；`g8s3`、`ur-default-needs` 先撞到別的登記檢查；`ur-follow-without-dependencies` 撞到的是 cmake 的 FATAL，和 boot_logo dev_log 記的不同（不追，主會話判）。
- **`nt-k3`**：原本的輸入在修訂 2 之後到不了前提（client 綁定前不對時，回滾的目標都在 Peer 出生之後）。試了伺服器晚 4、8、12 幀起跑，都到得了；選 8 幀（在官方策略的深度 20 之內）。測試先斷言前提，再斷言 Peer 存活。所以不改判。
- **`nt-outbox`**：新的情境測試。寫的時候發現：Peer 就緒前寫進 outbox 的伺服器訊息，下一個 tick 仍會送給它，和 `net.zh-Hant.md:295` 照寫入時點的讀法不一致。對照 bevy_replicon：`message_buffer.rs` 會緩衝到複製的 tick；`exclude_client` 在寫入時點排除連線晚於訊息的 client，授權則在送出時判。交主會話；測試只斷言「不漏」。
- **`nt-resync-ignored`**：第一版放在 resync 時清帳本那行，配「換伺服器 World」的案例，結果存活；連整段重置都刪掉也一樣存活，因為新的伺服器 World 帳本本來就是空的。改用只換 client World 的 B1 案例之後 killed。
- **`lg-setlevel-unlocked`**：讀程式後發現，要確定化就得在 Engine 開 seam，碰到停止條件，交主會話；主會話判退役（D）。
- **`g8-bare`**：讀程式後發現，那次 `Register` 除了凍結之外沒有可觀察的作用，而凍結已經由編排層的 `WorldGeneration` 保證。改條文前先交主會話看草案，照核准的草案改了 O-2、`system-contract-page` 的同一句，以及兩處註解。
- **`io-within-trailing-kept`**：殺手測試從 chmod 改成指向自己的 symlink，在 root 下也走得到「解析不了」那條路。
- 其餘清單維護照分類檔的建議做（逐條在核准頁第 1 節）。

途中出過的錯：
- macOS 沒有 `timeout` 指令。
- zsh 不會拆開變數（`$R ...` 被當成一個檔名），改成 shell 函式。
- `PeersOf` 回傳的是 `N::Peer` 不是 EntityId，第一次編譯失敗。

## 驗證

- 本機測試：net 309/309、io 62/62、orchestration 全過。
- 突變：改過的 18 條全部 killed（核准頁第 4 節）；退役 4 條。
- 證據：主 checkout `build/evidence/v8-arch-gyo2-health-h-close/`。
- 純淨 Code Review（Fable 5.2／high）：High 1、Medium 4、Low 5，全部在測試程式碼，沒有 bug。修了 H1（加上界與 client 收到的比對）、M1（共用 `JoinMatch`）、M2（`NotedRollbacks` 改成繼承）、M3（io 的前提、反例、只在 Windows 跳過）、M4（`SampleOptions`）、L1、L3；L2、L4 只修一部分；L5 是 Engine 面的觀察，不改。逐條見核准頁第 5 節。審查 agent 是唯讀的，報告由卡片存檔。
- 修正後重跑「殺手測試被改過的」突變：net 25/25、rollback 1/1、io 1/1 全部 killed。
- Linux root 分段容器（佇列卡）：`io-within-trailing-kept` 在 `cf3b431d8` 上 killed 1/1，VALID，uid=0。
- L1：`cf3b431d8` 的 linux-x64 被警告閘擋下（GCC 的 `-Wmissing-field-initializers`，`SampleOptions::serverLink` 沒有預設值；Mac 的 clang 不報），補 `= {}`；合併 master 之後 `e5820e599` 三平台綠（run 50492293367）。
