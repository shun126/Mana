---
title: Mana — A scripting language for game events
tagline: A scripting language for game events
headline: A guard speaks.
accent: An alarm cuts in.
description: Script game events in Mana and embed them in C++. Try a guard’s conversation, interrupt it with a bell and watch it resume in your browser.
lead: The bell rings, then the guard picks up where they left off. In Mana, you write each actor’s part and set priorities to control interruptions.
manual: Manual
download: Download
scene: A traveler faces a guard beneath a bell at the castle gate
steps: Pick a scene to compare code and output
talk: Dialogue
alarm: Alarm
gate: Gate
hint: No install. Press Run to see the traveler approach.
actions:
  - label: Try in browser
    href: ../playground/#request
    style: primary
  - label: Get started
    href: wiki:Getting-Started
    style: secondary
---

## Change one number to silence the bell

Press **Run** in the [gate scene](../playground/#request). Watch the bell swing as the guard stops the traveler. Now change `kAlarm = 100` to `kAlarm = 10` and run it again.

1. **Wait for the guard** The director, `Event`, uses `await` to ask the guard to speak. It waits for the conversation before opening the gate.
2. **Interrupt the dialogue** At priority 100, the alarm interrupts the conversation at priority 10. When the bell stops, the guard resumes speaking.
3. **Try the same priority** The conversation already occupies priority 10. The guard declines a second request at that priority and keeps talking without ringing the bell.

[Write your own dialogue and gate sequence →](wiki:Tutorial#tutorial-small-event)

## Build the game in C++. Direct the scene in Mana.

Give each character or prop its own **actor**. A gate can remember whether it’s open, while the director decides when to ask it to open.

Keep dialogue playback and door animations in C++. Script their timing in Mana. Compile scripts inside your editor during development, then ship precompiled programs with just the VM.

[Minimal integration](wiki:Integration#integration-overview) · [Call C++ functions](wiki:Integration#integration-native-functions) · [MIT license](../../../LICENSE.md)

## What will you build next?

- [Write your first line](wiki:Getting-Started) Edit the dialogue in your browser and see the result.
- [Build a locked gate](wiki:Tutorial#tutorial-conditions) Only open the gate if the player has a key.
- [Run Mana locally](https://github.com/shun126/Mana/releases/latest) Download a build for Windows, Ubuntu or macOS.

[Language reference](wiki:Language-Reference) · [Execution model](wiki:Concepts) · [More examples](../../../examples/README.md)
