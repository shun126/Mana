# 配布版を使う（Windows・Ubuntu・macOS）

[最新リリースの Assets](https://github.com/shun126/Mana/releases/latest) から、ファイル名の末尾が次の表と一致するものを選び、展開します。バージョン番号はリリースごとに異なります。

| 環境 | ファイル名の末尾 |
| --- | --- |
| Windows 64 ビット / 32 ビット | `windows-x64.zip` / `windows-x86.zip` |
| Ubuntu 64 ビット（Intel / AMD） | `ubuntu-x64.tar.gz` |
| Mac（Apple Silicon / Intel） | `macos-arm64.tar.gz` / `macos-x64.tar.gz` |

`runtime` と `compiler` のソースアーカイブは [C++ 組み込み用](../integration/README.md)です。macOS 版は未署名・未公証です。起動がブロックされる場合は [Apple の案内](https://support.apple.com/ja-jp/guide/mac-help/mh40616/mac)を確認してください。

展開した中の `mana.exe` または `mana` と `examples` が並ぶフォルダーでターミナルを開きます。これが以降の **Mana フォルダー** です。自分の OS の欄だけを実行してください。

## Windows（PowerShell）

```powershell
.\mana.exe --version
.\mana.exe .\examples\03-request.mn
Set-Alias mana (Resolve-Path .\mana.exe).Path
```

## Ubuntu / macOS

```sh
./mana --version
./mana examples/03-request.mn
mana_executable="$(pwd)/mana"
mana() { "$mana_executable" "$@"; }
```

## 実行結果を確かめる

最初のコマンドでバージョンが表示され、次のコマンドで同梱のサンプルが次の2行を出力します。

```text
Event: Request.
Guide: Welcome!
```

最後に設定した短縮名は、このターミナルを閉じるまで使えます。`mana --version` を試し、[最初のプログラム](./getting-started-first-program.md)へ進んでください。次のビルド手順は省略できます。

配布版のサンプルは `examples/03-request.mn` です。教材で `examples/tutorial/...` とあるコマンドはリポジトリ用です。配布版では、各章の「ファイル全体」を指定の名前で保存して実行するか、[完成コード一覧](../../../../examples/tutorial/README.md)から必要なファイルを取得します。
