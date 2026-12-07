# Steel Circuit

**School League by day. Neon League by night.**

Andrew, 11, builds, wires and codes a combat robot with the Scrapyard Hornets of Hollis Park Middle. His father Adam, an ex-black-ops team leader hiding as a factory worker in Magnolia City, climbs the underground Neon League as "Hawk." One city, one school year, two championships on the same day.

Unreal Engine 5.8, C++, single-player, PC. Two editions from one codebase: *Steel Circuit* (M) and *Steel Circuit: School League* (E10+).

## Start here

| Document | What it is |
|---|---|
| [docs/SETUP-WINDOWS.md](docs/SETUP-WINDOWS.md) | Build, run, take screenshots, run tests |
| [docs/ROADMAP.md](docs/ROADMAP.md) | Every phase and its screenshot checkpoint |
| [docs/DESIGN-SPEC.md](docs/DESIGN-SPEC.md) | Locked decisions and the systems map |
| [docs/ECHO-RIDGE-PORT.md](docs/ECHO-RIDGE-PORT.md) | What the on-foot set pieces take from the Echo Ridge prototype |
| [Steel Circuit/docs/](Steel%20Circuit/docs/) | Story bible, cast sheet, story outline, design lock |

## Layout

| Path | Role |
|---|---|
| `SteelCircuit.uproject` | The Unreal project |
| `Source/SteelCircuit/` | Game code: `Core` (settings, game mode), `Campaign` (calendar and saves), `Bots` (parts and stats), `Circuit` (wiring simulation), `Hub` (character, stations, HUD), `Private/Tests` |
| `Config/` | Engine, game and input settings, including the graphics configuration |
| `Content/Python/` | Editor scripts that build data, materials and levels (`sc_build_all`) |
| `Data/` | Text source data: the campaign calendar CSV and bot parts JSON |
| `tools/make_story_beats.py` | Regenerates the campaign CSV from the story outline |
| `Steel Circuit/` | The design bible, GDD, question list and logo artwork |
