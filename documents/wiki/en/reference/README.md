# Syntax and execution quick reference

The snippets go inside an action. They use the `Guide` and `Gate` actors from the [gate example](../tutorial/tutorial-small-event.md).

| Task | Syntax | Details |
| --- | --- | --- |
| Request dialogue and continue | `request(10, Guide->talk());` | [Request](./reference-request.md) |
| Wait for dialogue before continuing | `await(10, Guide->talk());` | [Synchronization](../tutorial/tutorial-wait-and-synchronization.md) |
| Wait until the gate can start opening | `awaitStart(10, Gate->open());` | [Request](./reference-request.md) |
| Wait without sending a request | `join(0, Guide);` | [Execution control](./reference-execution-control.md) |
| Give up the current turn | `yield();` | [Execution model](../concepts/concept-execution-model.md) |
| Initialize state | `bool hasKey = false;` | [Types](./reference-types.md) · [Variables](./reference-variables.md) |
| Branch on a condition | `if (hasKey) { await(10, Gate->open()); }` | [Statements](./reference-statements.md) · [Operators](./reference-operators.md) |

## Priority boundaries

For the first two rows, assume a request at priority 10 was accepted. Each column gives the target’s **current** priority.

| Command | 100 | 10 | 0 |
| --- | --- | --- | --- |
| `awaitStart(10, …)` | Wait | Continue | Continue |
| `await(10, …)` | Wait | Wait | Continue |
| `join(10, …)` (no new request) | Wait | Continue | Continue |

`awaitStart` does not guarantee that the first statement has run. If the target rejects the request, both `awaitStart` and `await` continue immediately. See [acceptance rules and restrictions on self](./reference-request.md).

## Files and commands

- Use `import "town.mn";` to load a file once. [How include differs](./reference-source-files.md) · [Namespaces](./reference-namespace.md)
- In a terminal, `mana main.mn` runs the source, `mana main.mn -o game.mx` saves the program and `mana --execute game.mx` runs the saved program. [CLI options](./reference-cli.md)
- [Functions](./reference-functions.md) · [Structs](./reference-struct.md) · [Actors](./reference-actor.md) · [Actions](./reference-action.md) · [Calling C++](./reference-native.md)
