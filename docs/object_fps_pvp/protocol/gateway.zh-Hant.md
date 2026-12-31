# Gateway 的協議與進場憑證

Client、後端服務、Match 之間傳的東西。服務怎麼分、怎麼啟動、有什麼限制，見[後端服務](../spec/services.zh-Hant.md)。

對照的程式：`games/object_fps_pvp/services/`（Go）、`client/Gateway.hpp`、`match/AdmissionToken.hpp`、`match/AdmissionRefusal.hpp`、`match/PlayerRoster.hpp`（C++）。

## 1. 外部協議 v1（Client → Gateway）

HTTP/1.1＋JSON。Gateway 預設在 `127.0.0.1:7700`。版本是路徑的第一段（`/v1/…`）。

| 請求 | 標頭 | body | 成功的回應 |
|---|---|---|---|
| `POST /v1/session` | — | `{"deviceId","name"}` | `{"userId","name","sessionToken","expiresAt"}` |
| `GET /v1/rooms` | Bearer | — | `{"rooms":[房間摘要]}`，只列 `open`，依 id 排序 |
| `POST /v1/rooms` | Bearer、鍵 | `{"team_rules","map"}` | 房間；建的人自動加入，是房主。原本在別的 `open` 房時自動離開那間 |
| `GET /v1/rooms/{id}` | Bearer | — | 房間 |
| `POST /v1/rooms/{id}/join` | Bearer、鍵 | — | 房間；原本在別的 `open` 房時自動離開那間 |
| `POST /v1/rooms/{id}/ready` | Bearer、鍵 | `{"ready":true}` 或 `false` | 房間 |
| `POST /v1/rooms/{id}/start` | Bearer、鍵 | — | 房間（`starting`）；受理就回，不等 Match |
| `POST /v1/rooms/{id}/leave` | Bearer、鍵 | — | `{"left":true}` |

- Bearer：`Authorization: Bearer <sessionToken>`，24 小時到期。
- 鍵：`Idempotency-Key`，最長 128 bytes。每個操作一把，重試用同一把。成功的結果會原樣再回一次；被拒絕的不記，可以用同一把再試。沒帶鍵時每次都執行。記錄在 rooms 的記憶體，最多 4096 筆；`/v1/session` 不看鍵。
- body 最大 4096 bytes，是一個 JSON 物件，不收未知欄位。表中 body 是「—」的請求不讀 body。
- 回應都有 `Content-Length`。

### 1.1 欄位

- `deviceId`：1～128 個可見 ASCII 字元。它就是憑證，Client 用高熵亂數產生並存好。
- `name`：可省略。服務會整理：空白合併成一個、去掉控制字元與格式字元、最多 32 個 code point。回應的 `name` 是整理後的；空字串表示沒有名字。
- `expiresAt`：Unix 秒。
- `team_rules`：Match 已安裝的隊伍規則 id（`team_rules/team_rules.json`）。
- `map`：Match 已安裝的遠征 id（`expeditions/expeditions.json` 所列檔案裡的 `id`，不是檔名）。
- 兩種 id 都是 `[a-z0-9_]{1,64}`。

### 1.2 房間

- 摘要：`{"id","team_rules","map","players","capacity","state"}`。
- 房間：摘要，加上 `"owner"`、`"members":[{"userId","name","ready"}]`、`"connect"`（有時才有）、`"start_error"`（有時才有）。
- `id` 是 100000～999999 的隨機數字，不和現有的房間重複。

```text
open ──start──▶ starting ──拿到 Match──▶ started ──Match 結束──▶ 房間刪掉（410，之後 404）
  ▲                 │
  └──拿不到 Match───┘   房間帶 start_error，到下一次 start 為止
```

- 只有房主能 `start`，而且所有成員（含房主）都要 `ready`。
- `starting` 期間房間不能變：成員的離開與準備、別人的加入都回 409 `room_starting`。這時成員去建立或加入別的房，也是 409。
- `started` 之後不能加入，也不能改準備（409 `room_started`），可以離開。
- 已經是成員的人再 `join`，任何狀態都回房間現在的樣子（200）。
- 房主離開時，剩下的成員中最早加入的接任；最後一人離開，房間刪掉。
- `starting` 或 `started` 時再 `start`，回房間現在的樣子（200）。
- 看到 `start_error` 之後再開始，要用新的鍵：受理的 `start` 已經被記住，用同一把只會再得到當時的 `starting`。
- `connect` 是 `{"server":"A.B.C.D:P","userId","token"}`，只給 `started` 房間的成員，而且只有呼叫者自己那一份。`token` 是第 3 節的 admission token，寫成 114 個 hex 字元，2 分鐘到期。
- 成員每次 GET `started` 的房間都拿到新簽的 `connect`。所以連線與重連之前，先 GET 一次房間。rooms 連不上 matches 時給上一張，可能已經過期。
- `started` 的房間也能離開；離開後不再是成員，拿不到 `connect`，不能重連。
- 房間的變化用輪詢取得。現在的 Client 每 0.75 秒問一次。

### 1.3 錯誤

錯誤是 `{"error":"<code>"}` 加 HTTP 狀態。碼只說發生了什麼，怎麼處理由 Client 決定。

| 狀態 | 碼 |
|---|---|
| 400 | `invalid_device`、`invalid_room`、`unknown_team_rules`、`unknown_map`、`invalid_ready`、`invalid_idempotency_key` |
| 401 | `no_session`、`invalid_session`、`session_expired` |
| 403 | `not_owner`、`not_member` |
| 404 | `room_not_found`、`unknown_route`、`unsupported_version`（附 `"versions":[1]`） |
| 409 | `room_full`、`room_starting`、`room_started`、`not_all_ready` |
| 410 | `match_ended` |
| 413 | `body_too_large` |
| 500 | `identity_store_failed`、`key_failed`、`encode_failed`、`invalid_name_header` |
| 502 | `service_unavailable`（Gateway 後面的服務連不上） |

- 401 的三種：重新 `POST /v1/session`。
- `invalid_room`：房號不是數字，或建立房間的 body 不對。
- `unknown_route`：沒有這個路徑，或方法不對（不回 405）。
- `start_error` 的值也是錯誤碼：`no_match_available`、`allocation_failed`，或 matches 拒絕時的碼。

## 2. 內部協議 v1（服務之間）

形式和外部相同，路徑是 `/internal/v1/…`。錯誤也是同一個形式。

| 服務 | 請求 |
|---|---|
| identity | `POST /internal/v1/sessions` |
| rooms | `GET`、`POST /internal/v1/rooms`；`GET /internal/v1/rooms/{id}`；`POST …/{id}/join`、`leave`、`ready`、`start` |
| matches | `POST /internal/v1/matches`；`POST /internal/v1/matches/{id}/tickets` |

- `X-GYO-User`：Gateway 驗過的使用者。0 是系統（服務自己）。
- `X-GYO-Name`：那位使用者的名字，base64url、不補 `=`；沒有名字時不帶。
- `Idempotency-Key`：照外部的原樣往後帶。
- 只在內部出現的錯誤碼：401 `no_user`；400 `invalid_allocation`、`invalid_ticket`；403 `not_player`；503 `no_match_available`。
- 內部協議沒有認證，只能綁在 loopback 或私有網路。

matches 的兩個請求：

- 要一場 Match：`{"roomId","team_rules","map","capacity","players":[{"userId","name"}]}` → `{"matchId","tickets":[{"server","userId","token"}]}`。
- 重簽一張：`{"userId"}` → 一張 ticket。Match 已結束回 410 `match_ended`；不是這場的玩家回 403 `not_player`。

## 3. 憑證

兩種都自己帶齊內容，驗的人不必再問別的服務。整數都是 big-endian，簽章是 HMAC-SHA256。

### 3.1 session token（Gateway 驗）

```text
base64url( version u8 = 2 | userId u64 | expiresAt u64 | name ) "." base64url( HMAC )
```

金鑰由 identity 與 gateway 共用。

### 3.2 admission token（Match 驗）

```text
version u8 = 1 | matchId u64 | userId u64 | expiresAt u64 | HMAC [32]      共 57 bytes
```

- 每場 Match 一把金鑰，由 matches 產生。
- 簽章蓋住前面 25 bytes。
- 加欄位就升 `version`；Match 拒絕不認得的版本。
- Go 與 C++ 兩邊用同一份測試資料對照：`services/token/testdata/admission_vectors.txt`。

### 3.3 Match 的拒絕

Match 依這個順序檢查，拒絕時把理由放在網路的 `Refused` detail：`[refusal N] 名稱`。

| N | 名稱 |
|---|---|
| 1 | token length |
| 2 | token version |
| 3 | token signature |
| 4 | token match |
| 5 | token user |
| 6 | token expired |
| 7 | left the match |
| 8 | the match is full |

Client 只讀 N，不讀名稱。新的理由用下一個號碼，用過的號碼不再用。

## 4. 交給 Match 程序的東西

- 命令列：`--port`、`--match-id`、`--capacity`、`--expedition`、`--team-rules`、`--expect-users`、`--idle-seconds`、`--admission-key-stdin`、`--player-names-stdin`；服務有 `--content` 時也傳給 Match。
- 標準輸入第一行：admission 的金鑰（hex）。不放在命令列與環境變數。
- 標準輸入第二行（有玩家時）：`{"players":[{"userId":7,"name":"…"}]}`。名字只用來顯示。
- `--match-id` 與 `--admission-key-stdin` 要一起給；`--player-names-stdin` 要有 `--admission-key-stdin`。兩個都沒給的 Match 不驗 token，供開發時直連。
