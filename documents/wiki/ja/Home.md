# Mana 入門とマニュアル

Mana はゲームイベントを書くためのスクリプト言語です。まず、会話のあとで門を開けるイベントを動かしてみましょう。

## ブラウザで最初のイベントを動かす

[会話と門の例を開く](https://shun126.github.io/Mana/playground/?lang=ja#04-event)。**Run** を押すと、出力に次の3行が表示されます。

```text
Guide: Welcome!
Gate: Open.
Event: Finished.
```

`await(10, Guide->talk());` と `await(10, Gate->open());` を入れ替えてもう一度実行します。今度は門が先に開きます。
**Reset** でコードを戻します。[なぜ順番が変わるのか](./tutorial/tutorial-small-event.md)を、進行役・案内役・門のやり取りから読み解きましょう。

## 初めて書く

| 出発点 | 次にやること |
| --- | --- |
| プログラムを書くのが初めて | [文字を表示して書き換える](./getting-started/README.md) → [記号とファイルの読み方](./getting-started/getting-started-programming-basics.md) |
| 自分の PC で実行したい | [配布版を使う](./getting-started/getting-started-download.md) または [ソースからビルドする](./getting-started/getting-started-installation.md) |
| 小さなゲームイベントを作りたい | [チュートリアル](./tutorial/README.md) → [鍵の有無で分岐する](./tutorial/tutorial-conditions.md) → [警告を割り込ませる](./tutorial/tutorial-priority.md) |
| C++ のゲームに組み込みたい | [最小構成](./integration/integration-overview.md) → [ゲームループで実行する](./integration/integration-vm.md) → [ゲーム側の関数を呼ぶ](./integration/integration-native-functions.md) |

## 書きながら調べる

| 知りたいこと | 参照先 |
| --- | --- |
| 誰がどの処理を実行するか | [Actor と Action](./concepts/concept-actor-and-action.md) · [実行モデル](./concepts/concept-execution-model.md) |
| 待つ・割り込む・元に戻る | [命令の選び方](./tutorial/tutorial-wait-and-synchronization.md) · [Request の受理条件](./reference/reference-request.md) · [実行制御](./reference/reference-execution-control.md) |
| 変数・式・構文の早見表 | [言語リファレンス](./reference/README.md) · [CLI](./reference/reference-cli.md) |
| 読み込みや動作がおかしい | [症状から原因を探す](./getting-started/getting-started-troubleshooting.md) · [C++ 側のエラー処理](./integration/integration-error-handling.md) |

[全サンプル](../../../examples/README.md) · [実行の仕組み](./concepts/README.md) · [C++ 組み込みマニュアル](./integration/README.md)
