# C++ に組み込む構成を選ぶ

[リリースの Assets](https://github.com/shun126/Mana/releases/latest) から、ホストが読み込むデータに合わせて選びます。

| 用途 | 用意するもの | 最初に確認すること |
| --- | --- | --- |
| ゲームではコンパイル済みデータだけを実行する | `mana-runtime-…-source.zip` と [CLI](../reference/reference-cli.md) | 開発機で `mana main.mn -o game.mx` を実行し、ゲームの [VM](./integration-vm.md) で読み込む |
| エディタやゲームでソースもコンパイルする | `mana-compiler-…-embedding.zip` | [最小構成](./integration-overview.md)で `mSucceeded` を確認し、成功したときだけ VM に渡す |

まずは [Hello](../../../../examples/tutorial/01-hello.mn) を使い、読み込みと実行を確かめます。次に [Native Functions](./integration-native-functions.md) の加算例で `30` が返れば、Mana から C++ を呼んで結果を受け取る経路も確認できます。

## 全体像

```text
Mana source
   |
   v
mana::Compile()
   |
   v
CompileResult::mProgramImage
   |
   +--> mana::ProgramImage で内容を照会
   |
   v
mana::VM::LoadProgram()
   |
   +--> Native Functions でホスト機能と接続
   |
   v
VM::Run()
```

Compiler へソースを供給する経路は `SourceResolver` で差し替えられ、コンパイル時の問題は `Diagnostic`、実行時の問題は Trace / ScriptError / FatalError などでホスト側へ通知できます。

## 目的別に探す

| やりたいこと | ページ |
| --- | --- |
| Mana をゲームへ組み込む全体像を知る | [組み込み概要](./integration-overview.md) |
| C++ から Mana ソースをコンパイルする | [Compiler](./integration-compiler.md) |
| Program Image を実行する | [VM](./integration-vm.md) |
| Actor / Action 一覧を実行せず取得する | [Program Image](./integration-program-image.md) |
| Mana からゲーム側 C++ を呼ぶ | [Native Functions](./integration-native-functions.md) |
| エディタやアセットからソースを供給する | [SourceResolver](./integration-source-resolver.md) |
| コンパイルエラーをIDEやCIへ表示する | [Diagnostics](./integration-diagnostics.md) |
| 実行時エラーや内部Faultを扱う | [Error Handling](./integration-error-handling.md) |
