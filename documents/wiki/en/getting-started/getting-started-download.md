# Install a release build on Windows, Ubuntu or macOS

Open **Assets** on the [latest release](https://github.com/shun126/Mana/releases/latest). Choose the archive with the matching filename ending and extract it. The version number varies by release.

| System | Filename ending |
| --- | --- |
| Windows 64-bit / 32-bit | `windows-x64.zip` / `windows-x86.zip` |
| Ubuntu 64-bit (Intel / AMD) | `ubuntu-x64.tar.gz` |
| Mac (Apple Silicon / Intel) | `macos-arm64.tar.gz` / `macos-x64.tar.gz` |

The `runtime` and `compiler` source archives are for [C++ integration](../integration/README.md). The macOS executable is unsigned and not notarized. If macOS blocks it, see [Apple’s instructions](https://support.apple.com/en-us/guide/mac-help/mh40616/mac).

Open a terminal in the extracted folder containing both `mana.exe` or `mana` and the `examples` folder. This is the **Mana folder** for the lessons. Run only the block for your system.

## Windows (PowerShell)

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

## Check the result

The first command prints the version. The second runs the bundled sample and prints two lines.

```text
Event: Request.
Guide: Welcome!
```

The shortcut you just set lasts for this terminal session. Try `mana --version`, then go to [Your first program](./getting-started-first-program.md). You can skip the source build.

The release includes `examples/03-request.mn`. Lesson commands containing `examples/tutorial/...` assume a repository checkout. With the release, save each lesson’s whole file under the suggested name or download the files you need from the [finished examples](../../../../examples/tutorial/README.md).
