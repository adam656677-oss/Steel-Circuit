# Building and running Steel Circuit on Windows

You need Unreal Engine 5.8, Visual Studio 2022 with the **Game development with C++** workload, Git and Git LFS.

## First time

1. Open a terminal (PowerShell) in the folder where you keep projects and run, one at a time:

   ```powershell
   git lfs install
   ```

   ```powershell
   git clone https://github.com/adam656677-oss/Steel-Circuit.git
   ```

2. In File Explorer, open the `Steel-Circuit` folder, right-click `SteelCircuit.uproject` and choose **Generate Visual Studio project files**. (If that menu item is missing, choose **Show more options** first.)
3. Open the new `SteelCircuit.sln` in Visual Studio. At the top, set the configuration to **Development Editor** and the platform to **Win64**.
4. Press **Ctrl+Shift+B** to build. The first build takes several minutes.
5. Press **F5**. The Unreal editor opens the project. The first launch compiles shaders; let it finish.

## Build the levels and data

1. In the editor, open **Window > Output Log**.
2. At the bottom of the Output Log, click **Cmd** and switch it to **Python**.
3. Type this and press Enter:

   ```python
   import sc_build_all; sc_build_all.run()
   ```

4. Wait for `[SteelCircuit] Done.` in the log. It builds the story data, the bot parts, the materials, the Warehouse, the eight league arenas and the Garage level, and saves them all. The arenas take a few minutes. To rebuild just one, type `import sc_build_arenas; sc_build_arenas.run(only=["Kiln"])`. Any line marked `[SteelCircuit]` in yellow is a warning; copy it into the chat if you see one.

Run it again after every update. It rebuilds everything in place.

## Play

Press **Alt+P** (or the green Play button). Controls:

| Action | Keyboard and mouse | Gamepad |
|---|---|---|
| Move | W A S D | Left stick |
| Look | Mouse | Right stick |
| Jump | Space | A |
| Use a station | E | X |

Walk up to a bench until the prompt appears, then press E. The bench screen opens over the garage; **Esc** (gamepad **B**) or the **Done** button closes it and saves. The family calendar on the right wall moves the story to the next beat.

### At the benches

| Bench | Keyboard and mouse | Gamepad |
|---|---|---|
| All | Tab / arrows move between buttons, Enter presses, Esc leaves | D-pad or left stick moves, A presses, B leaves |
| Build | Click a slot, then a part. Paint swatches and shape steppers below the slots | Same, with D-pad and A |
| Wiring | Click a terminal, then another, to run a wire. Right-click strips a terminal. H hint, Z undo | Stick or D-pad jumps to the nearest terminal in that direction, A connects, X strips, Y hint, LB undo |
| Coding | Click a palette block to add it under the selected block. Delete removes. **Edit code** to type, then **Apply** | A adds or selects, X deletes, Y runs the test |

While typing in the code view, Esc cancels the edit instead of leaving the bench.

### In the arena

The Garage's driveway door leads to the next league match when the story calls for one, and otherwise to the Warehouse. You can also open `/Game/Maps/Warehouse` or any map under `/Game/Maps/Arenas` in the Content Browser and press Play there (an arena whose match isn't due yet plays as an exhibition). You drive the bot from the active story beat (Adam's at night, Andrew's by day); if it has no chassis yet you get a practice bot.

| Action | Keyboard and mouse | Gamepad |
|---|---|---|
| Drive | W A S D (camera-relative) | Left stick |
| Camera pitch (and turn, with lock-on off) | Mouse | Right stick |
| Light attack (tap again on hit for a string) | Left mouse | X |
| Heavy attack | Right mouse | Y |
| Special | Q | B |
| Block (press just before a hit to parry) | Left Shift | LB |
| Dash | Space | A |
| Overcharge (when the bar is full) | F | RT |
| Lock-on on/off | Tab | Click right stick |

Training Mode keys:

| Key | Gamepad | Does |
|---|---|---|
| F1 | View | Show or hide the training overlay |
| F2 | D-pad up | Dummy: stand, block, attack, random, CPU |
| F3 | D-pad down | Reset both bots |
| F4 | D-pad right | Practice weapon: each of the six, then your own |
| F5 | D-pad left | School League or full moveset |

League matches:

| Key | Gamepad | Does |
|---|---|---|
| Left mouse | X | Skip an entrance or the replay; continue from the result |
| Space | A | Skip both entrances; after a loss, back to the garage |
| V | Click left stick | Broadcast camera on or off |

In the Arena Workshop between fights:

| Key | Gamepad | Does |
|---|---|---|
| W / S | Left stick up / down | Pick a job |
| Left mouse | X | Start a job, or pick fix 1 |
| Right mouse | Y | Pick fix 2 |
| Q | B | Pick fix 3 |
| Space | A | Done: on to the next fight |

To leave the arena, stop playing (Esc in the editor).

## Screenshots

While playing, press the **`** key (left of 1) to open the console and type:

```
HighResShot 2
```

The picture is saved to `Saved\Screenshots\WindowsEditor` inside the project folder. Send the files listed under the current phase's checkpoint in [ROADMAP.md](ROADMAP.md).

## Run the automated tests

**Tools > Session Frontend**, open the **Automation** tab, type `SteelCircuit` in the filter, tick the tests and click **Start Tests**. All should show green.

## Getting updates

Close the editor, then in the project folder run each of these:

```powershell
git pull
```

Then rebuild in Visual Studio (Ctrl+Shift+B), start the editor with F5, and run `sc_build_all` again.

## Trying the School League edition

Add `-SchoolEdition` to the launch arguments (Visual Studio: right-click the SteelCircuit project > Properties > Debugging > Command Arguments), or set **Edit > Project Settings > Game > Steel Circuit > Edition**. Night beats disappear and the prologue becomes Mom's bedtime story. The edition is stored with the save, so switching editions starts a fresh campaign.
