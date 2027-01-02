# Mana チュートリアル

案内役が話し、門が開く小さなイベントを作ります。3章目で一度完成させ、その後で状態、条件、繰り返し、同期を学びます。最後に同じイベントを複数のファイルと名前空間へ整理します。

[はじめての Mana プログラム](../getting-started/getting-started-first-program.md)を実行できたところから始めます。プログラミング経験は前提にしません。

## 学習の目安

| 目標 | 進め方 | できたか確かめる |
| --- | --- | --- |
| 順序を作る | [行動を定義](./tutorial-actor-and-action.md) → [依頼](./tutorial-request.md) → [開門](./tutorial-small-event.md) | 会話と開門を逆順にできる |
| 条件で変える | [変数](./tutorial-variables.md) → [条件](./tutorial-conditions.md) → [繰り返し](./tutorial-loops.md) → [関数](./tutorial-functions.md) | 鍵がない場合の出力を予測できる |
| 割り込みを扱う | [優先度](./tutorial-priority.md) → [待機と同期](./tutorial-wait-and-synchronization.md) | 警告の後に戻る位置を説明できる |
| ファイルを整理する | [分割](./tutorial-multiple-files.md) → [名前空間](./tutorial-namespace.md) | 別ファイルの Actor に依頼できる |

最初の8章は各章のリンクからブラウザで実行できます。Playground の番号はサンプルのファイル名に対応し、01 は入門の Hello です。待機と同期以降は [手元の実行環境](../getting-started/getting-started-download.md)に切り替えます。

## この教材の使い方

- 「ファイル全体」のコードは、そのまま保存して実行できます。前の章のコードへ追加せず、置き換えます。
- 「抜粋」「置き換える例」などは、指定した場所へ入れるコードです。
- 実行コマンドはターミナルへ、Mana のコードはエディタへ入力します。
- 各章の期待する出力を確認してから、「一つ変えてみる」に進みます。
- 数字の表示や `yield()` は、秒数を待つ機能とは限りません。教材では出力で処理の流れを観察します。

[完成コード一覧](../../../../examples/tutorial/README.md)からも実行できます。各例は独立したプログラムです。全部をまとめて import する用途ではありません。

構文を調べたいときは [言語リファレンス](../reference/README.md)、仕組みを整理したいときは [Mana の考え方](../concepts/README.md)を参照してください。
