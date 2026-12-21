<!-- batch: 2026_12_04_gyo2_movement_split -->
# 2026-12-04 移動屬性分兩邊（`v8-arch-gyo2-movement-split`）

Owner：「任務卡」移動屬性分兩邊（主會話 2026-12-04 開）。分支 `claude/gyo2-movement-split-e6c303`（PR #425，開向 `gyo2`，draft）。作者 Opus 5.5／high。宣告：[movement-split-declaration.zh-Hant.md](../architecture/target/v2/movement-split-declaration.zh-Hant.md)（修訂 1，`e67020756`）。

## 前提

1. 動工前核准：`v8-arch-gyo2-1204-merge-410-approve-413-425`（「#425 核准」，對象是修訂 1）。
2. Q1 B（起跳速度）、Q2 B（`sprint_speed_scale` 搬到角色、照舊沒作用）：`v8-arch-gyo2-movement-sound-q`。
3. 動工時 merge 了 origin/gyo2（`91ecf06ed`，含 #410 第三人稱持握 `51a04c14`），沒有衝突。#410 已把 `characterDigest` 的 tag 改成 `character/4`，本卡再加一成 `character/5`（宣告第 8 節）。

## 做了什麼

### 第 0 步：改前基準

- 在 merge 後的 `56a08c747`（程式＝gyo2 `91ecf06ed`）建 `gyo_object_fps_pvp_core_script`，跑 (a) `--team-rules survival --arena pvp_corners_v1`、(b′) `--team-rules survival --arena pvp_training_v1`，一般與 `--report` 各一份。跑兩次，逐位元相同。
- 證據：主 checkout `build/evidence/gyo2-movement-split/ab/before/`、`before-rerun/`（各有 `HEAD.txt`、`SHA256SUMS`）。

### 第 1 步：分兩邊（宣告第 3、4 節）

- `sim/MovementAbility.hpp`（新）：角色能力 `MovementAbility{movementSpeed, crouchSpeedScale, jumpSpeed, sprintSpeedScale}` 與 `ParseMovementAbility(characterText)`（讀 `character.json` 的 `movement`；沒有或缺值＝預設；`OnlyMembers` 拒收未知成員；`crouch_speed_scale` (0, 1]、`sprint_speed_scale` (0, 3]）。預設 `jumpSpeed` 4.64758＝重力 18 下跳 0.6 m（float 逐位元等於舊的 `sqrt(2 × 18 × 0.6)`，測試裡有斷言）。
- `sim/MovementRules.hpp`：世界那邊只剩 `gravity`、`holdJump`；version 4、拒收未知成員。`JumpSpeed`（`sqrt(2gh)`）刪除，起跳直接用 `movement.jumpSpeed`。
- `sim/Movement.hpp`（新，審查後從 `MovementRules.hpp` 移出）：最後值 `sim::Movement{movementSpeed, crouchSpeedScale, jumpSpeed, gravity}`、純函式 `MovementOf(ability, rules)`、`MoveSpeed(movement, crouched)`。角色與世界兩邊的標頭互不知道，只有它知道兩邊。
- `world/FinalStats`：`FinalMovement(view, character)` ＝ `MovementOf(rules.movementAbility, rules.tables.movement)`。
- `CharacterRig::movementAbility`、`GameRules::movementAbility`（`GameRulesOf` 照 `body` 複製）；`character.json` version 3 → 4。
- `PvpWorld`：`MovePlayers` 每個玩家算一次 `FinalMovement`，交給 `StepBody` 與 `LandingDamage`。`StepBody` 不再收 `GameRules`，只收 arena、body 與最後值（審查後；不讀 `FinalMovement` 就拿不到移動值）。`StepBody` 裡原本叫 `movement` 的位移向量改名 `displacement`（和參數同名）。
- digest：`HashValue(MovementRules)` 只收 `gravity`、`holdJump`；新 `HashValue(MovementAbility)` 收四個值；`CharacterDigest` tag `character/5`、加收 `movementAbility`；`rulesDigest` tag `rules/7`。
- 資料：`rules/movement_rules.json` → `{"version": 4, "gravity": 18, "hold_jump": true}`；`characters/player/character.json` → version 4，加 `"movement": {"movement_speed": 3, "crouch_speed_scale": 0.5, "jump_speed": 4.64758, "sprint_speed_scale": 1}`。
- 文件：`docs/object_fps_pvp/assets.zh-Hant.md` 目錄樹兩行，新 3.2 節「角色的移動能力」（每個值、預設、範圍；跳多高的換算與重力 18 的對照表；宣告 4.3）；`world/Rules.hpp` 開頭的種類說明。

測試（宣告 6.2）：

- logic：`PvP movement ability: what a character's movement says*`（新，`[pvp-movement-ability-read]`、`-only`、`-sprint-range`）；`what a movement rules file says*` 改寫成 v4（`[pvp-movement-rules-v4]`：角色的五個成員被拒、version 3 被拒）；跳躍高度、蹲姿速度兩案改成用 `MovementOf`（判定的數值不變）。
- world：`a World plays its team rule's movement*` 改成「角色的走速 6」「起跳速度 4 在重力 8 跳 1.0、重力 16 跳 0.5」「出貨的角色＋世界跳 0.6」「重力 9 從 10 m 落下的傷害」（`[pvp-final-movement]`）；新 `the character's movement is read*`（讀進 rig 與 World 的複本；`characterDigest` 變、`rulesDigest` 不變；拒收 `jump_height`）；`the character digest follows*` 加四個值；`[pvp-character-mismatch]` 加一案（Client 的角色走速不同 → `Character`）；`the character's body is read*` 加「version 3 不讀」。
- `RuleLayerTests`：三個種類值搬走的案拿掉、加 `hold_jump` 一案；「另一個隊伍規則有別的 digest」改用重力。

### 改判定的檢證（宣告 6.3）

- **守的性質**：作者改了走速、蹲下倍率、跳躍（以及沒作用的衝刺倍率），Client 與 Match 不一致時會被發現。
- **緩的面**：`rulesDigest` 不再因這幾個值改變（`RuleLayerTests` 的 `[pvp-rules-digest-speed]`、`-jump` 與 crouch 案拿掉）。
- **緊的面**：`characterDigest` 收四個值（`ContentTests` 四案＋讀檔一案）；`[pvp-character-mismatch]` 的新案從 Client 端驗到 `MismatchKind::Character`。
- **緩掉的由誰守**：同一個「不一致會被發現」改由 `characterDigest` 守，Client 本來就比它。突變 `pvp-character-digest-no-speed`、`-no-crouch`（原 `pvp-rules-digest-no-speed`、`-no-stance`）改指 `characterDigest` 的測試後仍 killed（見下）。

## 判定的結果

- A/B（`build/evidence/gyo2-movement-split/ab/step1/`）：(a)、(b′) 一般與 `--report` 四份都和改前**逐位元相同**。
- 本機 macOS x86_64（Apple clang，preset `test`）：完整建置；`ctest -R 'object_fps_pvp\.|asset\.catalog|build\.assembly'` 20／20（logic 99 案、world 149 案）。gcc-14、MSVC 交給 L1。
- 相關突變（D184）：47／47 killed（主 checkout `build/evidence/gyo2-movement-split/mutations/step1.log`）。選法：catalog 裡新的 17 條、改過的 10 條、`find` 落在改動行的、`cases` 指到本卡改過的測試案的。

## 和宣告不同的地方

1. **多一個 sim 的純函式 `MovementOf(ability, rules)`**（`sim/Movement.hpp`）：`FinalMovement` 呼叫它。合算規則放在 sim，不需要 World 就能測（`RulesTests`）；宣告 3.3 只寫了 `FinalMovement`。
2. **`JumpSpeed` 刪除**（宣告 3.3 寫「改收最後值」）：最後值裡已經是起跳速度，沒有東西要算。
3. **`GameRules` 的欄位名是 `movementAbility`**（宣告 3.3 寫「多一份複本」沒定名）：`rules.movement` 和 `rules.tables.movement`（世界那邊）容易混。
4. **M8 由新的 world 案殺**（宣告 6.4 寫既有的 `[pvp-landing-gravity]`）：那一案只測 `LandingDamage` 本身，不測 World 把哪個重力交給它。新案：重力 9 從 10 m 落下，扣約 90,000（錯接成 18 時約 15,000）。
5. **突變比宣告 6.4 多**：見下一節。

## 突變（README 基準 1～4、9）

改了 10 條（`guards` 補 `movement-split-declaration 6.4`）：

- `pvp-movement-speed-unread`、`-jump-unread`、`-scale-unbounded`：讀檔搬到 `MovementAbility.cpp`，`find`、`cases`、`expect` 跟著換（`jump-unread` 現在是 `jump_speed`）。
- `pvp-rules-digest-no-speed`、`-no-stance` → 改名 `pvp-character-digest-no-speed`、`-no-crouch`（審查後；和新的 `-no-jump`、`-no-sprint` 同一組）：`HashValue(h, v.movementSpeed／crouchSpeedScale)` 現在在 `MovementAbility` 的 hash，改由 `characterDigest` 的測試殺。
- `pvp-world-speed-default`、`-gravity-default`、`pvp-landing-unhurt`、`pvp-world-damage-ignored`：`StepBody`、`MovePlayers` 的行換成讀 `movement`。
- `pvp-character-version-unchecked`：版本常數 3 → 4（基準 2）。

新加 17 條，各抓一個清單裡沒人抓的錯：

| id | 抓什麼 |
|---|---|
| `pvp-final-movement-default-ability`／`-default-gravity` | `FinalMovement` 不讀角色／不讀世界 |
| `pvp-movement-of-default-jump` | 合算不取角色的起跳速度 |
| `pvp-jump-from-fixed-height` | 起跳速度改回由重力與固定高度算（宣告 M7） |
| `pvp-world-landing-default-gravity` | 落地傷害用常數 18（宣告 M8） |
| `pvp-crouch-speed-unscaled` | 蹲下不乘倍率（宣告 M6） |
| `pvp-character-digest-no-movement`／`-no-jump`／`-no-sprint` | `characterDigest` 漏整個能力／起跳速度／衝刺倍率（宣告 M2；速度、蹲下由上面改過的兩條） |
| `pvp-movement-rules-take-anything`、`pvp-movement-rules-version` | 世界的規則收角色的值（M4）、version 3 被讀 |
| `pvp-movement-ability-take-anything` | 角色的 `movement` 收未知成員 |
| `pvp-movement-crouch-unread`、`-sprint-unread`、`-sprint-unbounded` | 蹲下倍率、衝刺倍率沒讀；衝刺倍率上限沒檢查（M9） |
| `pvp-character-movement-unset`、`pvp-world-movement-uncopied` | rig 沒存讀到的值；`GameRulesOf` 沒複製 |

宣告 M3（`HashValue(MovementRules)` 漏重力）由既有的 `pvp-rules-digest-no-gravity`，M5（角色版本）由改過的 `pvp-character-version-unchecked`。沒有退役的（被刪的 `JumpSpeed` 沒有突變指著它）。

## 審查（`f566741c9`）

- 設計審查：Opus 5.5／high（和作者同模型；換模型的檢查由純淨 Code Review 負責）。blocker 0、should 1、nit 6。主 checkout `build/evidence/v8-arch-gyo2-movement-split/design-review.zh-Hant.md`。
- 純淨 Code Review：Fable／high，只讀程式與測試。should 6、nit 9。同目錄 `pure-code-review.md`。

照改（局部，行為不變；A/B 與突變見「審查後的判定」）：

| 來源 | 改了什麼 |
|---|---|
| 設計 S1 | 突變 id `pvp-rules-digest-no-speed`／`-no-stance` → `pvp-character-digest-no-speed`／`-no-crouch`，`what` 去掉歷史說明 |
| 設計 N3＝純淨 S3 | `StepBody` 不收 `GameRules`，只收 arena、body、最後值 |
| 純淨 S5（設計 N5） | `Movement`、`MovementOf`、`MoveSpeed` 移到新 `sim/Movement.hpp`；`MovementRules.hpp` 不再 include 角色那邊；`ContentHash.hpp`、`Components.hpp` 直接 include `MovementAbility.hpp` |
| 純淨 N2、N3 | `MovementOf` 用 designated initializer；`Movement` 去掉全 0 的預設與沒人用的 `==`（名字照舊：宣告與 `FinalMovement` 都用它） |
| 純淨 N8 | 測試 helper 找不到 `"version": `／`"movement":` 時 `REQUIRE` 失敗，不再靜默改錯位置 |
| 設計 N1、純淨 N9、純淨 S1 的死指派 | `RulesTests` 測試名與變數名、刪掉沒有斷言的 `sprintSpeedScale = 2`；`BodySize.hpp` 註解 version 4；`CharacterRig.hpp` include 順序；`WorldTests` 的 90,000 寫出算式 |

不改（理由）：

- 純淨 S1（衝刺倍率留著、進 digest、有上限）：使用者 Q2 B 的決定（之後要用）。設計 N2 的上限突變照留（宣告 M9）。
- 純淨 S6（`jumpSpeed` 預設是導出的字面值）：值是角色的能力、不是算式的結果；和舊值逐位元相等的斷言守的是「改前改後一樣」（A/B 的前提）。
- 純淨 S2（同一組欄位五處列舉）、S4（頂層成員與 `body` 的嚴格度）、N1＝設計 N4（`GameRules` 的角色複本）、N4、N5、N6、N7：都是既有慣例（`BodySize`、`Parse*` 家族），改它們會動到本卡以外的種類。記為後續，見下。
- 設計 N6（快節奏模式在宣告 3.2 沒有一列）：屬文件，記為後續。

審查後的判定：

- A/B（`build/evidence/gyo2-movement-split/ab/review-fix/`）：四份和改前逐位元相同。
- 本機 `ctest -R 'object_fps_pvp\.|asset\.catalog|build\.assembly'` 20／20。
- 相關突變 47／47 killed（`mutations/review-fix.log`）：選法同上（改名的兩條算新的；`pvp-movement-of-default-jump`、`pvp-crouch-speed-unscaled` 的 `file` 跟著搬到 `sim/Movement.cpp`）。

L1（`642e4940c`，run 47281838116）：macos-arm64、windows-x64 綠；linux-x64 的警告基準擋下一個新警告：gcc-14 的 `-Wrange-loop-construct`（`WorldTests.cpp` 重力 8／16 的迴圈複製了 `std::pair`，第 1 步寫的）。改成 `const auto&`，其他沒動。

後續（本卡不做，交主會話排）：

1. 角色屬性的欄位表（讀取、白名單、雜湊由一張 member pointer 表驅動；`Rules.cpp` 已有同一慣用法）與頂層成員的嚴格度，`BodySize` 一起。
2. `GameRules` 的角色複本（`body`、`movementAbility`、`stats`、`slots`）改成每實體，或由 rig 取；多角色的 Feature 來時一起做。
3. 宣告 3.2 加「世界的速度倍率 × 角色走速」一列，或寫明「模式要加快就換角色」。

## 牽動（還沒合併的 PR，本卡 head 時）

- #404（存檔）：重疊 11 個檔。小衝突：兩邊都把 `rules/6` 升成 `rules/7`（後合併的再升一）；`world/Rules.hpp` 開頭種類說明的同一句；`ContentHash`、`PvpWorld.cpp`、`Components.hpp`、`mutations.json`、`RuleLayerTests.cpp`、`WorldTestSupport.hpp`、`WorldTests.cpp`、`CMakeLists.txt` 各加各的。照「後合併者解」。
- #427（音效）：重疊 `Components.hpp`、`PvpWorld.cpp`、`mutations.json`，改的地方不同。
- #416（過場）：不重疊。
