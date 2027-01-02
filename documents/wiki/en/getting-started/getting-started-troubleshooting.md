# Troubleshoot by symptom

Run [Hello](https://shun126.github.io/Mana/playground/?lang=en#01-hello) and add your changes back one at a time. If there are several errors, fix the first diagnostic and run again.

| Symptom | First check |
| --- | --- |
| Run stays disabled | Wait for loading to finish. Press Reset to retry a failed example download. If the module fails to load, reload the page or [use a release build](./getting-started-download.md). |
| The terminal cannot find `mana` | In the executable folder try `.\mana.exe --version` on Windows or `./mana --version` elsewhere. If it works, set the shortcut again in this terminal. |
| `unable to open` | Check the working directory and extension. The release sample is `examples/03-request.mn`. See [Source files](../reference/reference-source-files.md). |
| `syntax error` | Check the reported line and the previous one for a missing `;`, quote or closing brace. Click a Playground diagnostic to jump to the line. [Worked example](./getting-started-compile-and-run.md) |
| It compiles but prints nothing | `-o` only saves the program. Check the [CLI](../reference/reference-cli.md) and put `print("start\n");` at the start of `action main()` to confirm it runs. |
| An action never starts | Check whether the target already uses that priority, has halted or is refusing requests. [Acceptance rules](../reference/reference-request.md) |
| The gate opens before the dialogue ends | `request` continues immediately. See the [await example](../tutorial/tutorial-small-event.md) for sequencing. A rejected request also lets `await` continue immediately. |
| An actor stops mid-scene | Read the message after `halted`. Check for division by zero, invalid array indices and attempts to `await` yourself. [Runtime errors](../integration/integration-error-handling.md) |

If you need help, include your OS, Mana version, a minimal script, the command, expected output and actual output in a [GitHub issue](https://github.com/shun126/Mana/issues).
