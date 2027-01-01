# 構文と実行順の早見表

`Guide` と `Gate` は [会話と開門の例](../tutorial/tutorial-small-event.md) の Actor です。下の行は Action 本体に書く抜粋です。

| やりたいこと | 書き方 | 詳細 |
| --- | --- | --- |
| 会話を頼んですぐ進む | `request(10, Guide->talk());` | [Request](./reference-request.md) |
| 会話を待ってから次に進む | `await(10, Guide->talk());` | [待機と同期](../tutorial/tutorial-wait-and-synchronization.md) |
| 門が開き始められる状態まで待つ | `awaitStart(10, Gate->open());` | [Request](./reference-request.md) |
| 新しく依頼せずに待つ | `join(0, Guide);` | [実行制御](./reference-execution-control.md) |
| 処理をいったん譲る | `yield();` | [実行モデル](../concepts/concept-execution-model.md) |
| 状態を初期化する | `bool hasKey = false;` | [型](./reference-types.md) · [変数](./reference-variables.md) |
| 条件で分岐する | `if (hasKey) { await(10, Gate->open()); }` | [文](./reference-statements.md) · [演算子](./reference-operators.md) |

## 優先度の境界

優先度 10 の要求が受理された後を考えます。数値は相手の **現在の** 優先度です。

| 命令 | 100 | 10 | 0 |
| --- | --- | --- | --- |
| `awaitStart(10, …)` | 待つ | 進む | 進む |
| `await(10, …)` | 待つ | 待つ | 進む |
| `join(10, …)`（新しい要求なし） | 待つ | 進む | 進む |

`awaitStart` は最初の文の実行を保証しません。要求が拒否されると `awaitStart` と `await` はどちらも待ちません。[受理条件と self の制約](./reference-request.md)も確認してください。

## ファイルと実行

- 別ファイルを一度だけ取り込むには `import "town.mn";` を使います。[include との違い](./reference-source-files.md) · [名前空間](./reference-namespace.md)
- ターミナルで `mana main.mn` は実行、`mana main.mn -o game.mx` は保存、`mana --execute game.mx` は保存したプログラムの実行です。[CLI 全オプション](./reference-cli.md)
- [関数](./reference-functions.md) · [構造体](./reference-struct.md) · [Actor](./reference-actor.md) · [Action](./reference-action.md) · [C++ との接続](./reference-native.md)
