# Steel Circuit: roadmap

The whole game, built phase by phase. **Each phase ends with a screenshot checkpoint:** Adam builds on the laptop, plays the listed scenes, and sends the listed screenshots. Design changes come from those screenshots before the next phase starts. The full bug-testing pass happens once all content is in (Phase 9).

Sizes are rough. A phase is one or more pull requests.

## Phase 0: foundation (done)

- Unreal 5.8 C++ project, high-end rendering config (Lumen, Nanite, VSM, TSR, DX12 SM6, ray tracing compiled in).
- Edition switch (full / School League).
- Campaign calendar: all 46 beats from the confirmed outline, ordering, edition filtering, story flags, save and load.
- Bot part data and the live stat maths (mass, weight class, top speed from power and drag, traction-limited launch, runtime).
- Circuit simulator: real nodal analysis with series and parallel motors, polarity, opens, shorts and fuses, in plain-language diagnostics.
- Third-person character with keyboard/mouse and gamepad.
- The Garage at night, built by script: three benches, the calendar, the driveway door and Dad's covered bot.
- 14 automated tests.

**Screenshot checkpoint 0:**
1. The Garage from the spawn point.
2. Standing at the build bench with the stat readout open (press E).
3. Standing at the wiring bench with the circuit readout open.
4. The driveway looking back into the garage from the street.
5. The Session Frontend automation tab showing the SteelCircuit tests.

## Phase 1: the three benches (this pull request)

- Build screen: pick a slot, then a part; live stat readout against the weight-class limit, amber deltas previewing each part before you fit it, warnings. Modular kit for School League; freeform cosmetic shaping (paint, trim, per-part scale on a hidden skeleton, never read by stats) for Neon League.
- Wiring canvas: click a terminal, then another, to run a wire; live readings on every card, blocking diagnostics, "Battle ready" when nothing is red. Radial snap-to-terminal on gamepad, undo, and day-track hints that point at the next wire.
- Coding bench: block palette (events, If / If-otherwise / Repeat, actions), the program as indented blocks, and the same program as Python-style code that can be edited and applied back. Debug Mode: fire an event with chosen sensor readings and see the timeline plus the blocks and lines that ran.
- Assist-code language and runtime: handlers run side by side, wait() pauses, a step budget stops runaway loops.
- The workshop: a day bot (Andrew's Hornet) and a night bot (Adam's Hawk), saved with the campaign.
- Styled UI in the Forged Voltage look, built in Slate. CommonUI and true drag-and-drop are deferred to the Phase 9 polish pass; click-to-place works the same on mouse and gamepad.
- Tutorials D1.1 (garage, Dad), D1.3 (wiring, Lucia), D1.4 (coding, Jay), with a coach panel that follows your progress and completes the story beat.
- 11 more automated tests (25 in all).

**Screenshot checkpoint 1:**
1. The build bench with a slot selected and the parts list open (the amber deltas showing).
2. The wiring bench mid-tutorial with Lucia's coach panel, then the same board battle ready.
3. A miswired board (a wire backwards, or a short) with its red diagnostics.
4. The coding bench after **Run** in the test panel, with the ran lines lit in green.
5. The code view in edit mode showing an error message (try deleting a colon and pressing Apply).
6. Any one bench driven with the gamepad (a photo of the screen is fine).
7. The Session Frontend automation tab with the SteelCircuit tests.

## Phase 2: bots that fight

- Bot pawn assembled from the loadout, with physics driving that feels like a modern action game (GDD 11).
- All six weapon archetypes with distinct movesets: Spinner, Hammer, Flipper, Clamp, Flame, Saw.
- Per-part damage, sparks and smoke at the failed system; weapon heat and Overcharge driven by the circuit results.
- The Warehouse: practice against AI and Training Mode (frame data, input display, dummy settings).

**Checkpoint 2:** each weapon mid-attack; a bot with a disabled part smoking; Training Mode overlay.

## Phase 3: arenas and matches

- Match flow: entrance, 3-minute round, ring-outs, hazards, judges' decision, broadcast camera and replays.
- Arena Workshop pit-stop repairs, light and heavy repair depth.
- School League venues (school gyms, Magnolia Coliseum) and the four Neon League pits: the Hull, the Underpass, the Kiln, the Vault.
- AI opponents for all 8 schools and the four crime lords' champions.

**Checkpoint 3:** each arena lit and populated; an entrance; a judges' decision screen.

## Phase 4: story systems

- Dialogue and subtitles, radio voice (Perry), speaker names, skippable cutscenes, chapter cards with calendar dates.
- Day/night flow: morning handoffs, the nightly goodbye, the shared calendar.
- Prologue: the ER meeting (full) and the bedtime story (School League edition).

**Checkpoint 4:** the prologue; a morning handoff; a chapter card.

## Phase 5: on-foot set pieces

Port of Echo Ridge's systems to C++ (see [ECHO-RIDGE-PORT.md](ECHO-RIDGE-PORT.md)), plus new hand-to-hand combat.

- Enemy perception (sight cones, hearing), alert states, squad coordination, body discovery.
- Hand-to-hand: strikes, blocks, takedowns that look like a trained operator holding back.
- Guns by act: Act 1 none; Act 2 handgun; Act 3 finale handguns, shotguns and rifles.
- Set pieces 1 to 4: The Alley, Under the Bridge, Adam Sees Them First, The Doorsteps.

**Checkpoint 5:** each set piece in progress; a takedown; the finale arsenal at the safehouse.

## Phase 6: the cast

- MetaHuman characters for the family, the crew, the villains, the Hornets and the rivals, dressed per the cast sheet.
- Animation: locomotion, interactions, piloting from the cage, combat, cutscene performance.
- Voice decision and implementation.

**Checkpoint 6:** portrait of each main character; Adam then versus now.

## Phase 7: Magnolia City

- Full environments: home and garage, Hollis Park Middle, Wayne's salvage yard, the hardware store, Odell's Kitchen, the church, the factory district, the data center, the Pearl River waterfront, the painted bridge, the safehouse, the new house.
- Audio: music, ambience, bots, crowds, weapons.

**Checkpoint 7:** every location, day and night where both exist.

## Phase 8: complete and package

- Every story beat playable start to finish in both editions.
- Graphics tier presets and a settings screen, accessibility options, key and button rebinding.
- Packaging for both editions; the School League package contains no Neon content at all.

**Checkpoint 8:** settings screen; title screens of both editions.

## Phase 9: test and polish

Full playthrough of both editions on the laptop, bug list, fixes, performance pass on the RTX 2070, then a check on a stronger PC for High and Ultra.
