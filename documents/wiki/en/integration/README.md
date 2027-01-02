# Choose a C++ integration

Pick an archive from the [release assets](https://github.com/shun126/Mana/releases/latest) based on what the host needs to load.

| Use case | What to get | First check |
| --- | --- | --- |
| Ship precompiled programs | `mana-runtime-…-source.zip` and the [CLI](../reference/reference-cli.md) | Run `mana main.mn -o game.mx` on the development machine and load the image in the game’s [VM](./integration-vm.md). |
| Compile source inside an editor or game | `mana-compiler-…-embedding.zip` | In the [minimal setup](./integration-overview.md), check `mSucceeded` before passing the result to the VM. |

Start with [Hello](../../../../examples/tutorial/01-hello.mn) to check loading and execution. Next, run the addition example in [Native functions](./integration-native-functions.md). A result of `30` confirms that Mana can call C++ and receive its return value.

## The overall picture

```text
Mana source
   |
   v
mana::Compile()
   |
   v
CompileResult::mProgramImage
   |
   +--> Inspect its contents with mana::ProgramImage
   |
   v
mana::VM::LoadProgram()
   |
   +--> Connect to host features with Native Functions
   |
   v
VM::Run()
```

The way source is supplied to the Compiler can be replaced through `SourceResolver`. Compile-time problems are reported to the host through `Diagnostic`, and run-time problems through Trace / ScriptError / FatalError and so on.

## Find by purpose

| What you want to do | Page |
| --- | --- |
| See the overall picture of embedding Mana in a game | [Integration overview](./integration-overview.md) |
| Compile Mana source from C++ | [Compiler](./integration-compiler.md) |
| Run a Program Image | [VM](./integration-vm.md) |
| Get the list of Actors / Actions without running | [Program Image](./integration-program-image.md) |
| Call game-side C++ from Mana | [Native Functions](./integration-native-functions.md) |
| Supply source from an editor or assets | [SourceResolver](./integration-source-resolver.md) |
| Show compile errors in an IDE or CI | [Diagnostics](./integration-diagnostics.md) |
| Handle runtime errors and internal Faults | [Error Handling](./integration-error-handling.md) |
