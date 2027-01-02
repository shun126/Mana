---
title: Mana — ゲームイベントのためのスクリプト言語
tagline: ゲームイベントのためのスクリプト言語
headline: 会話も、割り込みも。
accent: 台本のように書く。
description: Mana は C++ に組み込めるゲーム用スクリプト言語です。門番の会話に警鐘が割り込むサンプルを、ブラウザで実行してみましょう。
lead: 門番が旅人を呼び止める。警鐘が鳴る。静けさが戻ると、門番は話を続ける。Mana なら、登場人物ごとに行動を書き、優先度で割り込みと復帰を表現できます。
manual: マニュアル
download: ダウンロード
scene: 城門の前で旅人と門番が向き合い、頭上に鐘が下がっている
steps: 場面を選んで、コードと出力の抜粋を見る
talk: 会話
alarm: 警鐘
gate: 開門
hint: インストール不要。Run を押すと、旅人が門へ歩き始めます。
actions:
  - label: ブラウザで動かす
    href: ../playground/#request
    style: primary
  - label: 入門ガイド
    href: wiki:Getting-Started
    style: secondary
---

## 鐘を鳴らすかどうか、数字ひとつで変えてみる

[門番のサンプル](../playground/#request)で **Run** を押すと、門番が旅人を呼び止め、頭上の釣鐘が揺れます。次に `kAlarm = 100` を `kAlarm = 10` に変えて、もう一度実行してみてください。

1. **会話を待つ** 進行役の `Event` は `await` で門番に会話を頼みます。門番が話している間、進行役は門を開けずに待ちます。
2. **警鐘が割り込む** 警鐘の優先度が 100 なら、優先度 10 の会話を中断し、鐘を鳴らして会話に戻ります。
3. **同じ優先度なら** 会話が優先度 10 を使っています。門番は警鐘の依頼を受け付けず、鐘を鳴らさずに話を続けます。

[自分で会話と開門を書いてみる →](wiki:Tutorial#tutorial-small-event)

## ゲーム本体は C++ で。演出の順番は Mana で。

登場人物や扉をそれぞれ独立した **Actor** として書けます。例えば、扉が開いているかは扉自身が覚え、進行役は開けるタイミングを決めます。

会話の再生や扉のアニメーションは C++ の関数に任せ、呼び出す順番を Mana で調整します。開発中はエディタでコンパイルし、製品にはコンパイル済みのデータと実行用 VM だけを組み込む構成も選べます。

[組み込みの最小構成](wiki:Integration#integration-overview) · [C++ の関数を呼ぶ](wiki:Integration#integration-native-functions) · [MIT ライセンス](../../../LICENSE.md)

## 次は何を作りますか？

- [最初の一行を表示する](wiki:Getting-Started) ブラウザでセリフを編集して、実行結果を確認します。
- [鍵で開く門を作る](wiki:Tutorial#tutorial-conditions) 鍵を持っているときだけ、門を開けてみましょう。
- [手元で動かす](https://github.com/shun126/Mana/releases/latest) Windows、Ubuntu、macOS 向けの実行ファイルを入手できます。

[言語リファレンス](wiki:Language-Reference) · [実行の仕組み](wiki:Concepts) · [サンプル集](../../../examples/README.md)
