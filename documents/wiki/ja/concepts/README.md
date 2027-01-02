# イベントをどう分けるか

[会話して門を開ける例](../tutorial/tutorial-small-event.md)では、進行役の `Event` が順番を決め、`Guide` と `Gate` がそれぞれの行動を実行します。次の変更を加えるとき、どこに処理を置くか考えてみましょう。

| 変更したいこと | 設計の手がかり |
| --- | --- |
| 門を二度開けない | 開閉状態は [Gate 自身のメンバー](./concept-actor-and-action.md)に持たせます。依頼元が増えても判定は一か所です。 |
| 門を開ける前に会話を終える | [進行役](./concept-actor-oriented.md)から順に依頼します。競合する依頼がある場合は [要求の受理と優先度](./concept-request-and-priority.md)を確認します。 |
| 会話の途中で警報を鳴らす | 同じ Actor の中で会話より高い優先度を使います。[割り込みと復帰を試す](../tutorial/tutorial-priority.md) |
| 門が動いている間も他の登場人物を動かす | [VM が各 Actor に実行機会を渡す仕組み](./concept-execution-model.md)と、処理を譲る [yield](../reference/reference-execution-control.md) を確認します。 |

## 場面が増えたら

- 同じ挨拶を複数の村人で共有するには [Module](./concept-module.md) を使います。
- 必要なときだけ敵を生成するには [Phantom](./concept-phantom.md) を使います。
- 町ごとに同じ名前の門を定義するには [Namespace](./concept-namespace.md) を使います。
- 開発時にコンパイルしてゲームに配布する流れは [Compiler と VM](./concept-compiler-and-vm.md) を参照してください。
