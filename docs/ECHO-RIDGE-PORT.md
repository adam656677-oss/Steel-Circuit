# What Steel Circuit takes from Echo Ridge

Echo Ridge (`adam656677-oss/sniper`, Godot 4.7) is a working stealth-shooter prototype. Its story is retired; its systems become Adam's on-foot set pieces (Phase 5). Each system is rebuilt in Unreal C++ from the Godot code and its tests, keeping the behaviour that already works.

| Echo Ridge (Godot) | What it does | Steel Circuit (Unreal) | Used in |
|---|---|---|---|
| `scenes/enemies/perception.gd` | Vision cones and hearing, affected by stance, light and weather | `USCPerceptionComponent` (built on UE AI Perception) | All set pieces |
| `scenes/enemies/enemy.gd` | Patrol, suspicious, investigate, alert, search, flee, dead state machine; return fire | `ASCEnemyCharacter` with a StateTree | All set pieces |
| `scenes/enemies/alert_coordinator.gd` | Squad contact sharing, lockdown, reinforcements | `USCAlertCoordinator` world subsystem | Under the Bridge, the Doorsteps |
| `scenes/player/stealth_kit.gd` | Noise meter by stance, throwable distraction, tagging | `USCStealthComponent` on Adam | Under the Bridge, Adam Sees Them First |
| `scenes/takedown_controller.gd`, `docs/cinematic-takedowns.md` | Close takedowns with camera framing | `USCTakedownComponent` plus Motion Warping | The Alley onward |
| Body pickup and hiding (`E` on bodies) | Move and hide bodies to avoid discovery | Part of `USCTakedownComponent` | Under the Bridge |
| `scenes/weapons/weapon_rig.gd`, `weapon_profile.gd`, `profiles/*.tres` | Magazines, reserves, timed reloads, fire interval, spread | `USCWeaponComponent` plus `USCWeaponDefinition` data assets | Act 2 handgun, Act 3 arsenal |
| `profiles/whisper_sidearm.tres`, `sentinel_service.tres` | Suppressed and service handguns | Handgun definitions | Act 2 and Act 3 |
| `profiles/bulwark_pump.tres` | Pump shotgun with pellet spread | Shotgun definition | The Doorsteps |
| `profiles/ridgeline_recon.tres`, `ballistics.gd` | Bolt rifle with drag, gravity, wind, zero | Rifle definition, simplified ballistics | The Doorsteps |
| `scenes/weapons/aim_sway.gd` | Breath-hold and sway | Aim component | Rifle in the Doorsteps |
| `scenes/targets/hit_zones.gd`, `docs/Enemy-Hit-Reactions.md` | Head, torso, limb zones and hit reactions | Physics asset bodies plus hit-react animation | Act 2 and Act 3 |
| `scenes/fx/shot_feedback.gd`, `docs/Surface-Specific-Impacts.md` | Material-aware impacts | Niagara impact library by physical material | Act 2 and Act 3 |
| `autoload/story_dialogue.gd` | Radio and subtitle lines with speakers and timing | `USCDialogueSubsystem` | Perry in Adam's ear (Phase 4) |
| `autoload/save_system.gd` | Versioned saves, checkpoints | `USCSaveGame` (Phase 0) plus set-piece checkpoints | Everywhere |
| `scenes/missions/mission_log.gd`, `trigger_zone.gd` | Objectives and trigger volumes | Set-piece objective system | All set pieces |
| `autoload/settings.gd` | Input remapping, sensitivity, difficulty | Settings screen (Phase 8) | Everywhere |

Not carried over: the sniper campaign's story, levels, Kestrel Pass terrain and the long-range sniping focus. The rifle survives as one tool in the finale, matching decision M4.
