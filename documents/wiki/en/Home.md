# Mana guide and manual

Mana is a scripting language for game events. Start with a scene where a guide speaks and a gate opens.

## Run your first event in a browser

[Open the gate example](https://shun126.github.io/Mana/playground/?lang=en#04-event) and press **Run**. Look for these three lines in Output.

```text
Guide: Welcome!
Gate: Open.
Event: Finished.
```

Swap `await(10, Guide->talk());` and `await(10, Gate->open());`. Run it again. This time the gate opens first.
Press **Reset** to restore the code. [Follow the messages between the director, guide and gate](./tutorial/tutorial-small-event.md) to see why the order changed.

## Start writing

| Your goal | Where to start |
| --- | --- |
| Write your first program | [Print and edit a line](./getting-started/README.md) → [Read symbols and files](./getting-started/getting-started-programming-basics.md) |
| Run Mana on your computer | [Download an executable](./getting-started/getting-started-download.md) or [build from source](./getting-started/getting-started-installation.md) |
| Script a game event | [Tutorial](./tutorial/README.md) → [Check for a key](./tutorial/tutorial-conditions.md) → [Interrupt the dialogue](./tutorial/tutorial-priority.md) |
| Embed Mana in C++ | [Minimal setup](./integration/integration-overview.md) → [Run the VM in a game loop](./integration/integration-vm.md) → [Call game functions](./integration/integration-native-functions.md) |

## Look things up as you work

| Question | Where to look |
| --- | --- |
| Who runs each part of the scene? | [Actors and actions](./concepts/concept-actor-and-action.md) · [Execution model](./concepts/concept-execution-model.md) |
| How do I wait, interrupt or resume? | [Choose a command](./tutorial/tutorial-wait-and-synchronization.md) · [Request acceptance](./reference/reference-request.md) · [Execution control](./reference/reference-execution-control.md) |
| What is the syntax? | [Language reference](./reference/README.md) · [CLI](./reference/reference-cli.md) |
| Why did the scene fail or run out of order? | [Troubleshoot by symptom](./getting-started/getting-started-troubleshooting.md) · [Handle errors in C++](./integration/integration-error-handling.md) |

[All examples](../../../examples/README.md) · [Concepts](./concepts/README.md) · [C++ integration](./integration/README.md)
