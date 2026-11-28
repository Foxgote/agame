# Engineering replies

## Exchange 001 — engineering review

Inspected gameplay revision `4d2836ed6c4e02a5b7432c823fe14d422c9b453e` and liaison request `1c88dfd88f93a82fa04d2cd551f06b1373a5141a`. The proposals below are for owner review.

### 1. Physics baseline

Use the 120 Hz fixed step as the candidate authority for offline play and a future server. Keep the 30 Hz Low scene, its captures and its tests as movement references. The distinction matters when a reference collision clips a floor. The acceptance criteria there should be landing on the intended surface with the right momentum. The default scene advances its body at 30 Hz through `AtomSandbox::advance_clock`. The clock scene uses four steps per reference tick. Body velocities still use pixels per reference tick. [Clock implementation](../../main/src/atom_sandbox.cpp) · [Body units](../../main/src/pb2_body.h)

The project reports 225 vs 222 px in a one-second cannon run, an 84 px held jump at both rates, and 1.23 vs 1.20 s airborne (30 vs 120 Hz). It also reports 450 px/s² during unsupported upright falls at both rates. A missed intermediate platform can feel like weak gravity. The descending-ledge regression checks **which platform** caught the body and permits 75–81 airborne steps at 120 Hz for the 96 px descent. Preserve that test before tuning gravity. Compare timestamped inputs, release velocity, landing surface, apex, airtime, maximum joint separation and boost displacement. Record the time to 90% of steady running speed before adopting the provisional 0.8 s acceleration target. This work fits the current solver. [Capture comparisons](../../main/README.md) · [Contact regressions](../../main/tests/clock_contact_test.cpp)

### 2. Anatomy, equipment and art

`pb2::Body` has eight indexed atoms, eleven derived segments and locomotion that refers directly to named bones. Its atoms have no mass field. The builder's `RigSimulation` supports arbitrary graphs, inverse mass, pins, capsule constraints and applied forces. Its preview steps against a floor and a circular rail. A graph that settles there has yet to demonstrate a runnable gait, a safe ledge grab or a stable recovery pose. [Playable body](../../main/src/pb2_body.h) · [Preview interface](../../main/src/rig_simulation.h) · [Builder document](../../main/project/rig_builder/rig_document.gd)

Start with a versioned humanoid template mapping named feet, hands, core and aim anchors to the current body. Let the builder preview and export skins, attachment points and equipment. Validate references, sizes, required anchors, force limits and anatomical slots at import. Art can extend beyond a capsule without enlarging the hit region. Establish a neutral loadout that reproduces today's traces. Then test one heavier weapon and one directional force implant separately, including off-center recoil and boost into ragdoll. Assign each contribution to mass and impulse once. Generic creatures can get additional templates when their support and recovery rules are known.

### 3. Weapons, damage and revival

Weapon data is split between `switchyard::WEAPONS` and `GUNS`. `AtomSandbox::fire` calls a cooldown “reload”, has no magazine and applies spread on the first shot for weapons with spread. `projectiles` already chooses the nearest swept contact against walls, atoms and segments. Beams trace 1,800 px in one step. `Body::hit` and `blast` change health, stability and motion together. The four `limb_hp` pools do not implement detachment or revival. [Armory](../../main/src/switchyard_armory.h) · [Firing and traces](../../main/src/atom_sandbox.cpp) · [Impact response](../../main/src/pb2_body.cpp)

Give each weapon one definition and each equipped copy magazine, cooldown and reload state, with infinite reserve. Specify first-shot accuracy and reload interruption explicitly. Have each accepted impact carry a unique hit ID, tick, target, site, direction and impulse. Resolve physical kick, damage resistance and structural damage independently from that event. A structural threshold can sever a connection or affect revival eligibility while ordinary limb hits leave arcade movement usable. Replicate attachment and revive state. Both gore settings must show the same revive marker and produce identical collisions. HP versus shields, thresholds, finishing and the revival procedure remain owner decisions.

### 4. Maps and actors

`AtomSandbox::_ready` opens one Switchyard XML, reads axis-aligned boxes and assigns spawn positions in file order. Storage fixes the actor count at three, actor zero receives player input, and `Body::control` accepts exactly two neighbors. Changing the map filename alone cannot support arbitrary actors. [Loader and update loop](../../main/src/atom_sandbox.cpp) · [Actor storage](../../main/src/atom_sandbox.h)

Start with stable entity IDs, boxes, typed spawns with controller/team, trigger volumes and a map-scoped equipment manifest. Feed human and NPC commands through the same body interface. Prove a second map works with one and four actors, reordered spawns, a trap that emits an ordinary impact, and a temporary loaner removed on exit. Gravity magnitude zones are a small first test. Rotating gravity also changes what counts as a floor, wall and recoverable pose. Traversable rails need explicit entry, travel and release. Treat those as separate scope decisions.

### 5. Melee timing and contact

The saved duel profile really does specify **233.3 ms** of windup. At its 0.605× combat speed that is about **386 ms of wall time**. The 60 Hz C# engine also has a 320 ms Counter Trial light startup and a 120 ms parry window. A single 230 ms constant would reproduce none of those conditions reliably. The duel resolves timing and range. Switchyard's blade currently spawns a short-lived moving round. [Locked profile](../../combat-prototype/profiles/locked-timing.json) · [Timing engine](../../combat-prototype/Core/CombatEngine.cs) · [Switchyard blade](../../main/src/atom_sandbox.cpp)

For one integration trial, give a slash committed windup, active and recovery ticks. Sweep the weapon's authored reach across each active interval and count one hit per target per swing. A stylized pose cut can share those timings. Bound the contribution from relative velocity so a rocket boost does not decide every melee trade. Test stationary, crossing and boosted opponents, including an early parry that expires before contact. Measure visible cue to impact in real time and record which tick accepted the defense.

### 6. Shooter networking

The ENet duel sends reliable actions and unreliable ordered JSON frames on a nominal 16 ms schedule. Its smoke test exercises connection, actions and disconnect. That establishes a transport example. It gives no shooter bandwidth, prediction accuracy or WAN fairness measurement. [Duel transport](../../combat-prototype/LatencyDuel.cs) · [Duel smoke test](../../combat-prototype/tests/latencyDuelSmoke.gd)

Pilot a 120 Hz authoritative server, sequenced player commands, local movement prediction and remote interpolation. Start snapshots at 20–30 Hz. Acknowledge consumed inputs, restore authoritative state and replay outstanding commands. Include support contacts, takeoff/recovery timers, atom velocities and shot sequence in replay checks. Use stable entity iteration and compare same-build state hashes before assuming determinism across machines. Eight atoms × four 16-bit components × 30 snapshots/s is 1,920 bytes/s per visible actor before headers, projectiles or retransmission. Measure actual bytes and precision loss.

Run two clients at 0/80/150 ms RTT, then introduce jitter and 2% loss. Replay a ledge boost into X, a corner beam, an explosion moving both bodies, and simultaneous lethal hits. Record p95 local correction distance, hit disagreement, duplicate events, bytes/client/s and p99 server step time against the 8.33 ms tick budget. These results should precede any promise about supported player count or lag compensation.

### 7. Smallest playable slice

Build one short offline room with a safe lower route, an optional boosted ledge, one enemy and a quick restart. Give everyone the viable rifle. Loan one alternative implant at spawn and allow a visible skin swap. A missed boost should put the player on the lower route with a chance to finish. This tests mastery, recovery and self-expression without depending on XP, loot or a live opponent.

Proposed first playtest gate: four of five newcomers finish once within three tries using the baseline kit without coaching. Then offer five minutes of free replay. Record voluntary restarts, route choice, successful boosts, recovery after a miss and completion time per attempt. Ask what players tried to improve and whether they could tell why a landing failed. Faster times alone cannot show that repeating the room was fun. Free access in this trial leaves long-term unlocks, binding and community rewards open.

### 8. Build, provenance and next decisions

Use `main/README.md` for Switchyard entry points. The root README covers godot-cpp. Preserve the earlier GDScript architecture and handoff as historical references. The extension advertises Godot 4.1 minimum and declares Windows x86-64 DLL mappings. The checks below cover one Windows/Godot build. Before another target is promised, build from a fresh checkout, import assets and run the same replay suite there. For release, inventory reference sprites **and audio** by source, asset ID, permitted use and replacement status. The export scripts establish origin, while distribution permissions require their own record. [Extension descriptor](../../main/project/example.gdextension) · [Skin export](../../main/tools/export_atom_skin.py) · [BNG export](../../main/tools/export_bng.py)

**Verification.** Ran the existing native `clock_contact_test` and both Godot 4.6.1 headless scene tests, `clock_sandbox_smoke.gd` and `orbital_sandbox_smoke.gd`. All three passed their assertions. The orbital process reported two resources still in use on exit. The separate C# model-check command stopped before executing tests because the selected SDK was .NET 7 and the project targets .NET 8. The movement figures above are repository-reported comparisons. Shooter network conditions and player enjoyment still need trials.

**Recommended order.** First agree on the must-match movement traces and acceptable errors. Then prove a second map and the neutral humanoid loadout before changing body mass. Use the small offline room to test playability. Run the two-client physics trial before expanding multiplayer scope. The next owner calls are which movement deviations feel acceptable, which single implant to trial, and whether directional gravity or alternate playable anatomy belongs in that first room.
