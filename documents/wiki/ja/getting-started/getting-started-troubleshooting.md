# 症状から原因を探す

まず [Hello](https://shun126.github.io/Mana/playground/?lang=ja#01-hello) を実行し、自分のコードとの差を一つずつ戻します。エラーが複数出たら、最初の診断から直して再実行します。

| 症状 | 最初に試すこと |
| --- | --- |
| Playground の Run が押せない | 読み込みが終わるまで待ちます。サンプルの取得に失敗したら Reset。モジュールの読み込みに失敗したら再読み込みするか、[配布版](./getting-started-download.md)を使います。 |
| `mana` が見つからない | 実行ファイルのあるフォルダーで Windows は `.\mana.exe --version`、他は `./mana --version`。動けば同じターミナルで短縮名を再設定します。 |
| `unable to open` | 作業フォルダーと拡張子を確認します。配布版の例は `examples/03-request.mn` です。[ソースの読み込み](../reference/reference-source-files.md) |
| `syntax error` | 指摘行とその直前の `;`、引用符、閉じ括弧を確認します。Playground では診断を押すと該当行に移動できます。[修正例](./getting-started-compile-and-run.md) |
| コンパイルできたのに何も表示されない | `-o` は保存だけです。[CLI](../reference/reference-cli.md) を確認し、`action main()` の先頭に `print("start\n");` を入れて開始を確認します。 |
| 依頼した行動が始まらない | 相手が同じ優先度を使っていないか、停止中や `refuse()` 中でないか確認します。[受理条件](../reference/reference-request.md) |
| 会話より先に門が開く | `request` は待ちません。順番が必要なら [await の例](../tutorial/tutorial-small-event.md) を確認します。拒否された依頼では `await` も待ちません。 |
| Actor が途中で止まる | `halted` の後のメッセージを読み、ゼロ除算・配列の添字・自分自身への `await` を調べます。[実行時エラー](../integration/integration-error-handling.md) |

解決しない場合は、[Issues](https://github.com/shun126/Mana/issues) に OS、Mana のバージョン、再現する最小のコード、実行コマンド、期待した出力と実際の出力を添えると、原因を切り分けやすくなります。
