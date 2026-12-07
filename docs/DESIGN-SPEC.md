# Steel Circuit: combined design spec

**Status:** decisions locked with Adam on 2026-12-07. This document merges the Steel Circuit design bible with the systems already proven in the Echo Ridge prototype (`adam656677-oss/sniper`).

Source documents, still authoritative for their topics:

- Story: [`Steel Circuit/docs/story-bible-working-notes.md`](../Steel%20Circuit/docs/story-bible-working-notes.md), [`story-outline-draft.md`](../Steel%20Circuit/docs/story-outline-draft.md), [`cast-sheet-draft.md`](../Steel%20Circuit/docs/cast-sheet-draft.md)
- Gameplay: `Steel Circuit/Stem Battle Bots.docx` (GDD v0.6) and `Battle Bot Questions.docx`
- Visual style: [`steel-circuit-design-philosophy.md`](../Steel%20Circuit/steel-circuit-design-philosophy.md) ("Forged Voltage")
- Production decisions: [`design-lock-working-notes.md`](../Steel%20Circuit/docs/design-lock-working-notes.md)

## Decisions made on 2026-12-07

| # | Topic | Decision |
|---|---|---|
| M1 | Which game | **Steel Circuit is the game.** Echo Ridge's story (Elias Vance, Lena, Asterion, NIGHTGLASS) is retired. Its gameplay systems are ported to power Adam's on-foot set pieces. |
| M2 | Story | **Keep the Steel Circuit story exactly as confirmed**: prologue plus three acts, day and night on one school-year calendar, 46 beats. |
| M3 | Engine | **Unreal Engine 5.8** (the newest release, June 2026) for the best graphics: Lumen, Nanite, Virtual Shadow Maps, TSR and MetaHuman characters. Echo Ridge's Godot code is rebuilt in C++ from its design and tests, not copied. |
| M4 | Guns in the set pieces | **Escalate by act.** Act 1 ("The Alley") is hand-to-hand only; Adam holds back. Act 2 ("Under the Bridge", "Adam Sees Them First") adds a handgun alongside hand-to-hand. The Act 3 finale ("The Doorsteps") opens the safehouse arsenal: handguns, **shotguns and rifles**. |
| M5 | Scope | **Build the whole game** (30 to 40 hours, full edition), phase by phase. Adam sends screenshots as each phase finishes; design changes are made from those screenshots. Full bug-testing pass once content is complete. |
| M6 | Repository | Everything lives in this repository. The `sniper` repository stays as the reference for porting. |
| M7 | How levels are made | **Editor Python scripts** in `Content/Python` build levels, lighting and materials. Adam runs one command; nothing is hand-placed. Art assets come from Fab and Megascans (free first, per design-lock P3). |
| M8 | Dev machine | Adam's Windows laptop (RTX 2070, Unreal 5.8 and Visual Studio installed). It is also the minimum-spec test machine (GDD "Standard" tier). |

Carried forward unchanged from the design lock: Adam and Claude only (P1), free-first budget (P2/P3), **single-player only in v1** (P4), two editions from one codebase (story decision #9).

## The game in one paragraph

By day, 11-year-old Andrew builds, wires and codes a combat robot with the Scrapyard Hornets of Hollis Park Middle and fights through the Magnolia City School League. By night, his father Adam, an ex-black-ops team leader hiding as a factory worker, climbs the four underground pits of the Neon League under the name "Hawk." The same build, wire, code, pilot and repair systems drive both leagues. At key story moments Adam leaves the pilot's cage and the game becomes an on-foot action set piece, built on Echo Ridge's stealth and combat systems.

## Editions

| | Steel Circuit (full, M) | Steel Circuit: School League (E10+) |
|---|---|---|
| Story | Prologue (ER meeting), days and nights | Prologue (bedtime story), days only |
| Leagues | School League and Neon League | School League |
| On-foot set pieces and guns | Yes | Never shipped |
| How it is enforced | `USCGameSettings::Edition` | Same setting, or launch with `-SchoolEdition`. Night beats are filtered out in code even if mislabelled. Packaging excludes Neon content folders (Phase 8). |

## Systems map

| System | GDD section | Where it lives | Status |
|---|---|---|---|
| Edition switch | 6 | `Source/SteelCircuit/Public/Core/SCGameSettings.h` | Phase 0 done |
| Campaign calendar, story flags, save | 6, story outline | `Campaign/SCCampaignSubsystem`, `Data/Campaign/StoryBeats.csv` | Phase 0 done |
| Bot parts and live stats | 8 | `Bots/SCBotPartDefinition`, `Bots/SCBotStatsLibrary`, `Data/Parts/Parts.json` | Phase 0 done (data and maths) |
| Circuit wiring simulation | 9 | `Circuit/SCCircuitSimulator` (nodal analysis: series, parallel, polarity, shorts, fuses) | Phase 0 done (simulation) |
| Walkable hubs and stations | 7 | `Hub/SCCharacter`, `Hub/SCInteractionStation` | Phase 0: Garage blockout |
| Build, wiring and coding screens | 8, 9, 10, 13 | UMG and CommonUI | Phase 1 |
| Assist-code blocks and code view | 10 | Interpreter over a block graph | Phase 1 |
| Bot driving, six weapon movesets, damage, heat, Overcharge | 11 | Chaos physics plus custom bot movement | Phase 2 |
| Matches, arenas, judges, ring-outs, pit-stop repairs | 7, 11, 12 | Arena game mode | Phase 3 |
| Dialogue, subtitles, cutscenes, chapter cards | Story | Level Sequences plus the dialogue system ported from Echo Ridge | Phase 4 |
| On-foot stealth, melee and guns | Story bible #8 | Ported from Echo Ridge, see [ECHO-RIDGE-PORT.md](ECHO-RIDGE-PORT.md) | Phase 5 |
| Cast, environments, audio | 17 | MetaHumans, Fab and Megascans, recorded or licensed audio | Phases 6 and 7 |
| Graphics tiers, accessibility, packaging | 4, 13 | Scalability profiles and a settings screen | Phase 8 |

## Graphics targets (GDD section 4)

| Tier | GPU | Rendering |
|---|---|---|
| Standard (floor) | RTX 2070 to 3060 | Software Lumen, Nanite, Virtual Shadow Maps, TSR, 1080p/60 |
| High | RTX 3070 to 4070 | Hardware ray-traced Lumen, 1440p/60 |
| Ultra | RTX 4080 and up | Hardware RT everywhere, path-traced cinematics, 4K/60 |

Ray tracing support is compiled in from day one (`Config/DefaultEngine.ini`) so tiers switch at runtime. All tiers run identical gameplay.

## Visual direction

"Forged Voltage": near-black space, brushed metal for mass, neon for current. In-game this becomes:

- **School League (day):** daylight, school gyms, workshop arenas, cyan accents, Hornet yellow.
- **Neon League (night):** sodium streetlights, rusted industrial pits, magenta neon, rain and fog.
- **The Garage** sits between the two: warm work lights, a cyan strip over the benches, a magenta strip by the door, and Dad's hobby bot under a drop cloth.

## Open items

- Whether the hardware store is a gameplay shop (cast sheet section 6; GDD says progression is earned, never bought).
- Exact Darby goodbye line in the finale (outline open question 2).
- Voice: AI-assisted versus recorded actors (budget decision, flagged when Phase 6 starts).
- Steam fees and a legal review are budget items to decide before release.
