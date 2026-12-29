# Gateway 的 Client 端交接說明（`v8-product-pvp-gateway` → 遊戲流程框架卡）

> **改名（2026-11-28，`v8-arch-gyo2-interact-door` 第 0 步）**：本文的遊戲流程畫面 `Scene`（`Scenes.hpp`、`SceneChange`、`SceneDirector` 等）已改名為 `Screen`（`Screens.hpp`、`ScreenChange`、`ScreenDirector` 等；對照表見 `docs/architecture/target/v2/interact-door-declaration.zh-Hant.md` 第 7.1 節）。「Scene」改指裝修資料。正文保留當時的寫法，不改寫。

日期：2026-11-25。寫的人：PvP Gateway 移植卡。主會話 2026-11-25 定：Client 改走 Gateway 的房間流程歸之後的遊戲流程框架卡，Gateway 卡做到 Match 端與 Go 服務，並交這份說明。
設計與理由在[事前宣告](gateway-declaration.zh-Hant.md)（D1～D9、第 4 節限制 L1～L10）；這頁只寫 Client 要用的介面與接法。

## 1. 流程（使用者的遊戲流程，宣告 D9）

```text
多人 → 大廳 World（房間列表；建房：模式、地圖）→ 房間 World（成員、準備；房主按開始）
     → 房間變成 starting（全員進開房 loading 頁）→ started，GET 房間拿到自己的 connect → 遊戲 World（prepare 放 NetConnectTarget）
     → 離開或 Match 結束 → 回大廳（存檔由 Match 寫，Client 只讀；2026-12-02 存檔批起存檔在 Client，見第 4 節）
```

- World＝場景：大廳與房間是沒有 net 的 Product（現在的 `LobbyWorld` 就是）；只有遊戲 World 帶 `NetConnectTarget`（#332：`engine/net/NetService.hpp`，準備函式或 `ReplaceRequest` 的 extra 放入；沒有就不連；同目標且連線活著時沿用，換目標就關舊開新）。
- 單人不碰 Gateway，也不帶 `NetConnectTarget`。

## 2. 外部協議 v1（HTTP/1.1＋JSON，Gateway 預設 `127.0.0.1:7700`）

所有回應都有 `Content-Length`。錯誤一律 `{"error":"<code>"}`＋HTTP 狀態；碼只說「發生了什麼」，怎麼處理由 Client 決定。

| 請求 | 標頭 | body | 成功的回應 |
|---|---|---|---|
| `POST /v1/session` | — | `{"deviceId":"<1..128 個可見 ASCII>"}` | `{"userId":7,"sessionToken":"…","expiresAt":<Unix 秒>}` |
| `GET /v1/rooms` | Bearer | — | `{"rooms":[{"id","mode","map","players","capacity","state":"open"}]}`（只列 open） |
| `POST /v1/rooms` | Bearer、Idempotency-Key | `{"mode":"<mode id>","map":"<expedition id>"}`（mode：Match 已安裝的模式，`modes/modes.json`；修訂前是 `coop`／`survival`。map：Match 已安裝的遠征，`expeditions/expeditions.json`；2026-12-03 前是 arena id，現有的 arena 各有一個同 id 的一段遠征） | 房間（建的人自動加入、是房主） |
| `GET /v1/rooms/{id}` | Bearer | — | 房間：`{"id","mode","map","players","capacity","state","owner","members":[{"userId","ready"}],"connect"?,"start_error"?}` |
| `POST /v1/rooms/{id}/join` | Bearer、Idempotency-Key | — | 房間（加入別的房會自動離開原本的 open 房） |
| `POST /v1/rooms/{id}/ready` | Bearer、Idempotency-Key | `{"ready":true\|false}` | 房間 |
| `POST /v1/rooms/{id}/start` | Bearer、Idempotency-Key | — | 房間（`state:"starting"`：受理就回、不等 Match；`connect` 從之後 GET 到的 `started` 房間拿）〔2026-12-16 `v8-arch-gyo2-start-to-loading` 起；之前回 `started`＋`connect`〕 |
| `POST /v1/rooms/{id}/leave` | Bearer、Idempotency-Key | — | `{"left":true}` |
| ~~`GET /v1/saves/me`~~ | Bearer | — | ~~`{"userId","version","body"}`；body 是存檔（從沒寫過是 `null`）~~〔2026-12-02 存檔批撤回 D7：路由已刪，回 404 `unknown_route`〕 |

- `Bearer`＝`Authorization: Bearer <sessionToken>`（24 小時）。`Idempotency-Key`：Client 自己產生（每個操作一把，重試用同一把；最長 128 字元）；同一把鍵的成功結果會原樣再回一次，被拒絕的不記，可以用同一把鍵再試。
- 請求 body 最大 4096 bytes、不收未知欄位。
- `connect`＝`{"server":"A.B.C.D:P","userId":7,"token":"<114 個 hex>"}`。**只有 started 房間的成員、而且只有呼叫者自己的那一份**。token 2 分鐘到期；成員每次 GET started 房間都會拿到新的一張（Match 還在就重簽），所以**建遊戲 World 之前、以及重連之前，先 GET 一次房間**拿新的 connect。
- 房間的 `id` 是 6 位數的隨機數字（100000～999999），不和現有的房間重複（`v8-product-pvp-lobby-screens` Q1-B；之前是隨機起點往上加、最多 15 位）。JSON 裡仍是數字。
- 房間的變化用輪詢 `GET /v1/rooms/{id}`（建議 0.5～1 秒一次）。
- 開始的結果看房間（2026-12-16 起）：`starting` 期間 rooms 在背景向 matches 要 Match；拿到 → `started`；拿不到 → 回 `open`，房間多一個 `start_error`（錯誤碼，如 `no_match_available`、`allocation_failed`），到下一次 `start` 前都在，所有成員都讀得到。`starting`／`started` 的房間再 `start`，回房間現況（200）。
- 錯誤碼（全部）：
  - 401：`no_session`、`invalid_session`、`session_expired`（重新 `POST /v1/session`）；`no_user`（不該從 Gateway 出現）。
  - 400：`invalid_device`（`/v1/session` 的 deviceId 不合）、`invalid_room`（id 不是數字、建房的 body 不合）、`unknown_mode`、`unknown_map`、`invalid_ready`、`invalid_idempotency_key`（超過 128）。
  - 403：`not_owner`、`not_member`。404：`room_not_found`、`unknown_route`、`unsupported_version`（附 `"versions":[1]`）。
  - 409：`room_full`、`room_started`、`room_starting`、`not_all_ready`。410：`match_ended`（Match 已結束，房間刪掉；之後是 404）。413：`body_too_large`。
  - 500：`identity_store_failed`、`save_store_failed`、`key_failed`、`encode_failed`（服務自己壞了）。502：`service_unavailable`（Gateway 後面的服務連不上）。`no_match_available`、`allocation_failed` 自 2026-12-16 起不再是 `start` 的 HTTP 錯誤，改放在房間的 `start_error`（見上）。
- 開始：房主＋**所有成員（含房主）都 ready**。開始後房間不能加入、不在列表。
- started 房間也能 `leave`，但**離開後就拿不到 connect、不能重連**（不再是成員）。Client 進遊戲 World 時不要對房間送 leave；回大廳時再送（或不送：started 房間在 Match 結束後由下一次 GET 刪掉，最遲 6 小時）。

## 3. Client 這邊可以直接用的

| 要做的 | 用什麼 | 在哪 |
|---|---|---|
| 送 HTTP、每幀輪詢 | `GYO::Http` 的 `HttpCall::Start(address, request)`、`Poll()`；放在大廳／房間 World 的 Resource，由 System 輪詢；放棄＝丟掉物件 | `engine/modules/http/include/engine/http/Http.hpp`、`docs/architecture/target/v2/http.zh-Hant.md` |
| JSON | `GYO::Json`（`Parse`、`Writer`） | `engine/modules/json` |
| `"A.B.C.D:P"` → 位址 | `client::ParseMatchAddress` | `games/object_fps_pvp/include/object_fps_pvp/client/Scenes.hpp`（遊戲流程框架第 3 段起；原在 `LobbyWorld.hpp`） |
| token 的 hex → 位元組 | `data::DecodeHex` | `games/object_fps_pvp/include/object_fps_pvp/data/Hex.hpp` |
| 連線目標 | `NetConnectTarget{server, userId, token}` 放進遊戲 World 的 prepare | `engine/modules/net/include/engine/net/NetService.hpp`（#332） |
| 裝置 id 存哪 | 使用者資料夾（`OS::UserDataDirectory`）裡的一個檔；**用高熵亂數產生**（裝置 id 就是憑證，宣告 L7）；同一台 Mac 開兩個 Client 時用不同的檔（例如 `--profile NAME`） | `engine/core/os/include/engine/os/Files.hpp` |

- HTTP 的 `Host` 標頭填 Gateway 的 `A.B.C.D:P`；body 是 JSON 時加 `Content-Type: application/json`（Gateway 不檢查，但照慣例）。
- 只收 IPv4 字面值（沒有 DNS，宣告 L3）。

## 4. Match 端（已做好，Client 不用管，但要知道的行為）

- Match 驗 token：長度、版本、簽章、Match、user、到期。同一 userId 帶有效 token 再連線時（不論從哪個 endpoint：同一個 Product 換新的遊戲 World、或 Client 當掉後重開），**新的頂掉舊的**：新連線接手原本的角色（位置、HP 照舊），舊連線被 Match 關掉（使用者 2026-11-25，`v8-arch-gyo2-direct-connect-and-kick-old`）。被頂掉的那個 Client 會收到斷線（`ClosedByRemote`，和 Match 結束分不出來）：**收到 `ClosedByRemote` 時不要自動重連**，否則同一個使用者開著的兩個 Client 會互相頂來頂去；要重連先 GET 房間（Match 結束時是 410 `match_ended`）。
  - 〔2026-12-02，存檔批 `v8-arch-gyo2-save-loadout`（含 #406 `v8-arch-gyo2-disconnect-keep-seat`）；實作狀態，最終文字在存檔批合併前核准定〕Client 現在會自動重連（`ResumeMatch`），但**只在兩種情形**：遊戲中斷線的理由是 `Timeout`（或上繳一直拿不到收據），而且存檔 `save.json` 有這一局的 `entry`；或程式啟動時存檔有 `entry`。`ClosedByRemote` 與 `Refused` 照上面**仍不自動重連**（回大廳，`entry` 留著，下次啟動時判這局結束了沒有）。重連照這一節：登入（用 `entry` 記的 Gateway）→ `GET /v1/rooms/{room}` 拿新票；410 `match_ended`、404 `room_not_found`、沒有自己的 `connect` → 這局已結束。直連用記的位址。握手用 `entry` 記的 userId。
  - Match 那邊斷線不再刪角色：角色留在原地（輸入歸零、照常被打）、座位保留模式規則表 `seat` 的 `hold_seconds` 秒；同一 userId 用同一個進場編號（`request`）上繳就接回原角色。保留逾時、選單「この対戦を離れる」（`LeaveMatch`）、或同一 userId 用新的編號進來時才離場（物品刪掉）；離場後同一場再連，admission 拒絕「left the match」。設計：[存檔批宣告](../../../docs/architecture/target/v2/save-loadout-declaration.zh-Hant.md)第 6.4、17 節。
- 換段（2026-12-09，安全屋第二期 E2 `v8-product-expedition-legs`；實作狀態）：遠征有下一段時，同一場 Match 會在程序裡換成下一段的 World（世代加一；net 的 `ServerWorldReplaced`），**連線不斷、不用重連、不用重拿票**。每個 Match World 在 Peer 連上時告訴它自己的段（`WorldLeg`：arena、team rule、stage；net 的連線範圍訊息，帶 Match World 的世代）；Client 記著各世代的段（`KnownLegs`，跨 Client World 帶過去），Client World 只加入和自己同一段的 Match World，Match 換到別的段時 Client 在同一條連線上照那一段換遊戲畫面（2026-12-18 `v8-arch-gyo2-world-generation-gate` 修訂 2 換掉 2026-12-17 的 `LegMovesOn`）。Gateway 外部協議不變：房間仍是 `started`、`connect` 不變，Match 結束（410 `match_ended`）照舊。
- 拒絕的理由在網路的 `Refused` detail（`token expired`、`token user`、`the match is full`…）。
- Match 在沒人的狀態持續 60 秒後結束；之後 GET 房間是 410 `match_ended`。
- ~~存檔：玩家連上時 Match 向 saves 讀，離開時寫回。格式 `{"saveVersion":1,"matches":N,"deaths":N,"lastMatch":ID,"lastWrite":"KEY"}`（`games/object_fps_pvp/include/object_fps_pvp/match/PlayerSave.hpp`）：`matches` 是離開過的 Match 數（同一場離開幾次都算一次，斷線重連不會多算），`deaths` 每次離開加上那段的死亡。Client 用 `GET /v1/saves/me` 讀（例：大廳顯示戰績），**只讀不寫**。~~
  - ~~寫入的時機：Match 看到玩家離開才寫。Client 主動關連線時 Match 很快就知道；Client 直接消失（當掉、拔網路）時要等網路的逾時（10 秒）。所以剛回大廳時讀到的可能還是舊的；要顯示最新戰績就過幾秒再讀一次，或比 `version`。~~
  - ~~讀到不認得的 `saveVersion`（比 1 新）：這個 Client 太舊，照「版本不合」處理（提示更新），不要嘗試解讀。~~
- 存檔（2026-12-02，存檔批撤回 Gateway 宣告 D7，`v8-arch-gyo2-save-loadout-rules`；實作狀態）：saves 服務、`GET /v1/saves/me`、Match 的存檔讀寫都已拿掉（上面劃掉的是當時的寫法）。存檔在 Client 的 `<資料目錄>/save.json`（身上、倉庫、戰績 `record{games, deaths}`、進行中那一局的 `entry`），大廳的戰績讀它。聯機時「身上」經 net 的 Client 訊息交給 Match，這局結束時 Match 回傳結果、Client 寫。

## 5. 本機跑起來

```bash
build/target/_services/object_fps_pvp/bin/gyo_object_fps_pvp-services all --gateway 127.0.0.1:7700 --data <建置輸出下的資料夾> --match build/target/object_fps_pvp/bin/gyo_object_fps_pvp-match --content assets/object_fps_pvp
```

- 服務的執行檔由 `cmake --build <build> --target gyo_object_fps_pvp-services` 產生（要 Go）。
- `--content` 讓房間只收 Match 有的地圖（content 的遠征 id，`expeditions/expeditions.json` 列的檔裡的 `id`；檔名不是 id）。matches 起 Match 時帶 `--expedition <房間的 map>`（2026-12-03 前是 `--arena`）。
- Match 由 matches 服務起在 7800～7899（`--first-port`／`--last-port`），advertise 預設 127.0.0.1（跨機時給 `--advertise`）。
- 一行一行試：`curl -s -X POST localhost:7700/v1/session -d '{"deviceId":"x"}'`，再帶 `Authorization: Bearer …` 建房、ready、start、GET 房間。

## 6. 還沒做的（框架卡的範圍或之後）

- 〔遊戲流程框架第 3 段做了〕大廳與房間的 UI、錯誤的顯示（`client/Gateway.hpp`、`src/client/LobbyScene.cpp`、`RoomScene.cpp`）；Client 帶 token 經 Gateway 連上真的 Match 的端到端測試（CTest `object_fps_pvp.gateway_client`，label network：服務、真的 Match、Client 建房→準備→開始→對戰→撤退→讀到存檔）。
- 完成條件的實機部分：這台 Mac 兩個 Client 經 Gateway 建房、加入、準備、開始、連上同一個 Match 對戰；撤離後存檔寫回、下次讀得到。
- 快速配對、推送（取代輪詢）、商人、任務、合作／生存的規則與結算。
