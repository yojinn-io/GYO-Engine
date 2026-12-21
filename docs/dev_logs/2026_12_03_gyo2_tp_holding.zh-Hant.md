<!-- batch: 2026_12_03_gyo2_tp_holding -->
# 2026-12-03 第三人稱持握（`v8-arch-gyo2-tp-holding`）

Owner：「任務卡」第三人稱持握批（GYO2 重建主會話開出，HANDOFF `v8-arch-gyo2-tp-holding-card`）。分支 `claude/gyo2-tp-holding-22749a`（PR #410，開向 `gyo2`，draft）。作者 Opus 5.5／high。宣告：[tp-holding-declaration.zh-Hant.md](../architecture/target/v2/tp-holding-declaration.zh-Hant.md)。

## 前提

1. 宣告核准：使用者 2026-12-02「#410 照建議」（P1～P4 都選 A），烘的腳本不進 repo（「不需要，直接給我修改好的fbx就可以。不要污染repo」）。
2. #384 換槍合併進 `gyo2`（`cdd3402e`）後，一般 merge 進本分支（`7ee818e1`，不 rebase、不 force push）。對照第 9.3 節第 2 條：`ActiveItem`、`HeldChange`、`AnimationInput` 的四個時刻和第 3.3 節的意思相同，不停。
3. Linux 主機照 `v8-arch-gyo2-linux-hold-1202` 沒有用（使用者「我在外面，通知需要使用Linux的任務卡，先等等。」）。

## 做了什麼

照宣告第 3 節。

- **資料（第 3.1 節）**
  - `characters/player/animations.animset.json` 升 version 2：`{"version": 2, "clips": {"<role>": <片段> 或 [<片段>, ...]}}`，片段是 `{model_asset_id, clip}`。`idle`、`aim_up`、`aim_neutral`、`aim_down` 指到拳擊架式 FBX；`shoot`、`reload` 拿掉（角色自己的組不開槍）；加 `lowered`（UAL1 `Idle_Loop`）。
  - 兩把槍的 `weapon.json`：拿掉 `body_action`（P2＝A），加 `third_person`（UAL1 的六段 `Pistol_*`，`shot_seconds` 0.1666667）。
  - `sim/ClipTable.hpp`（新檔）放 `ClipRef`、`RoleClips`、`ThirdPersonTable`。原本想放在 `PlayerAnimation.hpp`，但 `CombatRules → WeaponRules → PlayerAnimation` 會互相 include，所以拆成獨立的標頭。片段表的 JSON 讀法 `ReadRoleClips`（`src/sim/RoleClipsJson.hpp`）由 animset 與 `third_person` 共用。
- **載入（第 3.2 節）**：`CharacterRig` 的 `clips` 改成片段池，加 `sets`。`sets[0]` 是角色自己的組，`sets[w + 1]` 是武器 w 的表，表沒寫的 role 回到 `sets[0]`。
  - `ClipPool` 以（模型 id、片段名）為鍵：每個片段庫只讀一次，每段片段只 retarget 一次。
  - 武器表只能給「手的 role」：`idle`、三個 aim、`lowered`、`shoot`、`reload`、`hit`、`hit_head`。
  - 每把武器合起來要有 `shoot`；有彈匣的要有 `reload`。錯誤訊息前面加 `weapons/<檔>: `。
  - `RoleClip(rig, holding, role, pick)` 取片段。`AnimationRules::setShotSeconds` 是每一組的開槍跨度。
  - `characterDigest` 升 `character/4`，收片段池與組。
- **過渡（第 3.3 節）**：`AnimationInput` 與 `ActionPose` 加 `holding`、`shotClip`；`ActionPose` 另加 `lowered`。
  - `lowered`：收槍時 0 → 1，拔槍時 1 → 0。兩者重疊時看收槍，死亡時是 0。
  - 開槍的跨度照組（`setShotSeconds`），沒有的組用 `shotSeconds`。
- **合成（第 3.4 節）**：`ComposeBody` 的分工：
  - 死亡、跳、蹲、走、跑用角色自己的組。
  - `idle`、aim、`lowered`、受擊用手上那一組。
  - `lowered` 只混上半身。動作量照原本的疊法。
  - 開槍或換彈時，若手上的組沒有對應的片段，就用 idle 的動作量。
- **Match 與 Client 同一組輸入（第 3.5 節）**：`HeldChangeOf(ActiveItem, 手上武器的最終規則)` 與 `HoldingOf(武器序號)` 放在 `PvpWorld`，兩端都用它們。
  - `JudgeShots`、`AnimatePlayers` 改用它們；`Wielded` 加 `weapon` 序號。
  - Client 的 `PoseCharacters` 用 `HeldView` 的 `change` 與 `weapon`。第一人稱照舊。
- **讀內容的順序**：`LoadGameContent` 改成先讀武器，再讀角色（`LoadCharacterRig(root, error, weapons)`），最後讀物品。宣告的順序是角色在前；但組要用到武器表，所以改了順序（實作偏離）。
- **文件**：`docs/object_fps_pvp/assets.zh-Hant.md` 的樹；`LICENSES/SOURCES.zh-Hant.md` 加拳擊架式一列；程式頭的契約註解。

## 拳擊架式 FBX（第 3.6 節）

- 腳本、`.blend` 與紀錄放在主 checkout 的 `build/art-source/object_fps_pvp/characters/player/boxing_guard/version01/`（不進 repo）。Blender 4.5.8 LTS headless。輸入是 UAL1 `21b32d91…`，輸出是 `a3b4d15f030e7a95534bec0d0f1b0a420301043218dd371818e28a3dd4bd14e3`。
- 烘了三次，前兩次都被 probe 抓到（`build/evidence/gyo2-tp-holding/bake/`）：
  1. 全部是 T-pose。原因：Blender 4.4 起，指定 action 後還要指定 `action_slot`，否則取樣得到 rest。修法是指定 slot，並加 assert：取樣的姿勢一定要和 rest 不同。
  2. 引擎讀到的骨架 rest 不對，結果是手臂水平。原因有兩個：
     - Blender 的 FBX 匯出把「匯出當下的姿勢」寫成節點的 Lcl 值。引擎把 Lcl 當 rest，也就是 retarget 的參考。
     - 單位：UAL1 的 `UnitScaleFactor` 是 100。用 `FBX_SCALE_NONE` 匯出時寫成 1，Armature 的縮放變成 100。

     修法：匯出前清掉 action、把姿勢歸零（rest），並改用 `FBX_SCALE_UNITS`。修好後，兩個檔前 8 個節點的 rest 逐一相同。
- probe（照宣告第 3.6 節，用遊戲的載入路徑 `FbxLoader → BindByName → Retarget` 到 `Player_V20`）：
  1. `Boxing_Aim_Neutral` 與 `Punch_Jab` 第 0 幀，上半身最大差 0.000001 m（≤ 1 mm）。
  2. `Boxing_Idle_Loop` 與 `Idle_Loop` 長度都是 2.5 s；在 0、¼、½、¾ 處，下半身最大差 0.000002 m。
  3. `Head` 的上下位移，和手槍組同向：上 13.40°、下 17.42°（內積 > 0）。Blender 端量到 14～17°。
- probe 的程式 `BakeProbe.cpp` 和輸出放 `bake/`，不進 repo（宣告：這三條只確認這一次烘得對不對）。
- 第一版 FBX（`fa189a8b…`，T-pose）沒有交給使用者。現在這一份 `a3b4d15f…` 用 SendUserFile 交付。

## 測試

照宣告第 5 節。

- **讀檔**（`object_fps_pvp.logic`）：
  - `third_person` 讀得進來：一個片段、片段陣列、`shot_seconds`。
  - 錯誤 12 種：不認得的 role、空陣列、型別、`shot_seconds` 是 0／負數／非數字、`clips` 不是物件，等等。
  - `ParseAnimationSet` 的讀檔與拒絕。
  - 過渡權重：
    - 收槍：中段、結束前一刻 > 0.99、開始前 0。
    - 拔槍：開始 1、中段 0.5、結束後 0。
    - 收拔重疊時看收槍；死亡時 0。
    - `hideStart == hideEnd` 時看拔槍。
  - 開槍跨度照組。
- **載入、合成**（`world/HoldingTests.cpp`，新檔，出貨內容＋臨時資料夾）：
  - 出貨的組：射釘槍與 AK 共用同一批池序號；池有 21 段（角色 15 段＋手槍 6 段），每段都屬於某一組；Nailer 的 `shot_seconds`。
  - 合成：
    - 組有被用到：頭的位置差 > 1 cm。
    - 超出表的組用角色自己的。
    - `lowered = 1`：上半身等於垂手第 0 幀，下半身不變；`lowered = 0.5` 介於兩者之間。
    - 垂手時受擊照樣疊上。
    - 沒有 `shoot` 的組用 idle。
  - `shotClip` 取模、表沒寫的 role 回到角色的組。
  - 拒絕：不能覆寫的 role 8 個、不認得的 role、沒有 `shoot`、沒有 `reload`、片段不存在、模型不存在。錯誤都要寫出武器檔名。
  - animset：少 role、不認得的 role、version 1 都是錯誤。
  - 摘要：catalog 多一個沒有任何組用到的模型時，摘要不變。
- **摘要**（`ModeTests` 的摘要案例）：改一組的片段、組的數目、一組的開槍跨度，`characterDigest` 都會變。
- **Match 判命中跟著組走**（`SwitchTests`，兩個模式）：
  - 射線由測試從 Match 的形狀算出來：穿過「拿射釘槍時的頭」，不碰「空手時任何形狀」。拿槍的 Match 記成 `Head`，空手的 Match 沒打中玩家。
  - 換槍途中（收槍快結束、垂手約 0.9）：射線穿過垂手時的頭、不碰穩定姿勢的任何形狀，Match 記成 `Head`。
  - 垂手與穩定姿勢的頭只差約 1.9 cm（頭的半徑 18.4 cm；手槍瞄準和 `Idle_Loop` 的頭位置相近），所以這條用 65×65 的網格、3 mm 的邊距找射線。
- **Match 與 Client 一致**：
  - 收槍前、收槍中、拔槍中、拔完：Match 與另一個 Client 交給姿勢的輸入（`HeldChangeOf`、`HoldingOf`）逐欄相同（`[tp-ends-same]`）。
  - 空手 → 撿起射釘槍（`PickupTests`）：兩端都從角色自己的組換成射釘槍的組；另一個 Client 只會看到這兩組其中之一，換了就不會回頭（`[tp-pickup-set]`）。宣告寫的「兩端在同一個 tick 換組」沒有直接測（偏離）：Client 顯示的是內插的較早時刻，複製來的 `ActiveItem` 和顯示的 tick 不對齊，這條只斷言不混、不回頭、最後兩端相同。
  - Client 實際的姿勢：對手拔槍時，名字的錨點（取自 Client 合成的頭）降下 > 3 mm，拔完回到原位（< 1 mm）（`[tp-client-lowered]`）。站著不動時 idle 會呼吸，頭本身也會動，所以在 idle 週期的整數倍（整數個 step）同相位比較。
- **偏離宣告的地方**：
  - 宣告要比 Client 的 `ClientCharacters.shapes` 和 Match 的形狀。`ClientCharacters` 是 `ClientWorld.cpp` 內部的型別，測試拿不到，所以換成上面兩條：輸入相同（宣告的退路），以及錨點跟著垂手動（Client 實際的姿勢）。
  - 動工前量到：`lowered` 0 與 1 的頭差約 2 cm，大於容許差 1 mm 的 10 倍。
  - 「兩個片段庫有同名片段、各被一組用」：出貨的兩個庫沒有同名片段，所以改成拒絕的案例。指到不存在的模型、片段名卻和已經讀過的相同（`Idle_Loop`），還是要報錯。這只有在池的鍵包含模型 id 時才成立，突變 `pvp-tp-pool-key-clip-only` 由它殺掉。
  - 合成測試放在新的 `HoldingTests.cpp`，不放 `WorldTests.cpp:568` 附近。
- **結果**（Mac，Apple clang，`test` preset，`build/evidence/gyo2-tp-holding/head-*.log`）：logic 98／98、world 147／147、client 86／86。gcc-14、MSVC 交給 L1。

## A/B（第 6 節，`build/evidence/gyo2-tp-holding/ab/`）

- base：`7ee818e1`（`gyo2` `cdd3402e` 已 merge，本批動工前），在主 checkout `build/evidence/gyo2-tp-holding/ab/trees/` 的 detached 工作樹建置。head：本批的工作樹。
- 比法：`compare.py`。`report` 以外的每一行都要逐位元相同，包括 `res`、`rest`（authority digest）、`input` 等；`report` 行另外列差異。
- 結果：core_pvp、sandbox 都 SAME（各 23173 行），`report` 行沒有差異。
  - 宣告列的「允許不同」（`characterDigest`、拿掉 `body_action` 的 `rulesDigest`、protocol hash、`DatasetReport`）實際上都沒有出現在 core script 的輸出裡。
  - `characterDigest` 只在 Client 與 Match 交換 `MatchInfo` 時比對，不在輸出裡。
- 檢出力：把射釘槍表的 `aim_neutral` 暫時指到 `Pistol_Aim_Down` → 報 DIFFERENT（從 `t=109` 起 6344 行，`compare-detect.txt`），之後資料已還原。

## 突變（D184）

- 新加 18 條 `pvp-tp-*`：宣告第 9.5 節的 16 條，加上兩條：
  - `pvp-tp-digest-no-set-shot-seconds`：摘要不收開槍跨度。
  - `pvp-tp-animset-role-optional`：animset 可以少 role。
- 既有的：
  - `find` 在改動範圍：`pvp-gait-not-judged`。
  - 殺它的測試被改到：角色載入、上半身、角色摘要、武器讀檔、`pvp-ws-active-not-sent`。
- 第一輪 34 條：33 killed（`mutations.log`）。`pvp-tp-shot-seconds-unread` 存活：條目指到 world 的出貨測試，出貨的 Nailer 的 `shot_seconds` 和 presentation 的相同，分不出來。真正檢查讀檔的是 logic 的 `[pvp-weapon-third-person-shot-seconds]`，所以把條目改指 logic。
- `lowered` 的判斷原本有一條 `*end > *start`。後面的 `now >= start && now < end` 已經排除這種情況，所以拿掉。
- 第二輪（`mutations-run2.log`）：改過的這條，以及殺它的測試被改到的兩條（`pvp-tp-lowered-swapped`、`pvp-tp-lowered-draw-first`）：3／3 killed。合計 34／34。
- PR 線合併前的完整重跑沒有跑（要用 Linux 主機，等使用者說可以）。

## 改判定的檢證（第 9.4 節）

檢證者 Opus／high（不是實作者，`build/evidence/gyo2-tp-holding/reviews/verifier.md`）：第 9.4 節的每一列、A/B、probe、測試與突變的數字都「成立」；沒有漏報被改的既有斷言。指出的措辭問題已改（角色載入那一列、撿起那條的偏離）。另外提醒：`base-client.log` 是 base 的程式讀到新資料的無效執行，不當證據。

| 項目 | 改了什麼 | 守的性質與誰接著守 |
|---|---|---|
| `WorldTests` 角色載入 | 只改標題（「sixteen clips」→「its clips」；原本就沒有斷言段數）；段數、組數由 `HoldingTests` 的 `[tp-sets-count]`、`[tp-own-set]`、`[tp-pool-shared]` 守 | 角色讀得進來、形狀 7 個、頭的高度、蹲下頭變低：不變 |
| `WorldTests` 上半身跟著瞄準 | 開槍的那一段加 `holding = 1`（射釘槍的組） | 角色自己的組沒有 `shoot`（宣告第 3.1 節），開槍片段只在武器的組裡。改的是輸入，期望（開槍時上半身動、瞄準留著）不變 |
| `ModeTests` 摘要 | 片段的對象換成片段池；多三條（組、組的數目、開槍跨度） | 「片段變，摘要就變」仍守住，範圍更大 |
| #384 的「換槍不影響 Match 的姿勢」 | 改成「影響」 | 使用者的 Q1。由「換槍途中 Match 判命中」守。沒有既有測試直接斷言舊的說法 |
| `InventoryRulesTests` 的 `body_action` | 欄位拿掉，相關檢查刪除 | 欄位不存在了；選哪段片段由 `third_person` 的讀檔測試守 |

## 審查後的處置

三份報告在 `build/evidence/gyo2-tp-holding/reviews/`：
- `verifier.md`：改判定的檢證，Opus／high。
- `pure-review.md`：純粹 Code Review，Fable 5.2／high，只給 git 範圍。
- `design-review.md`：設計審查，Opus／high。

設計審查沒有 blocker。

### 改了（都是拿掉東西，在宣告範圍內）

- `LoadCharacterRig` 的 `weapons = {}` 預設值拿掉。
  - 預設值讓「忘了傳武器表」也能編譯，結果是每把武器都沒有自己的組。
  - 呼叫的地方只有 `PvpWorld` 與測試，都改成明寫。
- `RoleClip` 的越界退路（`holding` 超過組數就退回角色自己的組）拿掉，守它的 `[tp-compose-fallback]` 也拿掉。
  - `holding` 只會由 `HoldingOf` 產生，組由同一張武器表建，不會越界。
  - 留著退路，等於替寫錯的呼叫者遮掩錯誤（AGENTS §3「誤用不加守衛」）。
  - 「表裡沒給的 role 用角色自己的」這條退路照留，它是宣告第 3.2 節的規則。
- `setShotSeconds` 改成和 `sets` 在同一個迴圈裡建，兩個表的長度一定相同。
  - `ResolveActions` 只留一種情況：規則沒有組（`setShotSeconds` 空）時用 `shotSeconds`。
  - `AnimationTests` 的「越界用 presentation 的」改成「沒有組用 presentation 的」。
- `ComposeBody` 的 `own`／`held` 兩個 lambda 合成一個：武器的組沒給的 role，`RoleClip` 本來就會退回角色自己的。
- Client 的接線改成直接比 Client 和 Match 的頭。
  - 原本的 `[tp-client-lowered]` 只量名字有沒有往下，沒有比「和 Match 的姿勢相同」。
  - SwitchTests 原本的 `[tp-ends-same]` 在測試裡另外組了一次 `holding`／`change`，等於拿測試的組裝去比測試的組裝；這條拿掉。
  - 新的 Client 測試拿 Client 的頭（名字減去 clearance）和 Match 同一段時間的頭比，差距在 1 mm 內：
    - 拿著武器站著：是武器的組（`[tp-client-set]`），離角色自己的組 5 mm 以上。
    - 取出武器的每一幀：是 Match 帶著換槍的姿勢，途中頭往下超過 3 mm（`[tp-client-lowered]`）。
    - 取出之後：回到原來的姿勢。
  - 新加突變 `pvp-tp-client-pose-own-set`：Client 用角色自己的組。
- 新加突變 `pvp-tp-set-shot-seconds-ignored`：開槍跨度不看組，只用 presentation 的。
- nit：
  - `ComposeBody` 的 lambda 叫 `clipFor`（不和 `sample` 的參數 `clip` 同名）。
  - `RoleClipsJson.hpp` 改 include `ClipTable.hpp`。
  - `kWeaponRoles` 用 CTAD。
  - SwitchTests 的參數 `kMargin` 改叫 `margin`。

### 照宣告留著（審查提了，但宣告已核准）

- `holding` 用「武器序號 + 1」的位置索引：宣告第 3.2 節。越界退路拿掉之後，不會再靜默退回。
- `shotClip` 與多片段陣列現在沒有出貨資料寫進去：宣告留給 #397（怪物與多段片段）。
- 武器的組是稀疏的（只給手上的 role），以及 `setShotSeconds` 放在 `AnimationRules`：宣告第 3.1、3.2 節。

### 交使用者決定

1. 設計審查第 1 點：`lowered` 能被武器的表覆蓋，和 Q1「所有武器共用同一個中間姿勢」衝突。
   - 這是已核准宣告（第 3.1 節的 role 清單含 `lowered`）的內容，所以沒有自己改。
   - 選項 A：照現狀（武器可以給自己的放下姿勢，出貨資料都沒給）。
   - 選項 B：從武器能給的 role 拿掉 `lowered`（讀檔時拒絕）。
2. 純粹 Code Review 的結構建議：具名的持握類型（hold type）取代「每把武器一張表」、把組攤平成 role 描述表。這會改宣告第 3.1、3.2 節的資料形狀，要開新的批次才能做。
3. 純粹 Code Review 指出：AK 的射擊間隔 0.1 s，但第三人稱開槍片段的跨度是 0.1666667 s，連射時片段會被下一發重新開始。這是資料的取捨，不是程式的錯。

### 處置後的驗證（Mac）

- 測試：logic 98／98、world 146／146（拿掉 `[tp-ends-same]`，少一條）、client 86／86。log 在 `build/evidence/gyo2-tp-holding/review-fix-{logic,world,client}.log`。
- 突變（`mutations-run3.log`）：9／9 killed。
  - 新加的兩條：`pvp-tp-client-pose-own-set`、`pvp-tp-set-shot-seconds-ignored`。
  - `find` 改了的：`pvp-tp-role-no-fallback`。
  - 殺它的測試被改到的：`pvp-tp-client-pose-no-change`、`pvp-tp-lowered-unweighted`、`pvp-tp-lowered-legs`。
  - `find` 在改動附近的：`pvp-tp-shot-first-clip`、`pvp-tp-walk-allowed`、`pvp-tp-digest-no-set-shot-seconds`。
- `pvp-tp-*` 共 20 條。PR 線合併前的完整重跑仍等 Linux。

### 合併 #421（gyo2 `49de83e5`）

- 衝突只有 `mutations.json`：兩邊都在尾端加條目。逐條三方合併：
  - 沒有同一條兩邊都改的。
  - 本線拿掉的 `pvp-body-action-unchecked` 維持拿掉。
  - 合併後 559 條，每條的 `find` 在檔案裡剛好一處。
- 合併後 client 的 `[tp-client-lowered]` 以 1.006 mm 超過 1 mm。原因在測試的設計：
  - Client 顯示的是兩步之間的時刻（內插時間線），Match 的頭只在整數步取樣。
  - 取出武器的途中，頭一步大約走 2 mm，光是半步的差就接近 1 mm。合併只是讓它剛好越線。
  - 改成量「到相鄰兩步之間的線段」的距離，Match 的頭當作在兩步之間直線移動。改後 worst 0.59 mm，頭往下 19.3 mm。
- 測試（Mac）：logic 98／98、world 152／152、client 89／89。log 在 `build/evidence/gyo2-tp-holding/merge421-{logic,world,client}.log`。
- 重疊範圍的突變（`mutations-merge421.log`）：17／17 killed。
  - 本線在兩邊都改的檔案（`PvpWorld.cpp`、`ClientWorld.cpp`）裡的 5 條：`pvp-tp-judge-own-set`、`pvp-tp-judge-no-change`、`pvp-tp-client-pose-no-change`、`pvp-tp-client-pose-own-set`、`pvp-tp-holding-off-by-one`。
  - #421 在同樣兩個檔案裡的 4 條：`pvp-exp-room-leg-own-mode`、`pvp-exp-offers-ignores-plays`、`pvp-exp-mode-unoffered`、`pvp-exp-mode-skipped`。
  - #421 由 `ClientTests.cpp`（兩邊都改）殺的 8 條：`pvp-exp-solo-*` 4 條、`pvp-exp-lobby-*` 2 條、`pvp-exp-room-name-not-shown`、`pvp-exp-room-map-is-expedition`。

## 純粹再審（`a5db9c14a`）的處置

報告：主 checkout `build/evidence/v8-arch-gyo2-tp-holding/pure-code-review-a5db9c14a.md`（Fable／high，只給 git 範圍）。0 blocker、5 should、5 nit。主會話的指示：逐條判斷修或不修、寫理由；S2 若要改資料形狀，屬於「持握類型」那一類，先回報、不自己做。

| 條目 | 處置 | 理由 |
|---|---|---|
| S1 `holding` 的前置條件兩處不一致 | 改 | `RoleClip` 與新的 `SetShotSeconds` 都用 `GYO_ASSERT(holding < size)`（先例：`BuildWorld` 的索引）。`ResolveActions` 的 `empty()` 分支拿掉：產品一定會填 `setShotSeconds`，空表只有測試會走到。`AnimationTests` 的 `Rules()` 改成給三組，「沒有組用 presentation 的」那段拿掉 |
| S2 `setShotSeconds` 與 `sets` 是平行陣列 | 不改，移到 `v8-arch-gyo2-hold-type` | 替代做法（每組一個 struct，或由呼叫者傳入開槍跨度、sim 不知道組的序號）會改宣告第 3.1、3.2 節的資料形狀，和使用者 12-04 第 2 題（具名持握、組攤平成 role 描述表）是同一件事。已回報主會話 |
| S3 Client 測試抄了一份姿勢流程 | 改 | 產品抽出 `character::PoseBody(rig, locomotion, input, modelSpace)`，`JudgeShots` 與 `PoseCharacters` 都呼叫它。測試的 `ShapesOf`、`InHand`、`HeldPoseOf`、`HeadOf` 搬到 `WorldTestSupport.hpp` 共用；`ShapesOf` 用 `FinalWeaponRules` 與 `HeldChangeOf`，和兩端相同 |
| S4 刪掉的測試涵蓋的狀態轉移沒人接手 | 改 | 照審查的第二個替代做法，把 `SwitchTests` 的各階段比對放回來（輸入驅動、收槍前／收槍中／拔槍中／拔完、收完時從射釘槍的組換成 AK 的組），用共用的 `HeldPoseOf`。原本想在每個階段順便比兩端的頭，但 world 測試的 Client 沒有 `PlayerMotion`（Client 的 locomotion 在呈現層），所以頭只在 ClientTests 比 |
| S5 寫死的數字、單位混用 | 改 | 每秒的步數由 `kStep` 算（`kPerSecond`）；門檻有名字（`kSame` 1 mm、`kOtherSet` 5 mm、`kLowered` 3 mm）並寫依據；迴圈以 Match 的 tick 為單位（`watch(until)`）；拿掉「往未來多看 2 tick」，改成在 0～1 秒裡找一個對所有幀都成立的落後量，每幀只比落後量前後各一步的線段 |
| N1 `lowest` 名不副實 | 改 | 改叫 `lowered` |
| N2 找不到頭時回傳零向量 | 改 | `HeadOf` 找不到就 `FAIL` |
| N3 include 的順序 | 改 | `<limits>` 放回字母順序 |
| N4 `LoadCharacterRig` 參數順序 | 改 | 改成 `(root, weapons, error)`，`error` 放最後，和 `ParseAnimationSet` 等同組 |
| N5 同一個查詢兩條路 | 改 | `clipFor`（一定有）與 `clipIfAny`（可為空）兩個具名 lambda |

S2 以外的處置都不改資料格式、wire、規則。

### 測試的兩個坑

- doctest 的 `INFO` 是延遲求值。`INFO` 裡呼叫了內含 `REQUIRE` 的 `ShapesOf`；`REQUIRE` 失敗、doctest 印 context 時再呼叫一次，又失敗，在 reporter 的 mutex 上死鎖（world 測試 900 s 逾時；`sample` 看到 `log_contexts → stringify → ShapesOf → log_assert → mutex`）。改成先算成變數再 `INFO`，兩個新測試都改了。
- Client 測試原本 `REQUIRE(TickOf(match) > 2 * kPerSecond)`，實際只有 127（> 128 不成立）。改成先走到「落後量最多一秒時前後還有一步」為止。

### 驗證（Mac，`merge gyo2` 之後）

- 新的 Client 測試：落後量 3 步，每幀最差 0.33 mm（< 1 mm）；站著時離武器的組 0.0007 mm、離角色自己的組 186 mm；拔槍途中頭往下 21 mm；拔完回到原位。
- 測試：logic 98／98、world 148／148、client 90／90。log 在主 checkout `build/evidence/gyo2-tp-holding/merge-gyo2-1204-{logic,world,client}.log`。
- 突變：見下一節。

## 合併 #422（gyo2 `030951fd`）

- 一般 merge（不 rebase）。衝突 4 檔：
  - `PvpWorld.cpp`：讀內容那一行，名字照本線的 `LoadItems`（武器已在角色之前讀），註解照 #422 的「kinds」。
  - `tests/object_fps_pvp/CMakeLists.txt`：#422 的清單（`RuleLayerTests`、`ContentTests`，沒有 `ModeTests`、`GameplaySetTests`）加本線的 `HoldingTests`。
  - `ModeTests.cpp`：#422 刪了，角色摘要的案例搬到 `ContentTests.cpp`。本線在這個案例加的三條（組的片段、組的數目、組的開槍跨度）跟著搬過去，標題加「the sets」。
  - `PickupTests.cpp`：本線的 `[tp-pickup-set]` 案例改用 `Survival()` 與 `MatchTables`；#422 改名的 Local World 案例照 #422。
- 自動合併但要跟著改的：`SwitchTests.cpp` 本線三個案例的 `kModes`（core_pvp、sandbox 兩輪）改成只跑出貨的 `survival`，和 #422 對其他案例的做法相同。
- `mutations.json` 自動合併。三方逐條比對（base 540、本線 559、gyo2 540）和結果一致，沒有兩邊都改的條目；559 條，每條的 `find` 在檔案裡剛好一處。
- A/B（宣告第 6 節，主 checkout `build/evidence/gyo2-tp-holding/ab/rereview-1204/`）：
  - base `7ee818e1` 的 sandbox（arena 0 ＝ `pvp_training_v1`）和現在的 `--team-rules survival --arena pvp_training_v1`：結果行逐位元相同（23173 行）。`report` 行的差異是 #422 的（protocol hash、`MatchInfo` v7、`PickUpItems` 在資料集清單的位置）。
  - base 的 core_pvp 也是 arena 0（訓練圖）。#422 照使用者的決定讓訓練圖上也有門、靶子與擺放點（`[pvp-map-is-map]`），所以 core_pvp＠訓練圖在 #422 之後沒有對應的設定，這份不比。
- 相關突變（D184，`mutations-rereview-1204.log`）：75／75 killed。挑法：
  - `pvp-tp-*` 全部 20 條（再審改了 `PlayerAnimation.cpp`、`CharacterRig.cpp`、`PvpWorld.cpp`、`ClientWorld.cpp` 與殺它們的測試）。
  - #422 新加或改過、`find` 在兩邊都改的原始檔（`PvpWorld.cpp`、`ClientWorld.cpp`、`ContentHash.cpp`、`PvpWorld.hpp`）的條目。
  - #422 新加或改過、由兩邊都改的測試檔（`ClientTests`、`PickupTests`、`SwitchTests`、`WorldTests`、`ContentTests`）殺的條目。
  - `cases` 指到本線搬動或改寫的案例（角色摘要、撿起換組、Match 判命中、姿勢）的條目。
- PR 線合併前的完整重跑仍等 Linux。

## 合併後：`[tp-client-lowered]` 不決定（`v8-arch-gyo2-tp-client-lowered-flaky`）

#427 的 L1 run 47285465048 第 1 次 linux-x64 失敗：`CHECK( worst < kSame )`，0.00106592 < 0.001。音效補齊卡在 docker 上跑 20 輪沒有重現，但同一個 build 每次的 worst 都不同。主會話交回本卡（12-04），選 A（只修測試對 Match 的模型，`kSame` 不動）。

### 原因

- 時間全是手動步進的，Client 呈現本身是決定性的。會變的是起點：`Loaded()`／`Shown()` 一直跑幀，直到背景資產執行緒讀完；所以測試開始時 Match 的 tick 每次不同（本機 6 次：125、129、208、229）。
- 起點相同，worst 就逐位元相同：診斷碼固定起點 288，跑 3 次都是 1.094 mm、都失敗。起點掃過 240～414，worst 落在 0.10～1.09 mm，282、288、294 超過 1 mm。idle 片段以 Match 的絕對時間循環，起點決定拔槍落在 idle 的哪個相位。
- 誤差只出現在拔槍那一瞬間的兩幀。測試在 Match 跑完 tick D 之後才寫 `readyTick`，這個拔槍沒有收槍階段，`lowered` 從 0 直接跳到 1。
  - 舊的模型把同一個拔槍狀態套到每個 tick，連 tick D 本身也算；但 Match 在 tick D 送出的狀態裡沒有這個 change。
  - Client 內插兩個狀態時，連續的量（腳、俯仰、片段時間）照小數 tick 算，其餘（手上的武器、change）取前一個的（`Blend` 的 `RemoteSample out = a`；lightyear 也是）。所以那兩幀顯示的是站著的姿勢，而舊模型的線段 D−1→D 橫跨 2 cm 的下降，頭不在線段上。偏差隨 idle 在那一刻的動作而變。

### 修法（只改測試）

- Match 的狀態照實際的：站著，之後每次拔槍從寫入的下一步起算（`states`、`stateAt`）。
- 每幀和「lag 前後兩步之間」比，每一段的兩端都用前一步的狀態（照 `Blend` 的語意）。
- 拔兩次槍：第一次照常（時機由資產讀完決定，起點不固定）；第二次寫在 idle 一個循環內、前後兩步的頭橫過下降方向移動最多的那一步之後。舊模型在這裡固定失敗，所以重現不靠起點的運氣。
- `kSame`、`kOtherSet`、`kLowered` 都不動；「拔槍時頭往下」「拔完回原位」對每次拔槍各查一次。
- 試過新突變 `pvp-tp-client-blend-later-state`（`Blend` 改成取後一個狀態的武器與 change）：存活，worst 0.26 mm、lag 2。這個測試裡 Client 顯示的小數相位靠近下一步，取後一個狀態只差不到一步的拔槍斜坡，在 `kSame` 之下。門檻不變就殺不死，所以沒有加進 catalog。

### 改判定的檢證

- 守的性質：Client 每一幀顯示的頭都在 Match 的姿勢上（在內插的時間軸上，照 Client 內插兩個狀態的方式）；站著時是武器的組；拔槍時往下、拔完回來。不變。
- 放寬的面：無。門檻不變；比對的線段從「同一個拔槍狀態」換成「Match 每一步實際的狀態」，只在拔槍寫入的那一步不同，那一步舊模型用的是 Match 沒有過的狀態。
- 收緊的面：模型更準。worst 從 0.17～1.09 mm（隨起點）降到 0.011～0.012 mm。
- `kSame` 可以收緊（實測離 1 mm 約 80 倍）。例如 0.1 mm 就會殺掉上面那個取後一個狀態的突變（0.26 mm）。本 PR 不改。
- 證據（主 checkout `build/evidence/gyo2-tp-holding/tp-client-lowered-1204/`）：
  - `diag.patch`、`sweep-start-240-414.txt`、`frames-and-exact-model.txt`：原因的診斷（沒有進 repo）。
  - `fixed-mac.txt`：修正後，Mac 10 次，worst 0.011～0.012 mm，lag 2。
  - `blend-later-mac.txt`：取後一個狀態的突變，2 次，worst 0.25～0.26 mm，通過（存活）。
  - `original-model-two-draws-mac.txt`：同一個測試換回舊模型（拔槍狀態套到寫入之前），6／6 失敗，1.060～1.067 mm。
  - `mutations.log`：相關突變（`cases` 指到這一案的 `pvp-tp-client-pose-no-change`、`pvp-tp-client-pose-own-set`）2／2 killed；第三條是上面存活的試驗。
  - `linux-docker.txt`、`linux-run.sh`：Linux 的結果（下）。

### Linux（docker context `gyo-linux`，preset ci-linux，g++-14）

- 映像 `gyo-linux-toolchain:l1-20261203-go124`、volume `gyo-tp-client-lowered-work`。不 bind mount，不碰實機。起點用只放在容器內副本的 `DIAG_START` 指定。
- 修正版（`39db708e2`）：起點照常、252、288、300、414 各 2 次，都通過。worst 0.011～0.013 mm，lag 2。`ctest -R object_fps_pvp.client -j4` 3 輪，4／4 通過。
- 原版（gyo2 `c59971b65`）：起點照常 0.38 mm、252 0.17 mm、288 **1.094 mm（2／2 失敗）**、300 0.89 mm、414 0.52 mm。和 Mac 的診斷逐位元相同，所以這不是平台差異。
