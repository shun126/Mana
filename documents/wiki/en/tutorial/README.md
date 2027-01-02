# Mana Tutorial

You build a small event in which a guide talks and a gate opens. You finish a first version in the third chapter, then learn about state, conditions, loops and synchronisation. At the end you organise the same event into several files and namespaces.

You start once you can run [your first Mana program](../getting-started/getting-started-first-program.md). No programming experience is assumed.

## Learning path

| Goal | Lessons | Check your understanding |
| --- | --- | --- |
| Sequence actions | [Define actions](./tutorial-actor-and-action.md) → [Send requests](./tutorial-request.md) → [Open the gate](./tutorial-small-event.md) | Reverse the conversation and gate opening |
| Add conditions | [Variables](./tutorial-variables.md) → [Conditions](./tutorial-conditions.md) → [Loops](./tutorial-loops.md) → [Functions](./tutorial-functions.md) | Predict the output without a key |
| Handle interruptions | [Priorities](./tutorial-priority.md) → [Waiting and synchronization](./tutorial-wait-and-synchronization.md) | Explain where execution resumes after a warning |
| Organize files | [Split the script](./tutorial-multiple-files.md) → [Namespaces](./tutorial-namespace.md) | Send a request to an actor in another file |

The first eight chapters link to runnable browser examples. Playground numbers follow filenames, starting with 01 for Hello in Getting Started. Switch to a [local installation](../getting-started/getting-started-download.md) for the lessons from Waiting and synchronization onwards.

## How to use these lessons

- Code marked "whole file" can be saved and run as it is. Replace the previous chapter's code with it rather than adding to it.
- Code marked "excerpt", "replacement" and so on goes into the place the lesson points to.
- Commands go into the terminal, and Mana code goes into the editor.
- Check each chapter's expected output before moving on to "Change one thing".
- Printed numbers and `yield()` do not necessarily mean waiting a number of seconds. The lessons use the output to observe how the work flows.

You can also run the examples from the [list of finished code](../../../../examples/tutorial/README.md). Each example is an independent program; they are not meant to be imported together.

To look up syntax, see the [Language Reference](../reference/README.md). To get the ideas straight, see [Mana concepts](../concepts/README.md).
