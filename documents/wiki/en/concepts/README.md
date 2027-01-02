# How to divide a scene into actors

In the [gate scene](../tutorial/tutorial-small-event.md), the director `Event` sets the order. `Guide` and `Gate` each carry out their own actions. Where should the next change go?

| Change | Design choice |
| --- | --- |
| Prevent a gate from opening twice | Store the state [on Gate itself](./concept-actor-and-action.md). One check covers every caller. |
| Finish the conversation before opening the gate | Send the requests in order from a [director](./concept-actor-oriented.md). If others can compete, check [request acceptance and priority](./concept-request-and-priority.md). |
| Interrupt the conversation with an alarm | Give the alarm a higher priority on the same actor. [Try interrupting and resuming](../tutorial/tutorial-priority.md). |
| Keep other characters moving while the gate opens | Learn [how the VM gives actors turns](./concept-execution-model.md) and how [yield](../reference/reference-execution-control.md) gives up a turn. |

## As the game grows

- Share a greeting across villagers with a [Module](./concept-module.md).
- Create an enemy when needed using a [Phantom](./concept-phantom.md).
- Give gates in different towns the same short name with a [Namespace](./concept-namespace.md).
- See [Compiler and VM](./concept-compiler-and-vm.md) to compile during development and ship programs with the game.
