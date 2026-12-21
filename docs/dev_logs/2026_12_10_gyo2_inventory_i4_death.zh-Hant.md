<!-- batch: 2026_12_10_gyo2_inventory_i4_death -->
# 2026-12-10 屍體、死亡與離場（`v8-arch-gyo2-inventory-i4-death`）

Owner：Object_FPS_PVP（GYO2 主會話開的 I4-death 任務卡）。分支 `claude/gyo2-inventory-i4-death-277fd2`（開向 `gyo2`，draft PR #476）。模型／檔位：實作 Opus／high（實際 Opus 5.5）；設計審查 Opus／high（general-purpose）；純粹 Code Review Fable／high（`pure-code-reviewer`，prompt 只給 git 範圍）。

## 為什麼

背包 I4 統合（`inventory-i4-integration-declaration.zh-Hant.md`）的 S13（屍體）、S11 的死亡與離場那一半、S12 的「藏」那一半。I4-move（#450）讓樹裡的東西能動；本批決定人死了、人走了，他身上那棵樹去哪裡。使用者在本卡定了：Q1＝A（本批就用角色模型畫屍體）、Q2＝D（`LeaveCorpses` 與漏斗同屬 `ItemMoveSet`）、修訂 6 與更正 1（「如果玩家拒絕重新就等同於死亡，和手動退出一個邏輯」）、Q3＝A（`keep` 在不重生時照字面處理：東西跟人物一起刪）。

## 經過

宣告：[inventory-i4-death-declaration.zh-Hant.md](../architecture/target/v2/inventory-i4-death-declaration.zh-Hant.md)（修訂 1～9）；合併前核准：[inventory-i4-death-merge-approval.zh-Hant.md](../architecture/target/v2/inventory-i4-death-merge-approval.zh-Hant.md)。

- 批次 1（`135bb9fd4`）：`death` 規則第 2 版（`items.on_death`），訓練圖的 `death_training.json`（`corpse`），其餘 `keep`。
- 批次 2（`10ece7133`）：`Corpse`、`LeaveCorpses`（FixedUpdate/PostUpdate，`ItemMoveSet` 內、`MoveItems` 之前）、`ShowPlayers` 對屍體上的件 `Hide`。
- 批次 3（`808605e4c`）：Client 用角色模型與死亡片段畫屍體。
- 3b（修訂 6 核准後，`fe1da81c4`）：手動退出與拒絕重連等同死亡，Main/Update 的新 System `LeaveAsDead`；拿掉 `on_departure`。
- 審查之後（`0535dd95a`、`c811c0d9d`），merge gyo2 `0f86bf595`（`3f4e52d54`）。
- merge gyo2 `ab62079b6`（含 #475 I4-search，`955d749de`；宣告修訂 9）。I4-search 交來的三件：
  - `ShowPlayers` 的屍體一條改用 I4-search 的規則：最外層 holder 是屍體的件，和地上的樹一樣只給 `Revealed` 有它的連線。翻找還不認屍體，實際上仍全藏。
  - `kRulesDigestTag` 兩卡都改成 `rules/12`，本線後合，改成 `rules/13`。
  - `SearchItems` 在 FixedUpdate/Last，死者的翻找在那一步停；`LeaveAsDead` 刪人物時 `Searching`、`Revealed` 跟著刪。本線不用改。
  - 其他衝突：統合宣告 S11 取本線、S12 取 I4-search，本線的統合修訂 7、8 改號成 8、9；`InventoryRulesTests` 兩個案例並列；`PickupTests` 守恆 (f) 合成「容器裡或屍體上、不是自己的樹、沒翻出 → 藏」；`RuleLayerTests` 的 digest 案例加 `shippedSearch`；`mutations.json` 兩邊尾端加的都留（1060 條，id 不重複，每條 find 剛好出現一次）。

## 做了什麼

### 規則與屍體

- `death` 第 2 版：`items.on_death` 必填，`keep` 或 `corpse`；第 1 版不讀；`on_departure`、`on_settle` 等不認得的鍵被拒。進 `rulesDigest`。
- `Corpse{character, user, at, yaw, tick}`：死者腳下的地面（往下找面）、死亡那一刻的 tick。身上沒東西就不生成。
- 轉移只改直屬件的 `ItemIn`（holder 換成屍體、格號不變），容器的內容跟著容器走。死亡與離場共用 `Corpses.cpp` 的 `LeaveOnCorpse`。
- 死亡偵測用狀態（`Dead && lifeTick == now`），不用訊息：Fixed 寫訊息會被 rollback 的 RB-E8 拒絕。

### 離場（修訂 6～8）

| 情況 | 處理 |
|---|---|
| 掉線 | 不變：座位保留到結算 |
| 到結算還沒回來 | 不變：刪除 |
| 成功撤離（`EndRound`） | 不變：交 `CarriedOut` 後刪除 |
| 手動退出（`LeaveMatch`） | 等同死亡：`corpse` 留屍體、`keep` 人物與東西一起刪；`NoteLeft` |
| 新連線帶別的請求（拒絕回來） | 同上；新連線不入座、關掉 |

- 決定的地方（`LeaveOnRequest`、上繳的處理）只把人物記進 `SeatedPlayers::leavingAsDead` 並 `NoteLeft`；`LeaveAsDead`（after `LeaveOnRequest`、`TakeHandIns`、`SeatHandedIn`，before `SettleRounds`）照規則處理。
- 同一 frame 才入座、Query 還看不到的人物留在清單到下一個 frame（修訂 8；直接 `Depart` 會讓同一 frame 生成的件失去 holder）。
- `corpse` 時也停掉換彈，和死亡一致。

### Client

- 屍體在顯示的 tick ≥ `Corpse::tick` 才畫；死者死在**這具屍體的那一次**（顯示的 `lifeTick == Corpse::tick`）時不畫，畫的是玩家本身。死亡片段用 Clamp 取樣，停在最後一格。
- 屍體上的件不畫（第三人稱只畫手上的武器）。

## 設計審查與純粹 Code Review

兩邊都抓到、已改（修訂 8）：

| 指出 | 處理 |
|---|---|
| Client 以 user 為準隱藏屍體：同一個 user 再死時，早先的屍體也消失 | 只隱藏這一次死亡的屍體（`user → lifeTick`）。`ClientTests` `[pvp-i4death-older-corpse]`，突變 `hide-older` |
| 同一 frame 入座又被拒絕的人物走 `Depart`，件失去 holder（修訂 6 以前就有） | 留到下一個 frame。`HandInTests` `[pvp-i4death-seated-refused]`，突變 `seated-refused-lost` |
| 離場沒有停換彈 | 加 `StopReload`。`[pvp-i4death-leave-reload]`，突變 `leave-keeps-reload` |
| `LeaveOnCorpse` 有 template 與 `CorpseAt` 兩段；`FrameMirror` 另記屍體 | 收成一個非 template 函式；`FrameMirror` 用 `Keys<Corpse>` |
| 宣告第 7.2 節承諾的守恆（死亡、手動退出、結算）沒做到；第 7.1 節「離場後畫」沒有案例 | `HandInTests` 加隨機守恆（`keep`、`corpse` 各一組，seed 固定）；`ClientTests` 加「退出的人的屍體畫在原地」 |

沒採用（理由寫在宣告修訂 8 (7)）：死亡改用訊息通知（RB-E8）；拿掉 `ItemMoveSet`（Q2＝D）；拿掉 `Corpse::character`（多角色預留）；屍體的壽命（範圍外）；`leavingAsDead` 改成訊息（清單要跨 frame）；Client 畫面交換拆檔、`PoseCharacters` 改產出「要畫的身體」、`CorpseMatch` 改用 `PlayedMatch`（之後的整理）。接受：離場那一 frame 直屬件多可見一個 frame（宣告第 4.6 節）；遠端畫面屍體出現與人物移除可能差一個 tick（未確認）。

## 驗證（本機 macOS x86_64，`test` preset）

- `ctest -R '^object_fps_pvp\.(logic|world|core_script|client\.[1-4])$'`：7/7 通過（審查修正後、merge gyo2 後各一次）。全部建置會重建 DXC，只建 pvp 的 target。
- 核心 PvP 改前改後（base gyo2 `69ffb7285`，after `3f4e52d54`；數據在主 checkout `build/evidence/gyo2-inventory-i4-death/ab/`）：
  - after vs before：t=1～115 逐位元相同，第一個差異是第一個死亡（`lone t=116`）。
  - (a′) 訓練圖暫時改成 `keep`：三個 arena 整場逐位元相同。
  - (b′) 每個 session 的第一個差異＝第一個死亡那一步。
  - `--report` 只差協議 hash 與 `Corpse`、`LeaveAsDead`、`LeaveCorpses` 的登記。
  - 第一次對 `9d2b548e8` 量時 (b′) 的正規式漏了 `net …` 的 session，一度誤寫「沒有差異」，已改正重跑。
- 突變（D184，只跑相關的；log 在 `build/evidence/gyo2-inventory-i4-death/mutations/`）：批次 1～3 31/31、3b 21/21、`pvp-character-not-shown` 1/1、審查修正後 17/17 killed。
- 合併前的完整重跑（D184 範圍 A，`linux-mutation-declaration.zh-Hant.md` 第 3 節；Linux 主機，`container_run.py`，`docker --context gyo-linux`）：
  - head `1b140189f`、base `0f86bf595`。plan 選出 489 條，其中 `object_fps_pvp` 488 條、`performance_overlay` 1 條。
  - 排除 `pvp-character-not-shown`：它的 `client:*` 基準在 gyo2 上超過 runner 的 300 秒，I4-search 的完整重跑也排除了它。本機用 1800 秒逾時跑過，killed（上一條）。
  - 實際跑 488 條：**488/488 killed，有效**（survived、wrong_failure、stale 都是 0）。
  - 6 段，每段 2.3 CPU、4 GiB。映像 `gyo-linux-toolchain:df-78d82e7e3e43`（g++ 14.2.0、cmake 3.31.6、ninja 1.11.1、Python 3.12.3、go 1.24.13）。
  - 分段從 2026-12-10 17:16 UTC 跑到 19:30 UTC，約 2 小時 14 分；種子另外約 14 分鐘。每條平均：client 99 秒、world 80 秒、logic 44 秒。
  - 為了不和 I4-search 的完整重跑搶 CPU，等它的三段都結束才啟動。
  - 跑完後容器與 volume 已清掉。
  - 證據在主 checkout 的 `build/evidence/gyo2-inventory-i4-death/full/i4-death-full/`（`summary.txt`、各段 log）。排除用的清單是 `full-only.txt`。
- 既有測試改判定的五點：宣告第 6.1 節（實際改到 7 條）。
- merge gyo2 `ab62079b6` 之後（`955d749de`）：
  - 本機：logic 122/122、world 313/313（1 skipped）、client 213/213。
  - 核心 PvP 改前改後（before `ab62079b6`、after `955d749de`；主 checkout `build/evidence/gyo2-inventory-i4-death/ab-merged/`）：
    - 權威 digest 從第一步就不同。原因是 `Corpse` 排在 `RegisterSearch` 之前，`Searching`、`Revealed` 的登記序號從 19、20 移成 20、21，值沒有變（digest 是 hash(序號, 值) 的和，`Registrations.hpp:249-260`）。這是宣告第 6 節第 2 條預先寫的情況，所以改比結果。
    - `on_death = keep` 對 before：拿掉 digest 後，三個 arena 整場逐位元相同。
    - 同一個 binary 的 keep 對 after：每個 session 的第一個差異＝第一個死亡那一步（fall 69、lone 116、net m 225、net c1／c2 231）。
    - after 對 before 拿掉 digest 時，net c1 的行只有 digest，沒有東西可比，腳本顯示 MISMATCH，實際上不是差異；net c1 由上一項確認。
  - 突變（D184 的 merge 後重跑；Linux 主機，`container_run.py`）：
    - 選法：(範圍 A ∩ merge 改到的) 293 條，加上殺它的 `TEST_CASE` 本文被 merge 改到的 4 條（`pvp-i4death-parse-default`、`pvp-loading-no-wait-start`、`pvp-loading-not-shown`、`pvp-loading-not-told`），共 297 條。範圍 A 其餘的沿用上面 488/488 的結果。
    - head `955d749de`、base `969ec95b8`（與 `origin/gyo2` 的 merge-base）：**297/297 killed，有效**。
    - 3 段，每段 4.7 CPU、8 GiB，映像同上。種子 2026-12-10 22:58～23:23 UTC；分段 23:23～01:12 UTC，約 1 小時 49 分。每條平均：client 100 秒、world 63 秒、logic 8 秒。
    - 期間 kernel 卡的 `gyo2-kernel-event-propagation-full-alone` 也在主機上跑，兩邊分 CPU。
    - 02:55 UTC 這台 Mac 換了網路、連不到主機，等待的程序斷線；容器是背景啟動的，不受影響。主機恢復連線後才取回結果，取回後容器與 volume 已清掉。
    - 證據在主 checkout 的 `build/evidence/gyo2-inventory-i4-death/full/i4-death-merge/`，清單在 `full/merge-rerun-all.txt`。
  - L1 三平台：`955d749de` 的 run 48624033661，linux-x64、windows-x64、macos-arm64 與 CI gate 全部通過。
- L1 三平台：`fe1da81c4` 的 run 48556025060 windows-x64 失敗（MSVC C4456：屍體姿勢的 lambda `pose` 遮住內側的 `pose`，警告基準比對不過），linux、macos 通過；改名 `poseOne`（`c811c0d9d`）後 `3f4e52d54` 的 run 48570313435 三平台與 CI gate 都通過（macos-arm64 第一次因 GitHub 的 runner 容量取不到而 cancelled、沒有執行，只重跑失敗的 job 後通過）。
