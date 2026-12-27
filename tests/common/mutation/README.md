# ミューテーションの清単：具体的な基準

ミュータントを加える具体的な基準。Test の判定を変える場合は、`agents/navigator.md` の検証者（判定を変える変更の説明を確かめる）に従う。
出所：`docs/architecture/target/v2/kernel-mutation-prune-report.zh-Hant.md` 第 6 節（使用者 2026-11-19 承認、`v8-arch-gyo2-move-bs-mutants`）。

## 残す基準（使用者 2026-12-28、`v8-arch-gyo2-mutation-keep-few`）

ミュータントは、既定では清単に残さない。確かめたあとに残って守るのは Test である。

- ふだんは、変更した行の自動生成（下の「選択」の auto）で確かめる。これは清単に入らない。
- 宣言の条文を手書きのミュータントで示すときは、主 checkout の `build/evidence/mutation-temporary/<ブランチ名>/mutations.json`（git では追跡しない）に書き、コードを commit してから本機で `run_mutations.py --build-dir <ビルドのディレクトリ> --catalog <ファイルの絶対パス>` で走らせる（`container_run.py` は commit した清単しか読まない）。結果はふだんどおり台帳に入り、生き残りは `ledger.py unclassified` に出る。id、改変、捕まえた Test、走らせた commit を PR の承認ページに書く。
- 清単に加えるのは、次の二つがどちらも成り立つときだけ。承認ページに一つずつ理由を書く。
  - 自動生成のミュータントでは代わりにならない（今回の上限で切られただけのものは当たらない）。
    代わりになるのは、同じ性質を守る Assertion を失敗させるものだけ。同じ行にあるだけでは足りない：境界を一つずらすだけ、振る舞いが変わらない、
    コンパイルできない、正常な経路の手前の Assertion で止まる、のどれかなら代わりにならない。例：版の比較を取り除く改変と、比較の向きを逆にする改変。
  - 壊れたときの害が大きい。次の三つに限る。
    - **保存データ**：プレイヤーの保存データが読めなくなる、失われる、変わる。Tool や Service が書くファイルは、作者が作ったもの（場面、地図、UI document など）を損なうときだけ当たる。
    - **Network protocol**：両端が互いに読めない、版・内容・指紋の食い違いを拒まない、正しい相手を拒む、Client と Match の結果が食い違う（Rollback を含む。見た目の滑らかさだけなら当たらない）。
      内容の digest は、種類ごとに代表の一つだけを残す。
    - **Kernel の保証**：次の表のどれかが、黙って壊れる（失敗として表に出ない）。

どちらにも当たらないもの：エラーの文、診断、trace、統計、一覧、起動時の検査の報告漏れ、余分な変更の印、必要のない所で失敗する Assert、調整値、見た目。
害が大きくても三つに当たらないもの（安全、私有のデータの漏れなど）は残さない。加えるかはユーザーが決める。

| Kernel の保証 | 壊れたとみなすもの | 条文（`kernel.zh-Hant.md`） |
| --- | --- | --- |
| 順序 | 同じ登録から違う Plan ができる、宣言した前後や同期点での適用の順序が崩れる | DI-KS 3、5、9、19 |
| 正味の結果 | 同期点のあとの Component、Resource、hook が、記録した変更と合わない | DI-KS 9、11 |
| 身元 | Entity の id が重なる、別の Entity を指す、受け入れてはならない生成が通る | DI-KS 4、9 |
| 走査中の構成 | 普通の System の実行中に、走査する構成が変わる | DI-KS 18 |
| World の要約 | 同じ状態から違う `Summary` が出る、違う状態を見落とす | DI-KS 27 |
| Restore | 戻した状態が、保存した状態と合わない | DI-KS 12、33 |
| Thread | 検査を取り除くと、二つの Thread が同じ World や `threadBound` の Resource に黙って同時に触れる | DI-KS 14 |
| 誤り | Err か Interrupted が呼び出し元に届かない | DI-KS 2、17 |
| 変更の印 | 書いたのに、書いたと印が付かない | DI-KS 28、39 |
| 関係 | 両側が食い違う、目標が消えたときの処理が宣言と違う | DI-KS 30～32 |
| Message と Event | まだ読んでいないものが失われる、違う相手に届く | DI-KS 10 |

決める人、総数の上限、この規則が覆わないものは `card-flow.zh-Hant.md` 第 4.3 節にある。

下の「加える基準」は、清単に加えるものにだけ当てる。守衛の Script（基準 4）も、まず上の二つを満たすものだけを残す。

## 加える基準

1. **一つの改変に一つのミュータント**：find と replace が同じミュータントが清単にあれば、新しく立てない。
   別の Test case や別の Assertion も同じ改変を捕まえることを示すときは、既存のミュータントに合わせる（下の「合わせ方」）。
   `what` に書くだけでは足りない（`what` は実行されない）。
   前の Test case が実行を中断させる（`GYO_ASSERT` の abort など）ために後の case まで届かないときにだけ、別に立てる。
2. **Version と Format の定数**：定数ごとに一つ。版を上げるときは、そのミュータントの find と expect を書き換える。バッチごとに加えない。
3. **Design Invariants の条文と判定項目**：独立に誤りうる決定（一つの条件、順序、既定値、エラーの種類、「しないこと」）ごとに多くても一つ。
   expect は、その決定を守る Assertion を指す。
   加えるときは「それが捕まえる誤りを、清単のどのミュータントも捕まえない」ことを書く。書けなければ加えない。
4. **守衛の Script**：
   - 規則ごとに三つ：規則全体を無効にするもの、実際のツリーでの陽性対照、fail closed。
   - 規則の中で独立に誤りうる分岐またはリストごとに一つ。
   - 走査の読み方（Comment、BOM、改行、属性など）のミュータントは、実際に見落としが起きた後にだけ加える（観測された Pressure）。
     加えたものは「読み方にすぎない」という理由で退けない。
   - リストの各項目は自己テストで一つずつ確かめる。リストのミュータントは一つでよい。
6. **敵対的な検査の結果**：「壊しても検出されない箇所」が見つかったときは、まず分ける。
   捕まえる Test がないなら、Test を加え、ミュータントで一度確かめる（残すかは「残す基準」）。
   別の Test case も捕まえるべきなだけなら、1 に従い既存のミュータントに合わせる。
7. **機能を取り除く変更**では、同じ変更でそのミュータントを退ける。
   Design Invariants の条文、判定、機構を取り除く・書き換えるときは、その条番号を `git grep` で `guards`（9）から探し、
   見つかったミュータントを一つずつ退けるか、`guards` の指し先を新しい対象に変える。
8. **バッチごとの確認**：合併の前に、そのバッチで加えたミュータントを 1〜4 と 9 に照らして確かめ、数と理由を PR の説明に書く。
   加えたものは一つずつ、「残す基準」の二つの条件を承認ページに書く。
9. **守る対象（`guards`）**：ミュータントを加えるときは、`guards`（文字列の配列）に守る対象を書く。必須。
   対象は Design Invariants の条文、判定、宣言の節で、複数でもよい。
   形式は「文書名（`.zh-Hant.md`／`.md` を除く） 条番号」で、条番号はその文書の書き方のまま（例：`"world-time WT-3"`、`"kernel DI-KS 18"`、`"time-events-declaration 判定 3"`）。
   `what` は「何を捕まえるか（ほかのミュータントが捕まえないもの）」、`guards` は「何のために置いたか」を書く。
   理由：守る対象が書いていないと、条文や機構を取り除くときに関係するミュータントを探せず、退けられない（7）。
   `guards` のない既存のミュータントは、触ったとき（find／expect の書き換え、合わせ方、退役の判断）に補う。

## 合わせ方

既存のミュータント Y に、同じ改変を捕まえる別の case を合わせるとき：

- `cases`：Y の case に、加える case を足す（doctest の `-tc=` にそのまま渡る、コンマ区切りのリスト）。
  runner は各フィルタが Test case を一つ以上選ぶことを `-c` で確かめ、選ばないフィルタがあれば `no_case` と報告する（Test 名のコンマは `\,` と書く）。CI の `catalogs`（`catalog_finds.py`）も、repo のどの `TEST_CASE` も選ばないフィルタで失敗する。Test の名前を変えたら、同じ変更で `cases` も書き換える。
- `expect`：どの文も失敗したときだけ一致するように書く。
  例：`(?=[\s\S]*(?:A))[\s\S]*(?:B)`。文はそれぞれ `(?:…)` で囲み、同じ文は一度だけ書く。
- `what`：合わせた元（ミュータントの id と、それが何を示していたか）を書く。
- 合わせた後に実行して、killed になることを確かめる。killed にならない（前の case が中断させた、など）ときは合わせず、元のミュータントを残す。

## 尋ねずに行い、事後に報告するもの

- 上の基準で立てないと判断したもの（同じ改変の別の case、定数のもう一つ、見落としの起きていない読み方、リストの項目ごとのミュータント）。
- 機能の削除に伴う退役。PR の説明に一行書く。
- 守る性質を変えずに、改名や Message の変更に合わせる find と expect の書き換え（`agents/navigator.md` の検証者がいう「緩める面」がない場合）。

## 尋ねるもの

- 退けると、ある Assertion か自己テストが唯一のミュータントを失い、しかも既存のミュータントに合わせられない場合（`agents/navigator.md` の検証者）。
- 守衛の規則そのものを立てる、分ける、延ばす場合。

## 改行

find と replace は LF で書く。CRLF だけのファイル（Windows の `core.autocrlf`）では runner が LF を CRLF にして照合する（`find_replace.py`）。

## 完全な再実行（PR 線の合併前、D184）

時間がかかるので、Linux 主機の docker 容器で走らせる：`container_run.py`（使い方は先頭の docstring。`plan` → `start` → `wait` → `collect` → `classify` → `clean`）。この機械で CMake の configure ができないときは、`plan --in-container` が push 済みの head を主機の容器で configure し、そこで選ぶ。
既定の範囲は `change`（次の節「選択」）。`changed-files`（PR の diff にある `file` のミュータントと、その線で加えた・変えたミュータント。`docs/architecture/target/v2/linux-mutation-declaration.zh-Hant.md` 第 3 節）、`catalogs`、`all` も残る。清単全体の全量は、release を出すときにだけ走らせる（`card-flow.zh-Hant.md` 第 9 節）。
自前の runner を持つ清単（`target` も `command` もない。例：`tests/common/authority_scan/mutations.json`）はどの範囲でも外し（選択の四つの出所と、消した名前の照合も見ない）、plan の要約に名前を出す。
段への割り当ては、件数ではなく予想の秒数をそろえる（`plan` が `plan.json` の `seconds` に書く）。秒数は、Linux の台帳の最新の結果、なければ証拠の場所の各 `summary.json` の中央値。自動のミュータントも同じ台帳から引く。測ったことのないミュータントは、同じ種類（自動のものと清単のもの）の、同じファイルの平均とする（いまの清単にないものと、ほかの変更の自動のものも数える）。ファイルになければ、いちばん近い上のフォルダの平均、その種類がどこにもなければ全体の平均。段階に分けて調べる runner（`stage`）より前の台帳は、自動のものが実行ファイル全体を走った秒数なので、新しい台帳がたまるまでは長めに出る（`v8-arch-gyo2-mutation-estimate`）。平均の一段より長いファイルだけは、30 分以上のまとまりに分けて複数の段に配る（`v8-arch-gyo2-mutation-speed`）。
`container_run.py` は、同じディレクトリの `catalogs.py`（清単とは何か、各道具が共有するもの）を容器に一緒に送る。

## 選択（`v8-arch-gyo2-harness-mutation-select`、Python は `v8-arch-gyo2-harness-mutation-python`）

PR ごとに、その変更に関わるミュータントだけを走らせる。`selection.py` が一度だけ選び、選んだものをそのまま走らせる。`container_run.py plan`（既定の範囲 `change`）は Linux で走らせる前提で選び、本機では `selection.py` が選択ファイルを書いて、`run_mutations.py --selection FILE` がそれを読む。

- 入力：base と head、それに head で configure した build dir（`--build-dir`、既定は `build/target/_build/test`）。どのテスト実行ファイルがどのファイルを持ち、どの library に依存するかは、CMake File API（codemodel-v2）と、CMake が ctest のために書いた `CTestTestfile.cmake` から読む。build する前でもよい。
- 選ぶもの（四つの出所）：
  - line：`find` が変更した行にかかる清単のミュータント。削除だけの hunk は前後の行にかかる。変更したファイルの `find` がちょうど一か所でないときは止まる（#474）。
  - entry：この変更で加えた・変えたエントリ。runner が読まない欄（`what`、`note`、`ran_as`）だけの変更は数えない。
  - test：殺すテストが変わったミュータント。台帳のスナップショットに `killed_by` があればそれと突き合わせる。スナップショットのあとで書き換えたエントリの `killed_by` と、今はない case の名前を含む `killed_by` は使わない。使えるものがなければ `cases` を doctest と同じ規則（`*` と `?`、大文字小文字を区別しない、`\,`）で照合する。
    `command` のミュータントでは、次のどれかが変わったときに選ぶ。
    - コマンドが検査に使うファイル。Python では、コマンドが読み込むもの（`unittest discover` なら `-s` と `-p` で見つかるモジュール、スクリプトを直接走らせるコマンドならそのスクリプト）と、それらがたどって import する、テストディレクトリの下のモジュール。テストか製品か（guard など）は問わない。ミュータント自身の `file` は数えない（その変更は、変更した行の側が拾う）。
    - コマンドが名指しするファイルそのもの。ただし、そのコマンドを読んだ言語のコードは、その言語が上の判定で答える。
    - 名指しするディレクトリの下の fixture。fixture に数えないのは、文書（`document_directories`、`document_extensions`）、清単（`*mutations.json`）、コマンドを読んだ言語のコード（どれを読み込むかはその言語が答える）。CMake のファイルは fixture に数える（テストが repo の CMake ファイルを読むことがある）。清単のエントリの変更は entry が拾う。
  - auto：変更した C/C++ と Python の行に自動で作るミュータント（一行一つ、10.3 の五類）。清単には書かず、plan のたびに `"name": "auto"` の清単を作る。
    言語ごとに違う六つの点は、`selection.py` の言語オブジェクト（`Cxx`、`Python`）が答え、拡張子で選ぶ。六つの点は、ファイルを読めるか（`reads`）、演算子の表、コードの行、テストのファイルかどうか、走らせ方（`target_of`）、コマンドが読み込むテストファイル（`tests_run_by`）。
    - C/C++ の走らせ方：同じファイルの清単が最も多く名指しする `target`（`command` と `expect_build_failure` のエントリは、build するだけなので見ない）。なければ、直接にも間接にもそのファイルに依存するテスト実行ファイルから選ぶ。候補は、doctest の case を持つものと、CTest が引数なしで走らせるもの（引数が要る program は、runner が引数を付けないので候補にしない）。選ぶ順は、ファイルと共通のディレクトリの多いもの、include でファイルに届くもの、probe（ソースが一つだけで case のないもの）でないもの、include の段数の少ないもの、case の多いもの。候補がなければ「どのテストも走らせない」に出す。
    - C/C++ のテストのファイル：doctest の case を持つか、テストディレクトリの下にあるもの。どの target が build するかでは決めない（製品の main は、CTest が走らせる製品だけが build する）。
    - Python：演算子は構文木（`ast`）と token から取る。文字列、コメント、`for x in`、文字列や tuple の連結の `+`、assert、import、decorator、`if __name__ == "__main__":` には作らない。初期値を設定するだけの 0、1、True、False（単純な代入、引数の既定値）は、その行にほかに何もないときだけ使う。呼び出しのキーワード引数（`check=True` など）は動作の切り替えなので、ふつうに扱う。
    - Python の走らせ方：build の `unittest discover` の CTest テストのうち、そのモジュールが import でファイルに届くもの。選ぶ順は、そのファイルを直接 import する `test_<名前>.py` を持つもの、import の段数の少ないもの、読み込むモジュールの少ないもの。ほかのテストも、テストのファイルだけを通ってそのファイルに届くなら、同じ順で `then` に並べる。CTest のコマンドを、インタプリタを `{python}` に、checkout の下のパスを repo からの相対に替え、`-B` がなければ足して使う。
    - Python のテストのファイル：テストモジュール（`test*.py`、または CTest のテストが読み込むもの）と、`select.json` の `test_helpers` に書いた helper。テストにだけ import されるファイルでも、書いていなければ製品として扱う（guard や tool も自分のテストにだけ import される）。`test_helpers` が決めるのは、自動のミュータントを作らないことだけ。
- 止まるもの：`find` がちょうど一か所でない、清単の `target` や `{exe:NAME}` がこの build に無い（その Platform で走るものだけ）、build dir が head と違う、変更で消した名前を清単の `replace` が使っている、`select.json` の値が欠けている。
- 変更した製品のコードの行には、この Platform で走るミュータント（清単か自動）があるか、次の一覧のどれかに出る（上限で切ったミュータントは `cut` に出る）。コメントと空行、文書、清単、テストのファイル、テストディレクトリの下のデータ、丸ごと消したファイル、変更のあとコードが一行も残らないファイルは数えない。コードを消しただけの所は、その前後の行を数える。限界は宣告 `harness-mutation-tool-fixes-declaration.zh-Hant.md` 第 12 節。
  - `untested`：どのテストも走らせない行。`not_built`：この Platform で build しないファイルの行。`other_platform`：自動生成が手本にする清単のミュータント（`target` だけを走らせるもの）が、どれも同じ `platforms` を書いていて、それがこの Platform を含まないファイルの行。自動生成もその `platforms` に合わせるので、ここでは走らない。
  - `no_mutant`：テストはあるが、変えるミュータントのない行（演算子がないなど）。要約には数だけ、行番号は選択ファイルに出す。
  - `no_language`：自動生成が扱えない種類のファイル（`.go`、`.cmake`、`.sh`、データなど）と、解析できない Python のファイル。自分の清単のミュータントが変更行を全部覆うものは除く。
- ほかの Platform でだけ走る清単のミュータントは、その行の自動生成を止めない。
- ファイルごとに、自動生成を確かめるテストも出す（テストディレクトリの外の実行ファイルなら、そのことも）。
- 上限：PR のミュータントは上限の中で走らせ、切ったものは承認ページに一つずつ出す（`docs/architecture/target/v2/card-flow.zh-Hant.md` 第 4.3 節）。`select.json` の係数 × 変更したファイル数（プログラム、テストディレクトリの下のファイル、清単、清単のミュータントの `file` になっているデータファイル）。テストが変わったミュータントは、case そのものが変わったものを先に、helper か fixture を通してだけ届くものを後に取る。選択ファイルの `cut` は、後者にその helper か fixture のパス（`through`）を付ける。変更した行のミュータントが切られたら、その数を要約の最初に出す。この変更が加えたエントリの `guards` のラベル（と `--clause`）を持つエントリは、diff が届かなくても全部取り、上限の外に置く。上限の `line_share`（既定 0.5）以上は変更行に取っておく。自動生成の演算子の順は、台帳で分類済みの生き残りが閾値に届いた演算子だけ、そのうちテストの穴だった割合の高い順に並べ替え、届かないものは固定の順の位置に残る。
- 前の結果の再利用はしない：同じブランチの前の head で走らせたミュータントも、選ばれれば走らせ直す。前の結果がまだ正しいと言うには、テストの実行ファイルに入る製品コードと、テストが実行中に読むファイルが変わっていないことが要るが、どちらも記録からは確かめられない（`docs/architecture/target/v2/harness-mutation-tool-fixes-declaration.zh-Hant.md` 第 11 節）。
- `then`：`command` のミュータントが持てる、続けて走らせるコマンドの配列。前のコマンドが通ったときだけ次を走らせ、一つでも失敗すれば killed とする。変更していないツリーでは全部が通ることを確かめる。
- `run_mutations.py --selection` と `--only`：選択ファイルの head が今の HEAD と違う、清単の名前が選択ファイルにない、選んだ id が清単にないときは、何も走らせず終了コード 2 で終わる。その清単のミュータントが全部切られたときは、そう出力して 0 で終わる。
- `run_mutations.py` は `PYTHONDONTWRITEBYTECODE=1` で走る。同じ秒に同じ長さで戻したミュータントの `.pyc` を、次の検査が読まないようにするため。
- 本機：`python3 -B tests/common/mutation/selection.py --cmake <cmake>` が選択ファイル（既定は主 checkout の `build/evidence/mutation-select/<ブランチ名>/<head>.json`、自動生成の清単はその横の `-auto.json`）を書き、選んだものと理由、清単ごとの `run_mutations.py --selection` のコマンドを出す。そのコマンドを順に走らせる。

## 結果の台帳（`v8-arch-gyo2-harness-mutation-ledger`）

- `run_mutations.py` は、走らせたミュータントごとに一行の JSON を書く（skipped、stale、no_case も含む）。
  - 置き場所：主 checkout の `build/evidence/mutation-history/<ブランチ名>/` の下（git では追跡しない）。
  - `container_run.py collect` は、Linux の各段の台帳を同じ場所に持ち帰る。
  - 台帳は数えるためだけのもので、判定は変えない。書けなかったときは警告を出し、結果も終了コードもそのまま。
- `clean`：その結果が、記録した `head` のツリーそのものの結果かどうか。検査の前後の両方で、未 commit の変更も未追跡のファイルもなく、HEAD も動いていなければ true。git に聞けなければ null。
  true でない結果（この欄ができる前の記録を含む）は、分からないものとして扱う。スナップショットに入れず、生き残りを打ち消さない。commit してから走らせる。
- `killed_by`：killed になった doctest 型のミュータントについて、失敗した Test case の名前を doctest の出力から読む。`command` 型と `expect_build_failure` 型は空。
- `stage`：`cases` がなく `expect` が空のミュータント（自動生成のもの）は、清単が同じファイルに書いた `cases` を先に走らせ、通ったときだけ実行ファイル全体を走らせ、どちらも最初の失敗で止まる。どちらで決まったかを `related`／`whole` で、止めずに走らせ直して決めたときは `again` で書く。このとき `killed_by` は最初に失敗した case だけになる。
- 生き残ったミュータントの分類は、カードが `ledger.py classify` で書く。分類は `test-gap`、`equivalent`、`filterable`、`out-of-contract` のどれか。
  まだ分類していないものは `ledger.py unclassified` で一覧できる。Platform ごとに見る。killed でも survived でもない結果（timeout、wrong_failure、build_failed、stale、no_case）と、clean と分からない killed しかないものも、分類するか走らせ直すまで一覧に残る。分類はその commit の結果にだけ効く。ほかの commit で付けた分類は、参考として理由と一緒に出す。終了コードは、なければ 0、あれば 1、走ったミュータントの記録がなければ 2。0 は「記録にある結果はすべて判定済み」で、「いまの head で走らせた」ではない（どの head の結果が何件かは出力に出る）。
- 全量を走らせたあとに、次のものを作る。
  - `ledger.py snapshot`：`tests/common/mutation/history/snapshot.jsonl` と `summary.json`。ミュータントごとに一行で、安定した欄だけを持つ。master に合併済みの head の、clean な結果だけを使う。
    - 前のスナップショットを `--previous` で必ず渡す。最初の一回だけ `--first` とする。書く先にすでにあるスナップショットは、それ自身を `--previous` に渡したときだけ書き換える。一行もなければ書かない。
    - `summary.json` の `catalogs_at` は、突き合わせた清単の commit。前のスナップショットのあとで書き換えたエントリ（清単の `build` を含む。`what`、`note`、`ran_as` だけの変更は除く）は、前の結果を引き継がない（`edited_since`）。
    - 自動生成のミュータントは入れず、退役にも数えない（数は `generated`）。
- 自動生成の結果を含む台帳のファイルは消さない。自動生成のミュータントは清単にないので、演算子の順の並べ替えの元は台帳にしかない。
