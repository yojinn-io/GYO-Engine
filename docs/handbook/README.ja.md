# GYO 開発者ハンドブック

GYO2（`gyo2` ブランチ）の Engine を使って、ゲームやツールを作る人のための手引き。
図書管理員（文書の定期点検を担う会話）が保守する。

## この手引きと他の文書の分担

| 文書 | 何を書くか | 正本 |
|---|---|---|
| この手引き（`docs/handbook/`） | 使い方：何をどの順で書けばよいか、最小のコード、どの example を読めばよいか | 使い方の説明 |
| `docs/architecture/target/v2/<module>.zh-Hant.md` | 各 Module の契約：Design Invariants、Replacement Criteria、Data Contract | 契約と約束 |
| `docs/architecture/target/v2/HANDOFF.md` | GYO2 線の現況と決定の経緯 | 現況と決定 |
| ソースコードのヘッダ | API の正確な形とコメント | API |

この手引きは契約を書き直さない。約束が必要なところでは、`target/v2/` の該当文書へリンクする。
手引きとソースが食い違うときは、ソースが正しい。見つけたら図書管理員に知らせる。

## 読む順番

```text
目的                      読む順
Engine を初めて使う       01 → 02 → 03（必要な Module だけ） → 04
ゲームを作る作者           02 → 04 → 03
Module を書く人           01 → 02 §5（登録ユニット） → 03 → target/v2 の該当文書
example を読みたい        04
```

## 目次

| ファイル | 内容 |
|---|---|
| [01-engine-overview.ja.md](01-engine-overview.ja.md) | Engine の全体像：層、Kernel（ECS）、編排層、Module と Plugin、登録表 |
| [02-author-guide.ja.md](02-author-guide.ja.md) | 作者の手引き：ゲームの作り方、World の組み立て、System の書き方、エラーとログ |
| [03-modules.ja.md](03-modules.ja.md) | Module の目録：分類ごとに用途、Product への入れ方、関連する契約文書 |
| [04-examples.ja.md](04-examples.ja.md) | example とゲームの読み方：何を示すか、どこから読むか、まだ無い example |

## 書き方の約束（この手引きの保守者向け）

- 現況はソースから取る。dev_log や古い計画は当時の記録であり、現況の出所にしない。
- コードを引用するときは `ファイル:行` を付ける。行は `gyo2` の該当コミット時点のもの。
- 例のコードは、リポジトリの example か Test にあるものを優先して引用する。新しく書く場合は、
  `examples/` に実際にビルドされる example として置き、手引きからはそれを引用する。
- 技術用語は Engine のヘッダとコメントの英語表記に合わせる（World、System、Resource、Message など）。
- 確認した時点：`gyo2` の `47e107901`（2026-12-10）。
