[English](README.en.md) · [繁體中文](README.zh-Hant.md)

# GYO-Engine

GYO は C++20 のゲームエンジンです。中心は ECS（Kernel）で、時間、入力、窓、資産、描画、UI、音、物理、ネットワークなどの機能を、製品が選ぶ Module として提供します。エンジンライブラリはゲームと設計ツールへ静的リンクします。ゲームのルールとコンテンツはゲーム側が所有し、エンジンは特定のゲームやツールへ依存しません。

ゲームを作る人は、まず[開発者ハンドブック](docs/handbook/README.ja.md)を読んでください。

## ディレクトリと責務

| ディレクトリ | 責務 |
|---|---|
| `engine/` | エンジン。`core/`（OS、数学、時間などの土台）、`ecs/`（Kernel）、`orchestration/`（Product と World の組み立て）、`modules/`（選んで使う機能） |
| `plugins/` | 第三者のもの（SDL、Dear ImGui など）をつなぐ Plugin。製品が選んだときだけビルドする |
| `config/` | 登録表：`games.csv`、`tools.csv`、`modules.csv`、`plugins.csv` |
| `games/<game>/` | ゲームのコードと最小限のプロジェクト宣言。ゲーム固有の Go service もここに置く |
| `assets/<game>/` | ゲームのコンテンツ、catalog、`content.json` |
| `tools/<tool>/` | 設計ツール（マップ、音、モデル、資産、アイテム、UI）。補助の Python script もここにある |
| `examples/` | 製品がエンジンをどう使うかを示す例のプログラム（エンジンでもテストでもない。`GYO_BUILD_EXAMPLES`、既定は `BUILD_TESTING` に従う） |
| `tests/common`、`tests/<project>` | エンジン共通とプロジェクト固有の検証 |
| `build/cmake`、`build/ci` | ビルド、統合、パッケージの支援 |
| `build/acceptance/` | 製品の外側から実行する、共通およびプロジェクト固有の受け入れ検証 |
| `build/target/` | Git 管理外のビルドツリー、実行可能な製品、ログ |
| `docs/`、`third_party/` | 設計文書と、固定した版の依存パッケージの wrapper |

`build/` 全体を削除しないでください。管理対象の開発支援コードが含まれます。

## ゲームをビルドする

CMake 3.30 以降、C++20 compiler、Ninja、Python 3 を使用します。Windows は x64 MSVC 開発環境を初期化してください。依存ソースは build tree に取得します。shader compiler はエンジンが管理し、`sdl_gpu` Plugin（`plugins/sdl_gpu/shader_tool`）と一緒に host 用としてビルドします。

`config/games.csv` でゲームと対象 OS を有効にし、リポジトリのルートから実行します。

```sh
cmake --preset dev -DGYO_GAMES=object_connect -DGYO_TOOLS=
cmake --build --preset dev --target gyo_object_connect
```

ビルド状態は `build/target/_build/dev`、実行可能なゲームは `build/target/object_connect/bin` です。ゲームは実行ファイル相対の `assets/object_connect` だけを読みます。実行にソースツリーは要りません。

`dev` は tests、パッケージ、設計ツールを無効にします。ゲームは tests、CI コード、設計ツールに依存しません。窓も GPU も要らないエンジン部分の検証は次の通りです。

```sh
cmake --preset core
cmake --build --preset core
ctest --preset core
```

有効なすべてのゲーム、既定のツール、すべての Plugin とその tests は `test` preset でビルドします。GPU を使う検証には、対応する描画環境が必要です。

## 設計ツールとアセット

```sh
cmake --preset dev -DGYO_GAMES= -DGYO_TOOLS=ui_editor
cmake --build --preset dev --target gyo_ui_editor
```

ツールは `build/target/toolchain/bin` に組み立てます。ツールはデータを書き出し、ゲームはそのデータだけを読みます。ゲームはツールがなくても動きます。

アセットは `assets/<game>/` に置き、catalog に登録します。ビルドが catalog に従って組み立て、処理が必要な形式（shader、貼図など）は、製品が選んだ Module や Plugin の処理器が変換します。ローカルと CI は同じ経路を使います。ゲームの CMake にアセットのルールは書きません。

新しいゲームの作り方とコピーの手順は[ゲームの作成とコピー](docs/creating_games.md)にあります。

## 統合と公開

ゲームは `games.csv`、ツールは `tools.csv` で選び、ディレクトリから推測しません。必須のプラットフォームは windows-x64 と linux-x64 です。macos-arm64 は、master への合併の後に選択の workflow で確かめます。

`Prepare Release` は公開ライン（`tools` または一つのゲーム）を選んで commit を固定し、ビルドと検証をして、tag と Draft Release を準備します。Draft の公開は別の操作です。配布物は実行ファイル、アセット、runtime 依存物だけで、Engine SDK やソースコードは含みません。手順は[公開手順](docs/releasing.ja.md)にあります。

## 設計資料

- [開発者ハンドブック](docs/handbook/README.ja.md)：使い方、Module の目録、example の読み方
- [Engine アーキテクチャ文書の入口](docs/architecture/README.md)：Design Invariants、層と依存、命名、現況
- [リポジトリの構成とビルド](docs/architecture.md)
- [Module ごとの契約](docs/architecture/target/v2/README.md)
- [エラー処理の契約（Result／Error／Assert）](docs/architecture/error-handling.md)
- [コンポーネント横断ルールの登録](docs/cross-component-rules.md)
- [ツールの登録と選択](docs/tool_projects.md)
- [公開手順](docs/releasing.ja.md)

現在有効なゲームは、2D パズルの `object_connect` と、ネットワーク対戦の `object_fps_pvp` です。どちらも独立したプロジェクトで、一つを削除してもエンジンと他の製品は成り立ちます。
