<!-- batch: v2-tp-holding -->
# 合併前核准：第三人稱持握（`v8-arch-gyo2-tp-holding`）

日期：2026-12-04。分支 `claude/gyo2-tp-holding-22749a`（PR #410，base `gyo2`）。事前宣告：[tp-holding-declaration.zh-Hant.md](tp-holding-declaration.zh-Hant.md)（使用者 2026-12-02 動工前核准「#410 照建議」，P1～P4 都選 A）。紀錄：[dev_log](../../../dev_logs/2026_12_03_gyo2_tp_holding.zh-Hant.md)。

**請你核准的**：第 2 節（和宣告不同的地方）、第 3 節（改了的資料格式與介面）。第 4 節是你 12-04 已經決定的三題，只是寫在這裡備查。

## 1. 判定的結果

| # | 結果 | 證據 |
|---|---|---|
| 1 | 本機 macOS x86_64（Apple clang，preset `test`，head ＝ merge gyo2 `030951fd` 之後）：logic 98／98、world 148／148、client 90／90 | dev_log「純粹再審（`a5db9c14a`）的處置」；主 checkout `build/evidence/gyo2-tp-holding/merge-gyo2-1204-*.log` |
| 2 | A/B（宣告第 6 節，base `7ee818e1`，只拿射釘槍）：動工後 core_pvp、sandbox 兩份結果行都逐位元相同（各 23173 行），`report` 行沒有差異；檢出力：把射釘槍表的 `aim_neutral` 指到 `Pistol_Aim_Down`，報不同。merge #422 之後重做：base 的 sandbox（訓練圖）＝ 現在的 `--team-rules survival --arena pvp_training_v1`，逐位元相同；base 的 core_pvp 也在訓練圖，#422 讓訓練圖有了門與擺放點（`[pvp-map-is-map]`），之後沒有對應的設定，不比 | 主 checkout `build/evidence/gyo2-tp-holding/ab/`、`ab/rereview-1204/` |
| 3 | 相關突變（D184）：第一輪 34／34（一條改指 logic 後 killed）；審查修正後 9／9；merge #421 後 17／17；純粹再審＋merge #422 後 75／75 killed。catalog 共 559 條，每條 `find` 在檔案裡剛好一處 | 主 checkout `build/evidence/gyo2-tp-holding/mutations*.log` |
| 4 | 審查：改判定的檢證（Opus／high）全部「成立」；設計審查（Opus／high）0 blocker；純粹 Code Review（Fable／high）；純粹再審 `a5db9c14a`（Fable／high）0 blocker 5 should 5 nit。處置寫在 dev_log | 主 checkout `build/evidence/gyo2-tp-holding/reviews/`、`build/evidence/v8-arch-gyo2-tp-holding/pure-code-review-a5db9c14a.md` |
| 5 | L1 三平台：審查修正＋merge #421 的 run 47072151976（`11608cdd`）三平台 success（linux-x64、windows-x64、macos-arm64）；純粹再審＋merge #422 的 run 47253249824（`c849653d`，結果見 PR）；之後的 merge gyo2（#426、#423、#414）只有文件| PR #410 |

PR 線合併前的完整突變重跑（D184）：沒有跑。Linux 主機照 `v8-arch-gyo2-linux-hold-1202` 等使用者說可以。

## 2. 和宣告不同的地方

1. **讀內容的順序**：宣告是角色在前；實際是武器 → 角色 → 物品。武器的組要用到武器表（`LoadCharacterRig(root, weapons, error)`）。
2. **Client 與 Match 的比較**（宣告第 5 節：比 Client 的 `ClientCharacters.shapes` 和 Match 的形狀）：`ClientCharacters` 是 `ClientWorld.cpp` 內部的型別，測試拿不到。換成兩條：
   - 換槍的每個階段（收槍前、收槍中、拔槍中、拔完），兩端從自己的狀態推出的組與 change 相同（`[tp-ends-same]`，用輸入驅動）。
   - Client 實際顯示的頭（名字的錨點減去 clearance）每一幀都在 Match 的姿勢上：用一個固定的落後量對齊，差 < 1 mm（`[tp-client-set]`、`[tp-client-lowered]`）。
   - 兩端的姿勢都由同一個 `character::PoseBody` 算。
3. **撿起時「兩端在同一個 tick 換組」沒有直接測**：Client 顯示的是內插的較早時刻，複製來的 `ActiveItem` 和顯示的 tick 不對齊。改成斷言不混、不回頭、最後兩端相同（`[tp-pickup-set]`）。
4. **「兩個片段庫有同名片段、各被一組用」**：出貨的兩個庫沒有同名片段，改成拒絕的案例（指到不存在的模型、片段名和已讀過的相同 → 報錯）。
5. **合成測試的位置**：新檔 `HoldingTests.cpp`，不放 `WorldTests.cpp`。
6. **越界的組不再退回角色自己的組**（審查後拿掉）：`holding` 只由 `HoldingOf` 產生，組由同一張武器表建。越界是程式的錯，`RoleClip` 與 `SetShotSeconds` 用 `GYO_ASSERT`（AGENTS §1-9）。「表沒寫的 role 用角色自己的」照宣告第 3.2 節留著。
7. **merge #422 之後的測試**：`kModes`（core_pvp、sandbox 兩輪）改成只跑出貨的 `survival`；角色摘要的三條斷言跟著原案例從 `ModeTests.cpp` 移到 `ContentTests.cpp`。

## 3. 改了的資料格式與介面

| 對象 | 改前 | 改後 |
|---|---|---|
| `characters/player/animations.animset.json` | version 1 | version 2：`{"version": 2, "clips": {"<role>": <片段> 或 [<片段>, ...]}}`；`idle`、三個 aim 指到拳擊架式；拿掉 `shoot`、`reload`；加 `lowered` |
| `weapons/*/weapon.json` | `body_action` | 拿掉 `body_action`；加 `third_person`（手的 role 的片段表＋`shot_seconds`） |
| `characterDigest` | 片段 | 收片段池、組與每組的開槍跨度（tag `character/4`） |
| `LoadCharacterRig` | `(root, error)` | `(root, weapons, error)` |
| 姿勢 | Match 與 Client 各自組 | `character::PoseBody(rig, locomotion, input, modelSpace)` 兩端共用 |
| `AnimationInput`／`ActionPose` | — | 加 `holding`、`shotClip`；`ActionPose` 加 `lowered` |

## 4. 使用者已決定的三題（2026-12-04，都選 A；HANDOFF `v8-arch-gyo2-tp-holding-dev-log-q3`）

1. **`lowered` 可由武器的表覆寫**：維持現狀。預設是角色那組共用的垂手姿勢，作者可以在武器的表裡覆寫，出貨的兩把槍都不覆寫。設計審查第 1 點以「使用者確認」結案。
2. **持握類型的資料形狀**：#410 照現狀合併。具名持握、`"hold"`、把組攤平成 role 描述表，**移到 `v8-arch-gyo2-hold-type`**。純粹再審的 S2（開槍跨度的資料形狀：每組一個值，或由呼叫者傳入開槍跨度、讓 sim 不知道組的序號）也屬於這一類，同樣**移到 `-hold-type`**，本卡不做。
3. **AK 連射時第三人稱開槍片段從頭重播**（射擊間隔 0.1 s，片段 0.1667 s）：接受，記成已知的視覺問題。步槍動畫到了，作者換 AK 的 `weapon.json` 的 `third_person` 片段，程式不改。

## 5. 之後的事（不在本卡）

- 使用者在場看畫面：拳擊架式、俯仰、`lowered`、連射抽動。
- PR 線合併前的完整突變重跑：等 Linux 主機。
- `v8-arch-gyo2-hold-type`（第 4 節第 2 題）。
- 左手 IK（#363 G3）、拳頭與 `default_weapon`（#397）、AK 的靜止持槍姿勢（使用者在 Blender 做）：宣告第 7 節。
