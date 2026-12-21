<!-- batch: 2026_12_01_gyo2_weapon_switch -->
# 2026-12-01 換槍與 Patchwood AK（`v8-arch-gyo2-weapon-switch`）

Owner：「任務卡」換槍 #384（主會話 2026-12-01 開，接手原武器套用卡的 PR #384）。分支 `claude/gyo2-weapon-switch`（PR #384，開向 `gyo2`，draft）。作者 Opus 5.5／high。宣告：[weapon-switch-declaration.zh-Hant.md](../architecture/target/v2/weapon-switch-declaration.zh-Hant.md)（核准 head `b9dfeb4e`；動工前的對照與決定在第 0.6 節）。

## 前提

1. 宣告核准：`v8-arch-gyo2-weapon-switch-approved`（「#384 #389 核准，動工」）。
2. I1（#390）合併後動工前先對照（`v8-arch-gyo2-weapon-switch-new-card`）。12 項都只是位置、名字、單位或「I1 已做」，寫在宣告第 0.6 節（commit `87af87a3`）。
3. 動工前兩題（`v8-arch-gyo2-weapon-switch-after-i1`，使用者「照建議」）：A 現在動工（第 8.2 節「存檔批沒合併就停」由 `v8-arch-gyo2-i1-b-lifted` 取代）；B AK 用新口徑 `rifle`、新子彈物品 `rifle_ammo`。訓練圖擺 AK 與步槍子彈由 #384 加（I2 合併後）。空手撿到武器不經收槍、拔槍（卡片判、主會話同意）。
4. 中途停過一次（使用者「做完手上工作就先等等」）：停在 WIP commit `198f424f`（訊息寫「未完成、未驗證」）；使用者「繼續」後從那裡接著做。這份 dev_log 的驗證結果涵蓋 `198f424f` 的內容，也就是那個 WIP 已補完、已驗證（見「驗證」）。

## 做了什麼

照宣告第 4 節的三步（宣告第 0.6 節的 12 項照 I1 的形狀寫）。

- **第 1 步：AK 的素材與定義**
  - `build/art-source/object_fps_pvp/weapons/patchwood_ak/version03/export/` 照原樣放到 `assets/object_fps_pvp/weapons/patchwood_ak/`（`viewmodel/{models,animations,textures}`、`world/{models,textures}`，貼圖兩份照交付，38 個檔）。
  - 定義：`patchwood_ak_viewmodel.json`、`viewmodel.animset.json`（五個角色；`Charge` 不接，K1）、`viewmodel.anim_events.json`（`magazine_in` 1.727 s）、`viewmodel.event_sounds.json`（`gun_reload.wav`）、`world/character.json`（`grip`，H1）、`weapon.json`（J 表；兩層照 I1：`magazine{30, 2.0, "rifle"}`）。
  - 物品：`items/patchwood_ak/item.json`（`slots: ["secondary"]`）、`items/rifle_ammo/item.json`（`pocket`、`stack: 60`、`ammo{caliber: "rifle"}`，第 0.6 節第 2 題 B）；兩張安裝清單各加一列，模式 json 不動。
  - catalog 加 46 列（模型、六個片段含 `Charge`、30 張貼圖、定義）。
  - Nailer 的 `weapon.json` 加 `hide_seconds` 0.367、`draw_seconds` 0.833、`automatic` false（J 表；片段原長）。
- **第 2 步：權威、輸入、協議**
  - `sim::WeaponRules` 加 `hideSeconds`、`drawSeconds`、`automatic`，三個都必填（程式不留預設）；`rulesDigest` 收它們。
  - `PlayerInput` 加 `select`（`std::uint8_t`，S5 的格號，含口袋），`HoldKey` 加 `Fire`；codec 3 → 4；持有的輸入把 `select` 清成 0（和 press 一樣只算一步）。
  - `ActiveItem` 由 I1 的 `{slot}` 加成 `{slot, target, since, readyTick}`（宣告第 4.2 節的放法 A：多一個目標欄；`readyTick` 是拔槍拿好的那一步）；codec 1 → 2，公開複製、回滾照 I1。
  - 新 System `SwitchWeapons`（兩端，排在 `MovePlayers` 之後、`UseWeapons` 之前）：沒在換、拿好了、`select` 指到另一個有武器的格 → 開始換、中止舊武器的換彈；收完那一步改 `slot`、算 `readyTick`；死了不動，重生由 `RespawnPlayers` 回到第 1 個有武器的格（I1 的規則，`ActiveItem` 其他欄歸零）。
  - `UseWeapons`：沒拿好（`target != 0` 或 `now < readyTick`）不開槍、不開始換彈；扳機＝press `Fire`，`automatic` 的另加 hold `Fire`（點一下也開一槍）。
  - `Wielding.hpp` 拆出 `WeaponInSlot`（`WieldedBy` 用它；`SwitchWeapons` 用它看任一格）。
- **第 3 步：呈現與擺放**
  - 操作：數字鍵 1～9 → `select`（`present::Controls`：只在拿到指標時、等下一步取走、最後按的那個算）；滑鼠左鍵按住 → hold `Fire`（從拿到指標後的那次按下算起，拿指標的那一下不算）。`ClientExchange::Merge` 保留還沒送的 `select`。
  - `HeldView` 帶 `PW::HeldChange`（`ActiveItem` 的換槍時刻＋目前武器的收槍、拔槍秒數）與物品 id；`AnimationInputOf` 多一個參數把它換成 `sim::AnimationInput` 的 `hideStart/End`、`drawStart/End`（身體動畫 `ResolveActions` 不讀，Match 的 hitbox 姿勢不變）。
  - `ViewmodelClipAt`（移到公開介面給測試用）：收槍期間舊武器的 `Hide`、拔槍期間新武器的 `Draw`，都照 `progress × Duration()` 拉到規則的時間，排在換彈、開槍之前。第一人稱多把同時生成、只畫手上那把是 I1 已做的。
  - H1：`presentation.json` 的 `weapon` 換成 `sockets`（掛點名 → 骨名）；`CharacterRig` 存掛點；武器的 `world/character.json` 帶 `grip{socket, translation, rotation_xyzw, scale}`（`sim::ParseHeldWeapon`）；`PoseCharacters` 照手上那把的 `grip` 掛到它指的掛點（掛點不存在時回報錯誤）。Nailer 的 `grip` 等於原本角色檔裡的值。
  - HUD：彈藥前面顯示手上那把的物品 id（物品定義沒有顯示名；要顯示名得改 S2，這批不改）。
  - 擺放初值（宣告第 4.3 節；算法在 `build/evidence/gyo2-weapon-switch/placement/`）：
    - 第一人稱：錨點改成 AK 自己的根節點 `Patchwood AK`（AK 是剛體，槍的模型裡沒有 `main_j`，`LoadViewmodel` 要求錨點是槍模型裡被片段驅動的節點）；offset 讓手臂的 `main_j` 落在 Nailer 手臂的同一點：(0.040876, -0.517236, 0.614436)，旋轉同 Nailer。
    - 第三人稱：Nailer 的旋轉 × 軸對應（AK 的長、高、寬 → Nailer 的長、高、寬），縮放 1，平移讓兩個模型的包圍盒中心重合。
    - 使用者看畫面再調（宣告第 8.1 節第 6 步）。
- **core script**：開槍的輸入同時 hold `Fire`（照 Client 實際送的）；加 `--carry-ak`（每人多帶一把不換的 AK）與 `--mode <id>`（第 6 節兩個模式各一場）。
- **文件**：宣告第 0.6 節（動工前的對照與決定）；`LICENSES/SOURCES.zh-Hant.md` 加 AK 一列（片段裡的手臂骨架同 `Arms.fbx`，衍生自 Quaternius，CC0）；`docs/object_fps_pvp/assets.zh-Hant.md` 第 2 節的樹（sockets、grip、剛體的槍）。

## 審查後的修正（commit `af95d169`）

- **不具合（blocker）**：`ClientExchange::TakeControls` 沒有清 `select`，Client 把最後按的槍格每一步都送出去；重生回第 1 格後下一步又自動換回去（違反宣告第 4.2 節規則 6、第 5 節「持有的輸入不會重複換」）。設計審查 #1 與純粹 Code Review 1 各自指出。照 AGENTS §2.5：先寫走實際 Client 路徑的測試（`client: the key 2 changes to the AK ...`：按 `2` 換成 AK、在 Match 上死亡重生，之後要留在第 1 格），修前失敗（`slot 2 == 1`，`build/evidence/gyo2-weapon-switch/repro-select-before-fix.txt`），再修。
  - 根因：「只算一步」的輸入欄位清單在 6 處各自手寫，這批加 `select` 漏了一處。改成 `present::StepInput::ClearPresses()`／`AddPresses()` 與 `PlayerInput::ClearPresses()` 各一處，`Controls`、`ClientExchange`、`StepInputOf`、持有的輸入都呼叫它們。
- 收槍結束的 tick 由一個函式 `PutAwayTick` 算（`SwitchWeapons` 與 `AnimationInputOf` 共用；設計審查 #2、純粹審查 2 指出兩處各算）。`since` 是宣告第 0.2 節的前提（研究 #382 第 3.3 節），所以沒有改成存終點；`readyTick` 是實作時加的欄位（收完以後 `slot` 已換，拿不到舊武器的收槍秒數，拔槍改存終點），是宣告第 4.2 節「放法 A」之外多出的一欄。
- grip 指到的掛點在 `RequestAssets` 解析一次，角色沒有就在那裡回報錯誤，`PoseCharacters` 只用解析好的節點（設計審查 #3、純粹審查 3）。
- `ActiveItem::Ready`、`StopReload` 抽出（設計審查 #4、#5）；換彈片段也用 `over`（#9）；`SwitchMatch` 繼承 `PlayedMatch`（純粹審查 T1）。
- 握法測試的期望值改成直接用 `Math::ComposeTRS` 組（原本也經過 `GripMatrix`，突變 `pvp-ws-grip-unscaled` 存活）。

## 驗證（Mac，皆加逾時、確認程序結束）

- 建置：`test` preset 的 `gyo_object_fps_pvp_{logic,world,client}_tests`、`core_script`、`-match`、`-client`（Apple clang）。gcc-14、MSVC 與 Lavapipe 交給 L1。
- 測試（`af95d169` 之前的工作樹＝`af95d169` 的內容）：logic 95／95、world 122／122、client 82／82（另 2 個 skipped 是既有的）全過；ctest `-R object_fps_pvp -L 'cpu|shader'` 10／10；network 標籤 4／4（`match`、`match_load_threads`、`match_process`、`gateway_client`）；Go `services/...` 全過（`go-services.log`）。
- 第 6 節第一部分（`build/evidence/gyo2-weapon-switch/ab/`）：base `2711c750` 對 new，core script 的投影（`res` 行、`coverage` 行、`input` 行去掉實體編號、`select`、hold `Fire`）逐行比較：core_pvp、core_pvp＋不換的 AK、sandbox、sandbox＋不換的 AK 四種都 SAME（各 19735 行）。sandbox 的 authority digest 從第 1 步起和 core_pvp 不同（模式有生效）。probe 的檢出力：Nailer 冷卻暫時改成 0.18 s（多一 tick）→ 982 行不同。
- 突變（D184：新的、`find` 在改動範圍、殺它的測試被改；`build/evidence/gyo2-weapon-switch/mutant-selection2.txt`、`mutations-run2.log`）：`af95d169` 上 51／51 killed。其中這批新加 18 條（`pvp-ws-*`），`find` 因這批改動而更新的舊突變 15 條（意圖不變）。
  - 第一輪（`e577a4c8`，46 條）的結果：43 killed；`pvp-ws-hide-fires`、`pvp-ws-busy-select` 是「失敗了但訊息不對」（前者先被 `[ws-hide-no-reload]` 抓到、後者失敗的那兩行 CHECK 沒帶標籤），`pvp-ws-grip-unscaled` 存活（期望值也經過被突變的函式）。三件都改了（expect、標籤、期望值改成獨立組出），第二輪全部 killed。
  - PR 線合併前的完整重跑（目錄全部約 500 條）沒有跑。
- L1：第一次（`af95d169`，run 46620618834）：macos-arm64、windows-x64 success；linux-x64 的測試全過（273／3／14／242），但警告門檻失敗——gcc-14 對 `SwitchTests.cpp:118-119` 報 `-Wdangling-reference`（`RulesOf` 收暫時字串、回傳參考）。改成回傳值後重跑（`ea3bbbdc`，run 46629756512）：linux-x64（含警告門檻）、macos-arm64 success；windows-x64 第一次在「準備工具鏈與 compiler cache」那一步下載 sccache v0.18.0 失敗（`Invoke-WebRequest`，已知的偶發），`gh run rerun --failed` 後 success；CI gate success。

## 改判定的檢證

**(a) 第 8.3 節 (a)：驗收「核心 PvP 逐位元一致」的範圍變小**（已核准；檢證者 Opus／high、不是實作者，`build/evidence/gyo2-weapon-switch/reviews/verifier.md`）

1. 守的性質：只用原本那把槍時，位置、命中、血量與生死不變。core_pvp 與 sandbox 各兩個變體都 SAME。
2. 放寬面：換槍與 AK 的場次不和 base 比；整個 digest 不比、只比投影；實體編號不比、照 userId。檢證者確認 compare.py 涵蓋第 6 節要的欄位、遮掉的沒藏東西。「對不到玩家的編號算不同」：腳本把對不到玩家的編號照原數字印（`e<id>`）、照原數字比；兩邊編號不同就是不同，所以效果上成立，寫法和宣告不同（檢證者指出）。
3. 收緊面：練習場的「只拿 Nailer」場次也逐位元一致。檢證者回報時資料只有 core_pvp（判「不成立：無資料」）；之後補了 core script 的 `--mode`（base 用同一個修補，只當 probe），sandbox 兩個變體都 SAME。
4. 放寬的部分由誰守：換槍與 AK 的行為由 `SwitchTests`（兩個模式各跑）、client 測試與突變守。
5. 證據：`build/evidence/gyo2-weapon-switch/ab/README.md`。

**(b) 既有測試，判定跟著出貨內容或不變**

- `InventoryRulesTests`：出貨的武器表、物品表多 AK 與 `rifle_ammo`（期望的清單跟著出貨內容）；`WeaponText` 加三個新必填欄位（輸入）。
- `InventoryTests`：出貨內容的數目（2 把、4 件）；「角色的裝備欄讀得進來」那個案例自寫的角色多一個 `secondary` 格（出貨物品需要每種格，輸入的變更，判定不變）。
- `WorldTests`：`PlayerInput` 的 codec 版本 3 → 4；持有的輸入也要清 `select`（收緊）。
- `ModeTests`：`rulesDigest` 多看三個欄位（收緊）。
- `ClientTests`「第一人稱的零件」：
  1. 守的性質：每個網格一個零件、畫出來的零件用自己模型的節點擺姿勢。
  2. 放寬面：沒拿在手上的槍（AK）的零件不檢查姿勢（I1 的設計：不拿的不擺）。
  3. 收緊面：AK 的零件數也要對、而且要藏起來。
  4. 放寬的部分由誰守：新的 client 測試「按 `2` 換成 AK」檢查拿著 AK 時 AK 的零件畫出來、姿勢用 AK 的節點、Nailer 的藏起來。
  5. 證據：`client.log`。

## I2 合併後：訓練圖的 AK 與步槍子彈（commit `d835ca97`～`12f448c1`）

- merge `origin/gyo2`（I2 #401，`9b29dba7` 起）→ `51be34ae`。衝突三處：`tests/object_fps_pvp/CMakeLists.txt`（兩邊各加一個測試檔，兩個都留）、`PvpWorld.cpp` 的 `HashValue`（這批的 `ActiveItem` 四欄＋I2 的 `OnGround`，兩個都留）、`mutations.json`（兩邊各加的突變都留；同一條兩邊都改的沒有）。
- I2 的撿起只在空手（`slot == 0`）時設 `slot`，`since`／`target`／`readyTick` 不動：正是「撿起不經收槍拔槍」。
- 資料：`scenes/pvp_arena.json` 加擺放點 204（AK，30 發，30 s）、205／206（步槍子彈 60，15 s）；AK 與 `rifle_ammo` 的 `item.json` 升 version 2、加 `ground`（I2 先合，所以由這批寫；值在宣告第 0.6 節）。
- 測試：新的「訓練圖的 AK：空手撿起直接拿在手上、開槍、從旁邊的步槍子彈換彈」。I2 的兩個測試跟著出貨的擺放點：
  - 「地上每一件」原本寫死 3，改成和 Match 的擺放點數比（判定不變：每個點放一件）。
  - 守恆測試原本只看三個點，新點的物品被當成「不知道哪來的」；改成場上所有擺放點（判定不變：物品只從點來、總發數守恆）。Linux 第一次跑時就是這一條失敗（`linux1.log`：`[pu-conservation] (d) an item no point placed`），改後通過。
- 驗證（這一輪起照算力分工在 Linux 主機 `~/Workspace/gyo2-weapon-switch`，gcc-14，`ci-linux` preset）：
  - `cpu|shader` 277／277（`linux2.log`）；警告門檻 New 0。
  - Lavapipe（Xvfb）的 `gpu` 15／15。
  - network 標籤：`match`、`match_load_threads` 過；`match_process`、`gateway_client` 因為主機 configure 時 go 不在 PATH 而沒跑成（ctest 的 go 路徑是空的），照 ctest 的命令手動帶 `~/Workspace/Runtime/go/bin/go` 跑：兩個都過；Go `services/...` 全過。
  - 突變（D184：這一輪的改動與合併時解的衝突、被改的測試、新加的一條 `pvp-ws-training-ak-not-placed`）：5／5 killed（`mutant-selection3.txt`、主機的 `mutations-linux.log`）。
  - L1：`eb5cf68b`（run 46653228497）linux-x64、macos-arm64、windows-x64 success，CI gate success。

## 拔槍途中可以換（`v8-arch-gyo2-weapon-switch-draw-interrupt`）

- 使用者原話「拔槍途中可以換」：拔槍期間 `select` 指到另一個有武器的格，就從那一步開始收起正在拔的那把、再拔新的；收槍期間仍然不理。宣告第 4.2 節規則 4 與第 0.6 節加註。
- 照 AGENTS §2.5：先把 `[ws-busy]` 的案例改成新規則（「收槍時的 select 不理；拔槍時的 select 會再換」，兩個模式各跑），修前在 Linux 失敗（`build/evidence/gyo2-weapon-switch/linux/repro-draw-interrupt-before.txt`：`target 0 == 1`），再改 `SwitchWeapons` 開始換的條件（`Ready(now)` → `target == 0`）。
- 突變：`pvp-ws-busy-select` 照新程式更新；新加 `pvp-ws-draw-interrupt-ignored`（拔槍途中的 select 不理）。
- 驗證（Linux 主機，gcc-14）：`cpu|shader` 277／277、警告門檻 New 0、Lavapipe `gpu` 15／15、network 4（`match_process`、`gateway_client` 手動帶 go）、Go `services/...` 全過（`linux/linux3.log` 等）。
- 突變（D184：換槍規則的 `pvp-ws-*` 全部、`find` 在這次改動範圍、測試被改；`mutant-selection4.txt`）：13 條。第一次 12／13，`pvp-ws-busy-select` 存活——測試在收槍期間按的是手上那一格（本來就不理），分不出「收槍期間被打斷」；改成收槍期間一直按著目標格（正確的程式不會重來，突變會每一步重新開始收槍），重跑 2／2 killed（`mutations-linux5.log`），合計 13／13。
- L1：`5bf694fd`（run 46669668627）linux-x64、macos-arm64、windows-x64 success，CI gate success。

## 試玩包（使用者「給我打一個能玩的包，我看槍的大小」）

- 主 checkout 的 `build/evidence/gyo2-playtest-kit-20261201/`（git 不追蹤）：Mac 的 Client 與 Match（`c6d21ffd` 的程式；之後到 `5bf694fd` 只改測試與文件）、組好的資源、`play.command`、`README.txt`。
- 遊戲沒有直接進單機訓練圖的參數，單機房固定 core_pvp（沒有擺放點），存檔批也還沒合（進場空手）：所以 `play.command` 在本機開 Match（`--arena pvp_training_v1 --mode sandbox`），Client 用 `--connect` 連進去；`./play.command 2` 開兩個視窗看對方手上的槍。
- 檢查：`GYO_PLAYTEST_CLIENT_ARGS="--frames 600 --verbose"` 加逾時跑一個與兩個 Client 的版本，都進到訓練圖（`playing`）、沒有錯誤、程序都結束（log 在 `build/evidence/gyo2-weapon-switch/playtest-kit-check/logs/`）。槍的縮放沒動。

## 試玩後的兩個修正（2026-12-02）

- **地上的物品與靶子在實際的 Client 上沒有畫出來**（使用者：「我沒看到槍，我只看到門」）。
  - 查法：經真正的 UDP 連真的 Match 執行檔，Client 端有 6 件地上物品與 6 個擺放點（`build/evidence/gyo2-weapon-switch/udp-probe/probe.txt`）——Match 與複製沒問題；在 Mac 上把擺放點移到正前方截圖，地上仍是空的。
  - 原因：`GroundView`／`TargetView` 在交換時直接 `world.Insert` 箱子的 `Transform` 與 `Mesh3d`；World 自己的 insert 不走 hook，`GlobalTransform` 沒有補上，`mesh_render` 只畫有 `GlobalTransform` 的 `Mesh3d`。門是 System 裡 `Spawn` 的（有 hook），地圖是 `Place` 兩個一起插，所以看得到。I2 與靶子那一批的缺陷；I2 的 client 測試只看 `Mesh3d` 在不在。
  - 使用者選「併進 #384 修」。照 §2.5：client 測試加 `GlobalTransform` 的檢查（`[pu-drawn]`、`[pvp-target-drawn]`），修前兩個都失敗，再和 `Transform` 一起插 `GlobalTransform`。Mac 實機截圖：色塊與紅色靶子都畫出來了。突變加 `pvp-ground-box-not-placed`、`pvp-target-box-not-placed`。
- **AK 第一人稱不在畫面裡**（使用者：「第一人稱的AK沒有出來」）。擺放初值原本對齊 `main_j`，但 AK 是剛體、沒掛在 `main_j` 上（AK 片段裡整副手臂比 Nailer 的低約 1.1 m，繞著槍的原點擺），AK 落在畫面下緣之外。改成對齊兩邊 Idle 第 0 幀的右手 `RightHand1`（`placement/HandProbe.cpp`、`hand-output.txt`）。`[ws-ak-placement]` 加「大部分在畫面內（上下與 16:9 的左右）」，舊值失敗、新值通過。我先前寫的測試只看「在相機前、中心偏下」，沒抓到。
- **AK 第一人稱的槍口朝左**（2026-12-02 第二次試玩，使用者：「你槍口完全不對位置呀」，附截圖：槍和雙手整組橫著，槍管朝左、槍托朝右）。
  - 原因：上一條只對齊了位置，旋轉沿用 Nailer 的 `[8.2115, 180, 0]`。AK 的錨點是模型根節點，槍管沿 +X（槍管零件 x 0.42～0.63）；Nailer 的 `main_j` 軸向不同。第三人稱的 grip 我做過軸對應，第一人稱漏了。
  - 照 §2.5：`[ws-ak-aim]` 加「槍管沿視線（z 方向的長度大於 x、y）、在整把槍的前面」，舊值失敗（槍管 x 0.209、z 0.031），改 `rotation_degrees` `[0, -90, 0]`、`offset_meters` (0.146573, -0.168916, 0.737641)（右手仍對到 Nailer 的右手位置）後通過（槍管 z 0.209，整把槍 z 0.36～1.37 m）。沒照搬 Nailer 的 8.2° 傾角（AK 會槍口上翹 8°）。
  - Mac：client 85／85、world 137／137。突變加 `pvp-ws-ak-viewmodel-sideways`（轉回 Nailer 的角度），killed。試玩包換上新設定，加逾時跑過：進到訓練圖、沒有錯誤、程序結束。實際拿 AK 的畫面還沒看過（我撿不了槍）。
- **AK 往後拉**（使用者看了 `f7971c3f` 的畫面：「槍的位置方向對了。但是你得往後移動」）。右手對齊 Nailer 時，槍推在手臂伸直的距離（右手離鏡頭約 0.6 m、槍托末端 0.36 m）。整組往鏡頭拉近 0.3 m：`offset_meters` z 0.737641 → 0.437641，整把槍 z 0.06～1.07 m，`[ws-ak-placement]`、`[ws-ak-aim]` 通過。拉近的量是我定的。試玩包換上、加逾時跑過。
- **照參考圖再往後**（使用者：「位置還得往後一些」，附 CS2 的 AK 參考圖）。參考圖看不到槍托，機匣尾端出畫面右下；準星量到 NDC (0.215, -0.17)。深度再往後 0.15 m（z 0.437641 → 0.287641，槍托退到鏡頭後面），再在測試裡暫時印出槍口（槍管最前端）的 NDC（0.171, -0.177），x 往右 0.0377 m、y 微調後為 (0.215, -0.170)：`offset_meters` (0.184273, -0.165416, 0.287641)。
  - **改判定的檢證**（`[ws-ak-placement]`）：
    1. 守的性質：第一人稱的 AK 看得到、在畫面內，不會像第一個初值那樣掉到畫面下緣外。
    2. 放寬：拿掉「整把槍都在近裁切面前」，「3/4 在畫面內」放寬成「至少一半在畫面內」。步槍的槍托本來就退到鏡頭後面（參考圖），這兩條是我定初值時加的前提，不是需求。
    3. 收緊：新加「槍管整段在近裁切面前，而且全部在畫面內」（瞄準的那一端要看得到）。
    4. 放寬的性質由別的判定守住：第一個初值（AK 在畫面下緣外）由新的槍管條件抓到——突變 `pvp-ws-ak-viewmodel-below`（offset 換回那個值）killed；朝向由 `[ws-ak-aim]` 守（`pvp-ws-ak-viewmodel-sideways` killed）。
    5. 證據：`tests/object_fps_pvp/client/ClientTests.cpp` 的 AK 第一人稱測試；新值下整把槍有 1312／4864 個點在畫面外（槍托），槍管 0／120。
- **放低、延長線對準準心**（使用者：「占的視野太多了，還是說是分辨率的問題？」）。不是解析度（畫面比例只看視角與寬高比）。我改用暫存區的臨時 Client（空手時顯示 AK，用 `--content` 換設定，只截它自己的視窗；不 commit）截圖給使用者挑：三種遠近（使用者選現在的距離），再三種放低（使用者選「抬 7°、整把往下 3 cm」），再要「槍口的延長線對準準心」。截圖與腳本在 `build/evidence/gyo2-weapon-switch/ak-fps-distance/`。
  - 定值：槍管前端在相機 (0.1827, -0.1113, 0.9185) m，指向視線中軸上 1.825 m 的點（上抬 6.86°、往內 11.40°）：`rotation_degrees` [-149.336, -76.7208, 148.6504]、`offset_meters` (0.304093, -0.285369, 0.316210)。
  - 測試 `[ws-ak-aim]` 加「槍管延長線在畫面上通過準心（離準心 < 半高的 2%）」：只抬不轉的值失敗（0.159），新值通過（0.003）。
  - 使用者：「這個不用突變，我後續會做一個工具來調整，你用突變，我修改直接炸了」「射釘槍也是這樣」。拿掉綁數值的突變 `pvp-ws-ak-viewmodel-sideways`、`pvp-ws-ak-viewmodel-below`；Nailer 第三人稱握法寫死數值的兩處測試（ClientTests 的整個 grip 矩陣、InventoryRulesTests 的 translation.y／rotation[1]／scale）改成讀各武器的 `world/character.json` 再組矩陣比對（`[ws-grip-composed]`），守的是「握法照檔案的平移、旋轉、縮放組出」這個機制；突變 `pvp-ws-grip-unscaled` 的 expect 改指它。
- **測試守機制、對每把武器都跑**（使用者：「機制應該只有一個吧」「這個機制，應該適應未來不斷增加的武器，而不是單獨適配這2個」；外觀檢查選「拿掉，交給工具」）。
  - 拿掉看數值的檢查：Nailer 的「idle 在相機前、右下」測試、AK 的槍管朝前／在畫面內／延長線過準心（`[ws-ak-placement]`、`[ws-ak-aim]`）。「延長線通過準心」記在宣告 0.6 節，當作工具要支援的要求。
  - 改成對武器表（`weapons.json`）每一把都跑、不寫武器名：第一人稱擺放（照 rotation 轉、錨點落在 offset；新測試）、第三人稱握法（照各自 `world/character.json` 組矩陣，`[ws-grip-composed]`）、手臂跟著片段（原本只看 Nailer、要求蒙皮）、沒蒙皮模型的零件掛在片段驅動的節點上（原本只看 AK，`[ws-rigid-*]`）、零件數與「只有手上那把顯示」（原本寫死 AK）。材質的「每個模型幾張」改成「讀材質的模型至少有一張」。
  - 情境測試照舊拿具體的武器當道具（開槍的後座力、按 2 換 AK）。
  - 突變：`pvp-viewmodel-unturned` 改指新的擺放測試，新增 `pvp-viewmodel-anchor-ignored`（錨點沒扣掉）；都是針對程式機制、不綁數值。
- **AK 第三人稱握法重算**（使用者試玩截圖：AK 槍管朝上、比人還大）。原因：(1) 我把 AK 的長軸對到 Nailer 包圍盒的長軸，那是 Nailer 的握把方向（直的），不是槍管；(2) 握法的縮放乘上手骨的世界縮放（站姿量到 3.245），`scale` 1 等於 3.2 m。改法：在測試裡暫時量站姿（持槍瞄準、仰角 0）下 `hand_r` 的世界矩陣（不 commit），讓 AK 的 +X（槍管）對角色前方 +Z、+Y 對上方，握把（一人稱片段裡右手的點）放在手腕前 7 cm、下 3 cm，世界大小 1：`translation` [-0.01651, 0.064925, 0.006073]、`rotation_xyzw` [-0.4465559, -0.5265101, 0.4558387, 0.5617706]、`scale` 0.308163（＝1／3.245）。槍口約在角色前方 1.14 m、高 1.45 m。臨時 Client 兩個視窗互看沒對上視角，畫面沒看過，交使用者看。初值；姿勢會依武器改（使用者：第三人稱依持握狀態切換姿勢與動畫，已轉主會話開研究卡；空手揮拳另有任務卡）。
- **AK 第三人稱往後 12 cm（過渡值）**（使用者看了 `1dc99ada` 的畫面：「握槍姿勢完全不對」）。右手原本握在槍托與機匣的交界，往後移 12 cm 後握在握把上：`translation` [-0.017619, 0.028597, -0.000748]。身體仍是手槍姿勢（使用者：「我要的不是手槍的握持姿勢」）——角色只有 `Pistol_*` 片段，握法的數值改不了身體；步槍姿勢等研究卡（PR #409）的 Q1～Q5 由使用者在主會話決定後另開卡。使用者：「照你的建議，先 commit 握法當過渡值」。
- **L1 windows-x64 的警告門檻失敗**（`b08b77cd`，run 46804101934；主會話轉來）：新加的 MSVC `C4456`——`ClientTests.cpp` 握法測試的外層迴圈 `i` 被內層的 `i` 遮住（`34950afe` 改成逐把武器時加的）。外層改名 `weapon`。Mac 的 clang 沒報（沒開 `-Wshadow`）；`34950afe` 的 L1 被之後的推送取消，所以那時沒抓到。
- L1：`46cac61d`（run 46814620707）linux-x64、windows-x64、macos-arm64 success，CI gate success。Linux 主機的重跑與完整突變：主機離線，使用者在外面，等使用者的話再跑。
- 驗證（Linux 主機，gcc-14，`ce3dbecb`，2026-12-02 使用者「到家了，Linux is OK」後）：`cpu|shader` 277／277（`linux/linux6.log`）、警告門檻 New 0、Lavapipe `gpu` 15／15、network 2（`match`、`match_load_threads`）、Go 的 network 三個與 `services/...` 全過（`go-network7.log`、`go-services7.log`）。之後使用者改規則：主機上只能用 docker、不碰實機（「以後你只能用linux的docker」「別碰我的實機」），在主機目錄裡開的完整突變交使用者處理，結果沒有取回。
- **完整突變（PR 線合併前，D184）改在主機的 docker 跑**：`docker --context gyo-linux`、映像 `gyo-linux-toolchain:l1-20261112`、原始碼用 `git archive ce3dbecb` 送進 named volume `gyo-384-src`，容器 `gyo-384-mut`（log 在 `linux/docker-384/`）。容器內 configure／build 成功、警告門檻 New 0；`ctest --preset ci-linux` 276／277，失敗的 `build.ci` 是環境造成——`git archive` 沒有 `.git`，呼叫 `git rev-parse` 的測試都報 `not a git repository`（主機 checkout 的 linux6 是 277／277）。映像的 Go 是 1.23，go.mod 要 1.24，`GOTOOLCHAIN=auto` 在容器內從 proxy.golang.org 取 1.24。
  - 目錄 519 條：517 killed，2 條沒殺掉。
  - `pvp-item-weapon-not-in-table`（`wrong_failure`）：這批造成的。突變把每個物品的武器都設成第 0 把，只有一把武器時剛好等於「查不到時當第一把」；這批在訓練圖加了 AK 與步槍彈，突變下 AK 也變成 Nailer，正常內容先因「彈數超過彈匣」載入失敗，訊息不對。改成只改查不到的分支（查不到時當第 0 把），和突變的 `what` 一致；測試與 `expect` 不動。重跑 killed。
  - `pvp-solo-moves-ignored`（`build_failed`）：這批之前就壞了。`replace` 用的 `PlayerInput::ready` 在 merge base `5c921400` 已經不存在，與這批無關；沒改，回報主會話。
  - 合計：518／519 killed，1 條是既有的建置失敗。容器跑完已刪；volume `gyo-384-src` 留著，合併後刪不刪由使用者定。
- **合併前跟上 gyo2**（主會話：`51281bda` 沒有 #406、#407、#408、#409、#403 之後的程式）：一般 merge `origin/gyo2`（`dfdf7600`）→ `2659bf0e`，沒有衝突；merge 帶進來的檔和這批改過的檔沒有交集，也沒碰 `object_fps_pvp` 的程式、測試與資源，突變的檔都沒被改、519 條的 `find` 仍唯一，照 D184 不重跑突變。Mac：test preset 全部建置、`cpu|shader` 285／285。
- L1：`2659bf0e`（run 46933468339）第一次 linux-x64、windows-x64 success；macos-arm64 在 #403 帶進來的「file watching off」那步 configure 時 FetchContent 的 clone 沒有回應（`fast_float` 之後），跑滿 2 小時被取消（`build/evidence/gyo2-weapon-switch/l1-46933468339-macos-cancelled.log`；同一個 job 的建置與 `cpu|shader` 都 success）。`gh run rerun --failed` 第二次 macos-arm64 success，CI gate success。
- 驗證（Linux，`ea80df36`）：`cpu|shader` 277／277（`linux/linux5.log`）、警告門檻 New 0、Lavapipe 15／15、network 4（go 的兩個手動帶 go）。突變（D184：新的兩條與被改的三個 client 測試的突變）8／8 killed（`mutant-selection5.txt`、`mutations-linux6.log`）。
- 試玩包換成修好的執行檔，加逾時跑過：進到訓練圖、沒有錯誤、程序結束。
- L1：`5a4032c8`（run 46694373921）linux-x64、windows-x64 success；macos-arm64 兩次因 runner 容量不足沒被接走而取消（「not acquired by Runner … capacity constraints」），`gh run rerun --failed` 第二次後 success；CI gate success。

## 和宣告不同、或是規則的選擇（給使用者知道）

- 拔槍期間的 `select`：實作時原本不理（設計審查 #11），交使用者後定為 B「拔槍途中可以換」（HANDOFF `v8-arch-gyo2-weapon-switch-draw-interrupt`），見下一節。
- 撿起：空手撿到武器直接拿在手上、不經收槍拔槍（主會話同意，I2 合併後由 I2 做）。
- HUD 顯示物品 id（物品定義沒有顯示名；要顯示名得改 S2）。

## 沒做的與未確認

- 擺放初值沒看過畫面；使用者看畫面再調。觀察：Nailer 第三人稱的 `scale` 0.107491 是 11-29 改公尺之前的值，乘上之後在手上約 3×11×10 cm；AK 照 1 m 的實際大小畫，兩者差很多，看畫面時一起確認（`build/evidence/gyo2-weapon-switch/placement/README.md`）。
- 審查的其他意見沒處理、留著：純粹審查 4（換槍的拔槍和新生命的拔槍兩套時間）、5（表現層型別放在 sim／world）、6（數字鍵＝格號寫死、`KeyCode` 連續）、7（`weapon.json`、`presentation.json` 改形狀但 version 不動）、8～10、T3、T4；設計審查 #6～#8、#10、#12。
- 換槍途中目標格的武器消失時（這批碰不到）：舊槍留在手上、不經拔槍（設計審查 #10），撿丟那一批定規則。
