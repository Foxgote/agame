# Development roadmap — dependency checklist v0.1
Owner direction, 2026-11-29: do not jump to multiplayer before rough HUD, system builder, character designer and abilities. Sandbox first; full narrative campaign core; extraction and economy secondary/deferred. This is a planning checklist, not implementation authorization or resolution of open design questions. [x] = prototype/evidence exists, NOT production-ready; [ ] = outstanding or unverified. Phases overlap; gates are dependencies, not deadlines. Verify current master revision and update statuses before scheduling.

## Responsibility boundary
- Owner: all art, character/creature designs, animation artwork, story, dialogue, narrative/worldbuilding, UI/UX visual and layout design, music and sound creative direction/assets. Owner approves design and priorities.
- Codex: code, simulation, tooling, editor functionality, HUD/UI implementation and data binding, import/export, integration, testing, profiling, build and networking. Use clearly marked neutral placeholders where required to test; do not invent final art, story, UI designs, music or other creative assets. Owner supplies or approves these.
- ChatGPT: facilitate design debates, preserve decisions/uncertainties, critique proposals, help translate owner intent into specifications.
- Codex must maintain CREATIVE_REQUIREMENTS.md as a prioritized request queue: request ID, feature/dependency, why needed, exact deliverable, format/dimensions/units/anchors/states/variants or audio technical requirements where relevant, example placeholder, acceptance criteria, urgency (blocking vs later), implementation interface, and status. Request only what is needed for the next work packages; don't block engineering on polish that can be represented by a placeholder. Owner supplies creative content, not programming requirements that Codex can determine itself. Never assume a final visual treatment or narrative. Ask for approved mockups and flows; implement their behavior.
- Before each phase: specify code tasks vs owner creative deliverables; identify genuine decisions needed now, dependencies, acceptance tests, files and revision. No changes to gameplay without owner approval. Maintain a short next-task queue, not a speculative backlog of active tasks.

## 0 — Baseline and regression
- [x] 30 Hz reference scene/capture comparison; 120 Hz fixed-clock prototype.
- [x] Movement/contact tests; Codex reported native, clock and orbital checks passing. .NET checks blocked by SDK mismatch; orbital exit resource warning.
- [x] Ragdoll, jump, wall kick, ledge, aiming, blade/cannon boosts, projectile tracing prototypes; generic rig preview and separate melee lab.
- [ ] Identify candidate production entry point; preserve reference scenes, tests and historical prototypes. Document build commands and actual architecture.
- [ ] Specify neutral traces/tolerances: run acceleration, speed, air control, jump, fall, support, recovery, recoil, boosts, joint separation. Test corners, cramped spaces, high impulse, repeated reset and render-rate changes.
- [ ] Define units, simulation clock, input commands, event IDs, deterministic same-build replay expectations; do not promise cross-machine determinism.
- [ ] Resolve or document test/SDK/resource issues, asset provenance and outdated docs.
Gate: baseline protected by reproducible tests, no premature solver rewrite.

## 1 — Character body and rig authoring
- [ ] Validated humanoid template with anatomical roles, anchors, attachment points, slot locations, approved collision/mass bounds. Alternate creature rigs later.
- [ ] Establish relation between generic rig builder and playable fixed body; neutral import/export and gameplay regression. Separate artwork from collision/physical parameters.
- [ ] Developer rig builder functions: edit atoms/joints, constraints, capsules, mass, stiffness, pins, forces, poses, textures; preview/play/reset, undo/redo, camera, save/load, versioning and validated export.
- [ ] Sprite/layer ordering, visual offsets, orientation, scaling, skin/portrait import, attachment rules; weapon pose-specific hit regions. Prototype procedural vs authored animation as needed.
- [ ] Animation states: idle, walk, jump, crouch, crawl/prone, slide experiment, aim, fire/recoil, grip, ragdoll/recover, melee/revival. Test asymmetric limbs, constraints and mass.
- [ ] Distinguish player cosmetic customization from developer-defined physical anatomy; secure imports and readable silhouettes.
Owner requests: rig/sprite template and exact anchors, layer conventions, artwork/state list, initial test character and approved visual direction. Codex supplies templates and preview tooling first.
Gate: authored neutral character loads, previews and plays without baseline regressions; cosmetics do not secretly change mechanics.

## 2 — Core combat and body state
- [ ] Weapon data and equipped state: firing modes, rate, charge, projectiles/beams, impulse/recoil, spread, grip, magazine/reload, pickup/drop and slot selection.
- [ ] Infinite reserve ammo across all modes, weapon-specific reload. First-shot accuracy intent, physical recoil, recoil-assisted traversal.
- [ ] Small representative weapon set: starter rifle, suppressive, precision, explosive/propulsion, melee test. No large content catalogue yet.
- [ ] Separate damage, impulse, resistance and structural integrity. Prototype HP/shield/recovery alternatives before decision; no ordinary functional limb impairment in arcade.
- [ ] Fragmentation, broken constraints, corpse interactions, bounded debris, revive eligibility, vital/structural thresholds and revive method (open). Same simulation state regardless gore option; default on, per-category local off; readable revive indicator.
- [ ] Melee C# test environment and .NET 8; review timing/defense before integration. Physical reach, windup, active/recovery, momentum, contact, cue/animation tests.
- [ ] Hit feedback, damage events, sound hooks, readable effects, simultaneous hits, traps, multi-target collision, headshot tests.
Owner requests: weapon appearance/poses, effect/feedback visual designs, revival symbol and animation briefs, sound list. Codex provides actual attachment, event and timing specs.
Gate: lethal, legible and enjoyable baseline fight without unlocks.

## 3 — Abilities, cybernetics and developer-facing system builder
- [ ] Data model for equipment/ability definitions, anatomical slots, internal modification slots, tags, cost/capacity, mass, activation, targets, duration, cooldown, energy and effects.
- [ ] Runtime for activation/eligibility, targeting, interruption, events, modifiers, stacking, lifetime/cleanup, cooldown/resource state and debug traces.
- [ ] Prototype small diverse set: isolated mass change vs directional force; defense, support/revive, stealth/recon or EWAR experiments. These are candidates, not approved catalogue.
- [ ] System/ability builder: compose approved events, conditions and effects, edit parameters, visualize connections, inspect traces, preview, validate bounds/loops/illegal stacking, save/load/version data.
- [ ] Synergy tests (e.g. absorb impulse/store/release energy), counterplay, specialized vs starter rifle, EMP and unaugmented viability; decide energy/capacity/heat separately. No ownership/XP baked into definitions.
- [ ] Test invalid builds, repeated forces, temporary effect cleanup, event ordering and baseline neutrality.
Owner requests: ability concepts, intended behavior/tradeoffs and approved builder UI design; Codex provides supported primitives, data contracts, limitations and rough functional controls.
Gate: meaningful builds can be created and tested offline; simple new abilities authored without changing movement solver.

## 4 — HUD, player character designer, build interface and menus
Start functional HUD alongside combat/abilities rather than waiting for complete art.
- [ ] Bind gameplay state to HUD: health/shields pending, weapon slots, reload/magazine/charge, energy, ability slots/key prompts/cooldowns, status, hit and revive feedback, context prompts. No reserve ammo scarcity.
- [ ] Input mapping, settings, scaling, contrast/readability, accessibility, feedback priority, gore preferences, pause/reset; no final visual design invented by Codex.
- [ ] Player character designer: name/identity, appearance, skins/portraits, palette, live preview, anatomical slots, implant mod slots, equip/remove, incompatible combinations, save/load and reset.
- [ ] Build designer: compare alternatives, show physical and resource tradeoffs, explain synergy/invalidity, presets, test room launch; use unrestricted test inventory separated from future ownership.
- [ ] Menu navigation, sandbox selection, pause/settings, contextual controls; placeholder dialogue interface and portrait binding.
- [ ] Creator rules and loaner gear preview; temporary equipment cannot confer permanent ownership. Test state/UI consistency and invalid equipment.
Owner requests: wireframes, HUD layout/states, designer flow, icons, typography, menu style, portrait/art specifications. Codex describes states, data and interaction requirements, implements approved designs; placeholders explicitly temporary.
Gate: player can create, understand and test a build without console; functional HUD and designer are usable before multiplayer.

## 5 — Entities, maps, NPCs, environmental systems
- [ ] Stable IDs and variable actor counts, controller abstraction for humans/NPCs, teams, spawns/despawns, shared damage/ability path.
- [ ] Map format independent of hardcoded Switchyard; terrain, collision/layers, camera, typed spawns, checkpoints and transitions.
- [ ] Interactables: pickups, doors, switches, triggers, breakables, hazards/traps, platforms, reset, objectives. Gravity magnitude zones; directional gravity and rails separately scoped.
- [ ] NPC perception, platform navigation, firing/cover, ability use, cooperation, difficulty and recovery; no omniscient AI assumption.
- [ ] Encounter primitives: groups/waves, triggers, dialogue hooks, objectives, scripted sequences, failure/restart; bosses later.
- [ ] Effect/audio/lighting integration, cleanup and performance caps.
Owner requests: map themes, tile/prop art, NPC designs, environment effects/audio. Codex supplies map/object schemas, asset dimensions, collision conventions and event hooks.
Gate: two independently defined maps with variable actors and common rules.

## 6 — Integrated offline sandbox
- [ ] Movement/combat test room and resettable larger sandbox: traps, alternative routes, multiple NPCs, quick restart.
- [ ] Character designer + HUD + abilities + combat + pickup/damage/revive operate together.
- [ ] Test viable baseline rifle, precision vs suppression, mobility vs heavy, support, unusual interactions, falls/recovery. No progression dependency.
- [ ] Debug inspector, traces, replay, profiler, build fixtures and reset.
- [ ] Playtest controls, voluntary repetition, invented goals, physical interaction, clarity and enjoyable mastery; fix major crashes, exploits and readability.
Gate: playable offline toy with rough player-facing systems. No production multiplayer before this gate. Early architecture/serialization notes only, not networking development.

## 7 — Map editor and local creation
- [ ] Shared map/entity format for campaign and community; local edit/playtest round trip.
- [ ] Placement, select/transform, grid/snap, layers, multi-select, undo/redo, camera, object properties and asset browser.
- [ ] Logic editor: conditions/actions, timers, counters, traps, waves, objectives, dialogue, checkpoints and reset; validate cycles/limits.
- [ ] Creator rules: allowed equipment/implants by category/ID, standardized or team-specific builds, loaners, cosmetic permissions independent of mechanics, parkour/gravity constraints, respawn rules.
- [ ] Local import/export, versions, missing assets, resource limits, sandboxed scripts, user-content validation. Test PvP, parkour, trap, wave and narrative map templates.
Owner requests: editor UI/UX, visual tool designs, example map concepts and assets. Codex builds functionality and exposes requirements.
Gate: a creator can make/test/share a playable local map without editing code.

## 8 — Multiplayer (after offline foundation)
- [ ] Authority, IDs, commands, serialized state, equipment/map validation. Measure candidate server clock, snapshot rates, prediction/reconciliation and interpolation.
- [ ] Two-client experiment: movement, impulses, projectiles, abilities, structural state, revival, simultaneous hits, latency/jitter/loss, disconnects. Quantify correction errors, bandwidth, tick budget and fairness.
- [ ] Private lobbies and sessions, host/dedicated server choices, map transfer and creator rules, reconnect, admin controls; scaling only after tests.
- [ ] Trust boundaries, anti-cheat, replay diagnostics, rate limits, abuse handling, authentication, matchmaking later.
- [ ] Social playtest: cooperative improvisation, creative goals, voluntary replay, griefing/readability and counterplay.
Owner requests: lobby, scoreboard, spectator and networking feedback UI states once real requirements known.
Gate: stable measured small multiplayer session with actual mechanics; no arbitrary player-count promises.

## 9 — Narrative campaign (core; owner writing/art can proceed in parallel)
- [ ] Owner develops world, characters, premise, themes, narrative arcs, missions, dialogue and endings.
- [ ] Codex supplies narrative tooling, dialogue schema/portrait hooks, scripting/triggers, checkpoints, save/load, encounter and mission authoring.
- [ ] Tutorial and authored vertical slice teaching shooting, movement, ragdoll, boosts, gear, abilities, revival.
- [ ] Full mission sequence, pacing, set pieces, bosses if story requires, original art/music/audio, accessibility, difficulty, QA and localization support.
Gate: complete standalone campaign with no multiplayer population. Not deferred behind extraction.

## 10 — Community and launch
- [ ] Publish/version/discover maps, tags/search, browse/join, ratings/reporting, attribution, migration, moderation and limits.
- [ ] Social lobbies/chat/friends, privacy, report/block, admin tools, custom art moderation.
- [ ] Original or licensed asset inventory and replacement, packaging, supported platforms, onboarding, settings, accessibility, save recovery, performance and operations.
- [ ] Automated regressions, playtesting, balance/issue tracking, security, crash reporting/privacy and deployment.
Gate: polished campaign, sandbox, creation tools, expressive builds, stable multiplayer and viable baseline kit. Owner decides release strategy.

## 11 — Progression and economy (unresolved/secondary)
- [ ] Resolve Q41–60: levels/no levels, ownership, capacity, respec, binding, rewards, access and character identity.
- [ ] Evaluate mode/reward separation to avoid making survival or farming mandatory.
- [ ] Model NPC stock, boss/NPC loot, fixed/random modifiers, rarity, soulbinding, item and currency sinks, price/inflation/saturation, guaranteed alternatives, anti-farm.
- [ ] If approved: transactional inventory/trade, dupe protection, listings/search/history, anti-bot, support contribution, reward validation. No routine durability or forced ammo grind.
Gate: voluntary metagame, not prerequisite for sandbox fun; cut/defer if harmful.

## 12 — Extraction dungeon expansion (deferred)
- [ ] Decide risk/death, recovery, inventory, persistence, co-op/PvP, extraction and rewards. Infinite reserve ammo retained.
- [ ] Procedural cyberpunk rooms/hallways/themes, connectivity, navigation, encounters, boss doors and team roles.
- [ ] Boss mechanics/telegraphs, access/replayability, loot distribution, extraction beacon, success/failure.
- [ ] Test role synergy, leave/continue choice, replay diversity, recovery after failure and farming incentives; connect economy only if approved.
Gate: optional distinct experience that does not subordinate arcade sandbox.

## Continuous
Owner creative production, code quality, physics feel, audio/visual integration, documentation, accessibility, asset rights, performance and safe data boundaries. Each work item has a responsible party, evidence, dependencies, bounded acceptance and approval. Do not infer that an unchecked item is absent without inspecting. No arbitrary deadlines or new feature locks.
