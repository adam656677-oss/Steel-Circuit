# Steel Circuit — Design Lock Working Notes

Gameplay, production, and technical decisions (started 2026-10-04). The story decisions live in [story-bible-working-notes.md](story-bible-working-notes.md). Question numbers (Q#) refer to *Battle Bot Questions.docx*.

## Decisions locked

| # | Topic | Q# | Decision |
|---|-------|----|----------|
| P1 | Team | Q4, Q111 | **Adam + Claude only. No hires.** Claude writes the code, systems, tools, dialogue, and plans; Adam directs, decides, and playtests. Art, animation, and audio come from the Unreal marketplace (Fab), free libraries, AI-assisted tools, procedural techniques, and what we make ourselves. Visual and voice fidelity are capped by what those sources can deliver; the plan has to be honest about that. |
| P2 | Dev hardware | Q16 | **Adam's Windows laptop with an overclocked RTX 2070** is the development machine. The 2070 is exactly the GDD's minimum-spec floor (Standard tier), so it doubles as the minimum-spec test machine. The Mac (M1, 8 GB) stays for design and writing; it can't run a UE5 project this size or package Windows builds. **To check before UE5 setup:** 32 GB RAM and about 1 TB of free SSD. **Before release:** High/Ultra tiers need testing on a stronger PC (borrowed or rented cloud). Claude Code is installed on the laptop and the project is opened there. |
| P3 | Budget | Q3, Q10, Q82 | **Not decided yet: plan free-first.** Default to free sources (Fab's free content, Quixel Megascans, open-license libraries, free tools). Every place where spending would make a real difference (asset packs, voice tools, Steam fees of about $100 per edition, legal review, servers, cloud test PCs) gets **flagged with an estimate** so Adam can decide case by case. |
| P4 | Multiplayer in v1 | Q18, Q64–Q72, Q76–Q81, Q102–Q104 | **Single-player only.** Version 1 = both story campaigns + practice and Training Mode vs. AI (Warehouse). **No versus mode, online play, accounts, chat, matchmaking, esports, or broadcast layer in v1.** All of that becomes post-launch updates. Consequences: the game works fully offline; no servers or netcode; no accounts means far less COPPA exposure (a legal review is still recommended before launch); questions on weight-class matchmaking, ranked seasons, spectating, moderation, and anti-cheat are **deferred**, not answered. |
