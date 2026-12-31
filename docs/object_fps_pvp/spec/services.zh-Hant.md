# 後端服務

多人遊戲在 Match 以外的部分：登入、房間、分配 Match。傳什麼內容見[Gateway 的協議](../protocol/gateway.zh-Hant.md)。程式在 `games/object_fps_pvp/services/`（Go）。

## 1. 分工

```text
Client ──HTTP──▶ gateway ──▶ identity   登入：裝置 id → 使用者
   │                └──────▶ rooms      房間：建立、加入、準備、開始
   │                            └─────▶ matches   分配：起 Match、簽進場憑證
   │                                       └──起程序──▶ Match（C++）
   └──────────────── UDP 直連 ────────────────────────────▲
```

| 服務 | 做什麼 | 留著什麼 |
|---|---|---|
| gateway | 外部協議的唯一入口：驗 session token、轉給後面的服務 | 無 |
| identity | 裝置 id 換使用者 id、簽 session token | `identity.json` |
| rooms | 房間與準備；開始時向 matches 要 Match | 記憶體 |
| matches | 經 provider 起 Match；簽與重簽 admission token | 執行中的 Match 的金鑰與玩家（記憶體） |

- 遊戲本身只在 Match 裡。Client 拿到位址後直接連 Match，不經過 gateway。
- 單人遊戲不用任何服務。
- 存檔不在服務端：在 Client 的 `save.json`（格式見 `client/Save.hpp`），單人與多人同一份。要改的條件見[遊戲流程框架宣告](../../../games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md)第 8 節。

## 2. 為什麼這樣分

- 身分、房間、分配、進場憑證是分開的責任，遊戲伺服器只做遊戲。Unity Gaming Services、Epic Online Services、PlayFab 也這樣分（依公開文件，沒有對照原始碼）。
- 憑證由後端簽、Match 自己驗，不必回頭問。這是 netcode.io 的 connect token 的做法（lightyear `crates/connection/netcode/src/token.rs`）。GYO 不加密內容，因為連線本身沒有加密，內容也不是秘密。
- 和 Nakama 不同：它把權威的 match 放在後端程序裡。GYO 的 Match 是獨立的 C++ 程序，所以分配要經過 provider。
- provider 是替換點。現在是本機程序（`matches.Local`）；換成機群時只換 provider。

## 3. Match 的生命

1. 房主開始。rooms 向 matches 要一場；連不上時用同一把鍵最多試 3 次，所以最多起一場。
2. provider 從 7800～7899 挑一個空的 port，起 Match 程序。
3. rooms 變成 `started`，成員讀到自己的 `connect` 並連線。
4. 沒有人連著、也沒有保留中的座位，持續 60 秒，Match 結束，port 收回。
5. 之後第一個再問房間的成員得到 410，房間刪掉；再問的人得到 404。
6. 房間從開始起最多留 6 小時，不看 Match 是否還在跑。過了以後不能再重連。

同一個使用者帶有效的 token 再連線時，新的連線取代舊的：

- 場地不收存檔的東西（例：訓練圖）：直接接手原本的角色。
- 場地收存檔的東西：上繳時帶同一個進場編號（同一份存檔的同一局）才接手。編號不同時，原本的角色當作死亡離場，這個使用者算離開這場，新的連線也被關掉。

被取代的 Client 收到 `ClosedByRemote`，不自動重連，否則同一個使用者開著的兩個 Client 會互相頂來頂去。
斷線後座位保留多久，由座位規則的 `hold_seconds` 決定（`sim/SeatRules.hpp`）：0 是不保留，沒寫是保留到這局結束。出貨的 `rules/seat_rules.json` 沒寫。

## 4. 啟動

全部放在一個程序（本機）：

```bash
gyo_object_fps_pvp-services all --gateway 127.0.0.1:7700 --data <資料夾> --match <Match 執行檔> --content assets/object_fps_pvp
```

分開部署時各跑一個子命令：`gateway`、`identity`、`rooms`、`matches`。

| 選項 | 誰用 | 用途 | 預設 |
|---|---|---|---|
| `--gateway` | `all` | Gateway 的位址 | `127.0.0.1:7700` |
| `--listen` | 單一服務 | 自己的位址；分開部署時一定要指定（預設是隨機 port，log 也不印實際的號碼） | `127.0.0.1:0` |
| `--data` | `all`、`identity` | `identity.json` 的資料夾 | 空：只放記憶體 |
| `--identity`、`--rooms` | `gateway` | 後面兩個服務的 URL | 空 |
| `--matches` | `rooms` | matches 的 URL | 空 |
| `--match` | `all`、`matches` | Match 的執行檔；必填 | — |
| `--content` | `all`、`rooms`、`matches` | Match 的內容；rooms 只收裡面有的地圖與隊伍規則。分開部署時兩邊都要給 | 空：不檢查有沒有 |
| `--maps`、`--team-rules` | `all`、`rooms` | 直接指定可選的 id，逗號分隔 | 空：照 `--content` |
| `--capacity` | `all`、`rooms` | 一房的人數 | 4 |
| `--advertise` | `all`、`matches` | 告訴玩家的 Match 位址（IPv4） | `127.0.0.1` |
| `--first-port`、`--last-port` | `all`、`matches` | Match 的 port 範圍 | 7800、7899 |

- gateway 與 identity 分開跑時，session 金鑰放環境變數 `GYO_PVP_SESSION_KEY`（hex），兩邊要相同。`all` 每次自己產生。
- 執行檔由 CMake target `gyo_object_fps_pvp-services` 產生，需要 Go。

## 5. 限制

使用者 2026-11-25 決定現在不考慮資安。TLS、rate limit、防重放、封包的加密與驗證都不做（兩種 token 有簽章）。因此：

- **重放**：同一個網路上看得到 token 的人可以拿去用，並且把本人頂掉；本人的角色可能因此死亡離場。
- **裝置 id 就是憑證**：知道別人的裝置 id 就能登入成那個人。
- **共用金鑰**：gateway 也有能力簽出 session token。要分開時改用非對稱簽章。

其他：

- **直接關視窗的 Match 不結束**：保留中的座位算有人。沒有時限的地圖上，所有人都沒走選單離開時，Match 與 port 一直留著（登記在 `rebuild-batch-plan.zh-Hant.md`）。
- **rooms 重啟**：房間全部消失。已開始的 Match 與連著的人不受影響，但之後斷線的人問房間得到 404，Client 判定這局結束，帶進去的東西拿不回來。
- **matches 重啟**：執行中的 Match 被當成已結束（410），房間刪掉，後果同上。舊 Match 占用的 port 也忘了，會再被挑到。
- **`open` 的房間沒有期限**：成員當掉而沒離開時，房間一直在列表上，直到 rooms 重啟。
- **Client 只收 IPv4 位址**，沒有 DNS：包括 Gateway 的位址與 `--advertise`。服務之間用一般的 URL。
- **port 被別的程式占用**：provider 不先檢查。Match 啟動失敗，那一場連不上；再開始一次，通常又挑到同一個。
- **分開部署的設定不檢查齊不齊**：例如 `rooms` 沒給 `--matches` 也會啟動。
