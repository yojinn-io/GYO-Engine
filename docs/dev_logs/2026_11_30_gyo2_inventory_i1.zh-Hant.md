# 2026-11-30 I1 武器實體掛在玩家的裝備欄（`v8-arch-gyo2-inventory-i1`）

Owner：任務卡（原 W1 卡）。分支 `claude/infallible-mayer-554ad2`（PR #390，開向 `gyo2`）。作者 Opus 5.5／high。宣告：[inventory-i1-declaration.zh-Hant.md](../architecture/target/v2/inventory-i1-declaration.zh-Hant.md)、[inventory-integration-declaration.zh-Hant.md](../architecture/target/v2/inventory-integration-declaration.zh-Hant.md)。

## 前提（使用者的決定，經主會話轉達）

1. 「#390 照推薦，核准」（HANDOFF `v8-arch-gyo2-inventory-i1-approved`，head `9481047b`）。
2. 修訂 10（`weapon.json` 兩層）：「OK沒問題。」（`v8-arch-gyo2-inventory-i1-two-layer-confirmed`，head `bcab3b9c`）。
3. 開工條件：#387、#393 合併（#393 merge commit `d4faaa33`）。開工時 `git merge origin/gyo2`（`de854432`，README 的衝突兩邊都留）。
4. 算力分工（主會話）：建置、測試、突變在 Linux 主機（gcc-14，preset `ci-linux`）；Mac 只跑 Metal。

## 做了什麼

（實作完成後補全；見下面各節。）

## 核心 PvP 結果不變的證明（宣告第 6 節）

- **第 0 步**（`4af8a11f`，單獨一個 commit）：`CorePvpScript` 多印 `res` 行（每個玩家依 `userId`：身體、生命、拿著的那把的彈匣與時序、`ShotRecord`／`HitRecord`（編號換成 `userId`）、累計裝進彈匣的發數）。Client 只印自己玩家的武器行。
- **基準的累計裝彈數**：最多 12 發（每個玩家），不超過 240，停止條件 1 沒有觸發。
- **比對**（Linux 主機，gcc-14，同一台機器）：`res` 行與 coverage 行 **14003 行逐位元組相同**；子彈守恆（「240 − 身上的備彈總數」＝「累計裝進彈匣的發數」）在權威端（lone、fall、land、net m、local）**1960 行全部成立**。證據：主 checkout `build/evidence/gyo2-inventory-i1/`（`step0-base.txt`、`head1.txt`、`ab_res.py`）。
- **在哪跑**：宣告寫 macOS；照主會話的算力分工改在 Linux 主機跑（浮點只在同一台比，兩邊都在 Linux）。
- **probe**：base（`4af8a11f` 的 `CombatRules{}`）與 head（`LoadGameContent` 的武器表第 1 把、角色的 `health`、每個模式的 `death`）的 11 個值逐位元相同（`%a`）。證據：`probe-base.txt`、`probe-head.txt`、`probe_*.cpp`。
- **允許不同的**：每一幀的權威 digest（組成變了）、實體編號、`--report` 的 protocol hash 與 `DatasetReport`、`rulesDigest`／`characterDigest` 的值（照宣告第 6 節）。
