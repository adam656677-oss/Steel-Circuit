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

## Phase 1: the three benches (previous pull request)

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

- **Combat core**, frame-stepped at 60 per second and fully unit-tested: each of the six weapon archetypes has its own moveset (light string, heavy, special, Overcharge) with real frame data (startup, active, recovery, hit and block stun). Strings chain only when the hit connects; presses buffer for 8 frames.
- **Block and parry by armor** (GDD 11): heavy armor halves chip damage but blocks 5 frames slower and parries in a 4-frame window; light armor blocks fast and parries in 8. Mashing block does not parry. Grabs and Overcharge finishers are unblockable; the hammer's overhead soaks hits.
- **Heat and Overcharge from the wiring**: good fusing sheds weapon heat faster and holds Overcharge longer; a tight fuse or an unfinished board can backfire into the power core. Overheat trips the breaker for 2 seconds.
- **Per-part damage**: hits land on the front, side, rear or top and split across the parts exposed there. A dead weapon goes offline, dead locomotion crawls, a dead controller turns off the assist code, a dead power core starves everything. Disabled parts scorch, smoke and spark.
- **The bot**: assembled at runtime from your workshop bot, painted in your colours, drives arcade-style with lunges, dashes, knockback and launches, lock-on camera. Built from basic shapes until the art phase brings real meshes. Your assist code runs live: brace, auto-brake, vent, edge evade, spin-up.
- **The Warehouse**: a raised 13 m steel ring in an abandoned warehouse, haze and rig lights. Falling off is a ring-out. The garage's driveway door now leads here.
- **Training Mode**: frame data for the move in progress and the last hit, input display with frame gaps, dummy behaviour (stand, block, attack, random, CPU), practice any of the six weapons, School League or full moveset.
- **AI opponent**: reacts to wind-ups with a human-like delay, blocks, punishes recovery, strings, Overcharges, keeps off the edge.
- New parts: dustpan flipper, bench-vise clamp, weed-torch flamer (Neon League only), cut-off saw, steel diamond plate, servo walker legs.
- 9 more automated tests (34 in all).

**Screenshot checkpoint 2** (walk out the garage's driveway door, or open `/Game/Maps/Warehouse` and press Play):
1. The Warehouse from the start: both bots on the ring with the HUD.
2. Each weapon mid-attack: press **F4** to switch the practice weapon, then attack. Six shots (spinner, hammer, flipper, clamp, flamer, saw); the hammer and flipper look best during the strike.
3. A bot with a disabled part smoking: set the dummy to **Stand** (F2) and hit it until a part bar reads OUT.
4. The Training Mode overlay after a few hits, with the frame data and input display filled in.
5. The dummy on **CPU** (press F2 until it says CPU) fighting back.
6. The Session Frontend automation tab with the SteelCircuit tests.

## Phase 3: arenas and matches (this pull request)

- **Match flow**: each bot's entrance (a slow orbit and a name card: team, pilot, their line), a 3-2-1 countdown, a three-minute round, knockouts and ring-outs, the knockout in slow motion and then an automatic slow-motion replay of the last four seconds.
- **The judges** (GDD 11): when time runs out with both bots standing, three judges score damage, aggression and ring control. Each weighs them differently (the retired NASA engineer cares most about damage and control, the builder rewards aggression, the referee counts everything equally), so a close fight can split. The scorecards turn over one at a time.
- **Broadcast camera**: press **V** (gamepad: click the left stick) during a fight to watch it like TV, with a director cutting between wide, tracking, low-corner and overhead shots.
- **Series and the Arena Workshop**: a story match is a series of one to three fights against bots from Data/League/League.json. Damage carries over. Between fights the pit stop gives you a clock (2.5 minutes at school, a minute in the Neon pits) and a repair board: light damage is a quick patch; a disabled part needs a diagnosis first, where you read the symptom and pick the fix (a wrong guess costs 10 seconds). Whatever isn't fixed goes into the next fight broken. Win the series and the story moves on.
- **Eight venues**, built by `sc_build_arenas.py`: Hollis Park Middle's gym, St. Bartholomew's fieldhouse, Whitaker's STEM arena (flipper panels), the Coliseum (corner saws), and the Neon pits: the Hull (a cargo hook over a flooded hold), the Underpass (flame jets and a floor saw), the Kiln (a foundry drop hammer over glowing slag) and the Vault (shock rails, saws and a flipper). Every hazard flashes a warning before it fires, so you can shove the other bot into it. School League hazards hit half as hard.
- **Crowds** in team colours that jump and cheer on big hits; phone lights in the night pits.
- **12 teams and 22 opposing bots**, each school with its own fighting style: the Gators rush, the Knights block, the Senators counter-punch, the Harlans push you toward the hazards. The crime lords' champions hit harder.
- The garage's driveway door now goes to the next match when the story calls for one (otherwise the Warehouse).
- 7 more automated tests (41 in all). Packaging the league data for a shipped build comes in Phase 8.

**Screenshot checkpoint 3.** Open each map under `/Game/Maps/Arenas` and press Play. A venue whose story match isn't due yet plays its series as an exhibition.
1. Each of the eight arenas from the entrance: the first shot of the bot orbit with its name card (8 shots).
2. The opponent's entrance card in one School League gym and one Neon pit.
3. The countdown (the big 3, 2 or 1).
4. A hazard firing: the Coliseum saw, the Kiln hammer or the Vault's shock rails lit up.
5. A knockout replay (the REPLAY tag and the letterbox).
6. The judges' decision screen with all three scorecards. To get one fast, block and circle until the clock runs out.
7. The Arena Workshop board with a heavy job showing its symptom and the three fixes (at the Hull or the Kiln, lose a part in the first fight).
8. The broadcast camera mid-fight (press **V**).
9. The Session Frontend automation tab with the SteelCircuit tests.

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
