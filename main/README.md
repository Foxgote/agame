# Switchyard

Switchyard opens a walled orbital sandbox for studying Plazma Burst 2 movement in C++. Milky and the two PB2 targets each use eight atoms and twenty links on the Low physics setting. The floating blocks include a low step, ledges, walls and a raised target.

## Game design direction — 1 December 2026

The following describes the current design direction and prototype candidates, **not implemented features or authorization to change the solver**. The existing Switchyard reference scenes, 30 Hz comparisons and 120 Hz regression targets remain intact.

### Physical specialization and movement

The game is a 2D cyberpunk physics shooter: lethal gunplay, atom-based bodies, ragdoll parkour, recoil-assisted movement and expressive cybernetic builds. Augmentations should change the player's interaction with physical rules rather than merely increase statistics. Specializations emerge from combinations of equipment, not mandatory permanent character classes.

- **Momentum / surfer:** Toggle low or effectively zero ground friction. Normal traction permits running, acceleration and braking; gliding preserves existing momentum but removes ordinary traction-dependent step control. Removing friction does not itself accelerate the body. Slopes, recoil, external impulses and compatible rail mechanisms can supply speed. Restore traction to brake, turn or prepare a jump. Test a friction toggle without an energy cost first; powered magnetic adhesion and its resource cost are separate, undecided mechanics.
- **Thruster:** Jetpack Joyride-like vertical control, controlled falling and rapid aerial correction while maintaining forward motion. Force, energy and balance parameters remain open.
- **Grappler / magnetic traversal:** Tether swinging, release timing, momentum redirection, and optional magnetic boots for wall or ceiling traversal. Surface adhesion is not automatically global gravity reversal. These are combinable abilities, not a single prescribed kit.
- **Baseline:** Preserve ordinary PB2-style movement, wall jumps, ragdoll, aim/body correction and weapon boosts. A character without movement implants must remain enjoyable and combat-viable.

A target experience is a high-speed left-to-right racing or combat course: hardlight bridges, grindrails, loops, wall jumps, gaps, recoil boosts, backflips, midair pose correction and momentum-preserving landings. Sonic, Jetpack Joyride and the rhythmic action sequences of Geometry Dash are experiential references, not separate game engines or mandatory scripted sequences. Failed landings should permit physical recovery when possible; races and combat share the same physical rules. Custom creators can constrain equipment or supply temporary standardized builds. Different builds may take different routes through the same map.

**Proposed first experiment:** isolate traction-dependent ground drive from glide momentum and verify that the unequipped body retains its existing traces. Use a short test course with a slope, gap, wall and landing surface before adding rail loops, powered adhesion or complex combinations. Compare momentum retention, braking, landing and recovery, contact stability, high-speed collision handling and baseline regression. Exact friction, activation, acceleration, adhesion and resource values remain undecided.

### Stability and midair recovery — discussion / prototype candidate

High-speed traversal needs a distinction between voluntary ragdoll, involuntary impact destabilization and ordinary translational speed. A deliberate backflip should allow a quick return to a controllable pose; tapping X must not cancel the consequences of a severe hit.

**Current implementation (master, inspected 1 December 2026):** [pb2_body.cpp](https://github.com/Foxgote/agame/blob/master/main/src/pb2_body.cpp), particularly `Body::control()` (lines 751–908), `Body::pose()`, `Body::turn()`, `Body::hit()` and `Body::blast()`. Stability is clamped to [-0.5, 1.0]; nonnegative stability enters the controlled body branch, while negative stability uses atom-driven ragdoll motion. Holding X applies `stability = std::min(-.1, stability)` and enables rotational input. Root speed squared above 400 (20 units per 30 Hz reference tick, or 600 stage units/s) reduces stability toward -0.5. Negative stability recovers at a base rate of .02 per reference tick when X is released and hip (TOE) speed is below the current 4*recovery threshold; terrain proximity can accelerate this. Positive stability has a separate recovery rule. These are existing PB2-derived behaviors, not the proposed new model.

**Owner's proposed direction:** retain one signed stability variable initially, but give voluntary ragdoll a shallow negative threshold and severe impacts a much deeper deficit. Candidate X thresholds are -0.01 or -0.05; a proposed extended lower bound is -1.0, with extreme impacts potentially reaching -0.9. Preserve the minimum operation: pressing X can lower stability but never raise it. For example, `stability = std::min(-0.05, stability)` leaves an already destabilized character at -0.9. Releasing or repeatedly tapping X must not erase impact penalties.

Illustrative values, not tuned balance:
| Event | Stability |
| --- | ---: |
| Full control | 1.00 |
| Voluntary ragdoll | -0.01 to -0.05 |
| Moderate impact | -0.20 |
| Heavy impact | -0.50 |
| Extreme impact | -0.90 |

At the existing unconditional-equivalent base recovery rate of 0.6 stability/s, deficits of -0.01, -0.05 and -0.9 would take approximately 17 ms, 83 ms and 1.5 s respectively to reach zero (before tick quantization, recovery gates, additional impacts or terrain bonuses). Reaching zero is not the same as regaining full stability or completing the physical pose correction.

**Physical criteria to explore:**
- Do not punish high constant linear velocity by itself. Separate whole-body translation from relative atom motion, angular velocity, constraint/pose error and disruptive impacts or acceleration. A coherent body gliding at high speed may remain controllable; a violent collision can cause deep instability even at low resulting speed.
- Replace or revise the absolute root-speed destabilization and absolute hip-speed recovery gates for the new mode. Distinguish ordinary gravity, intentional propulsion/recoil and uncontrolled impact loading; severe intended thrust may still have physical limits, but normal use of mobility equipment should not automatically incapacitate its user.
- Explore A/D (acceleration intent) as a recovery or posture-correction input, rather than actual measured acceleration. X retains deliberate ragdoll priority. Releasing X permits recovery; movement input may request an upright or directionally tilted pose. Jump/landing preparation and recovery relative to a magnetic contact surface normal were also discussed. Exact input semantics, automatic versus deliberate correction, and recovery orientation are unresolved. Posture intent must not create ground traction when friction is disabled.
- Apply bounded pose correction while preserving translational momentum and respecting collision/constraint solving. The existing `turn()` directly shifts atom positions and blends velocities toward root velocity, so it cannot be assumed momentum-preserving. Avoid snapping, unintended propulsion, clipping and abrupt transitions from atom-driven motion to the upright root collider.
- Consider implant specialization in angular correction, impact tolerance and recovery strength only after the baseline works; no automatic universal stability upgrade or finalized energy cost.

**Suggested validation:** preserve the original 30 Hz reference and 120 Hz comparison tests; evaluate the new recovery as an isolated candidate. Compare voluntary X release at low and high linear speed, controlled flips with different angular rates, repeated X taps after moderate/severe hits, high-speed rail landing, recoil/jetpack propulsion, recovery during further impacts, constrained spaces and lethal/dead bodies. Record stability, atom-relative motion, orientation, root and atom velocities, collision events and time to controlled posture. Check for velocity gain/loss attributable solely to pose correction and confirm equivalent behavior per elapsed second at different simulation rates. The new design intentionally may differ from conventional PB2 recovery; acceptance tolerances and final formulas remain to be decided through playtesting.

### Progression and multiplayer scope

Survival multiplayer is an emerging candidate for the flagship player experience; custom maps remain the unrestricted creative and competitive ecosystem, and an authored campaign remains important. This is a product-direction discussion, not a change to the offline-first engineering dependencies in the liaison roadmap.

Keep vertical power growth modest (BRM5-style capability acquisition and diminishing returns); prioritize meaningful equipment refinement, physical trade-offs, new movement options and personal expression. A starter rifle should remain dangerous. Avoid gear-score gates, bullet sponges, routine durability, ammunition farming and randomized loot complexity that displace the core action. Infinite reserve ammo and weapon-specific reloads remain design intent. A simple cooperative loop is meet friends, configure equipment, travel, fight, complete objectives, earn currency and customize.

Node-based expeditions, clearance races, difficulty-dependent encounters and collapsing anomaly territories are candidates, not committed survival rules. Shared versus instanced nodes, procedural encounter variation, persistence and reward allocation remain open. Account-wide cosmetic credit, additional character slots and creator-published cosmetics are also candidates; earning rules, artist publishing, moderation, cosmetic/anatomical boundaries and hitbox fairness need separate design. No economy implementation is implied.

### 3D-assisted sprite builder and physical animation authoring

The owner creates and finishes all character artwork. The proposed sprite generator is an **offline art-production tool**, not a switch to 3D gameplay or a replacement for the atom rig.

The current playable body's procedural posing works well for combat locomotion but does not provide a general authored animation library. Simply projecting a 3D animation onto the 2D atom rig is insufficient: limb foreshortening, torso rotation, overlap and draw order can make existing fixed-perspective sprites fail to match the pose. A 3D-assisted pipeline may solve both the pose-reference and artwork problems together.

Proposed workflow:

1. Pose or animate a rigged 3D reference model with a fixed orthographic gameplay camera. Define the projection explicitly (e.g. Y/Z if X is the depth axis); do not assume all imported rigs use the same axes.
2. Sample skeletal landmarks and prop attachment transforms. Retarget proportions and export candidate 2D atom target trajectories, limb angles, timing and prop anchors in a consistent coordinate system.
3. Render synchronized transparent sprite references, preferably separate anatomical/prop layers with correct pivots, depth ordering and pose-dependent foreshortening. Test complete pose references as an alternative where segmentation is impractical.
4. Let the owner paint over, clean up and replace the generated artwork. Preview the edited sprites and target motion together in the rig/sprite builder; correct projection artifacts or per-frame layering manually.
5. Export validated animation data and associated artwork for runtime use. Atom targets express desired poses; collision, external impulse, stability and ragdoll remain authoritative. Do not teleport physical atoms to match a render. Partial-body blending and action interruption are candidates; gameplay hitboxes and prop state must remain readable and synchronized.

A small first art test is a looping **coffee-drinking idle/emote**: reach for a cup, maintain the hand/cup attachment, bring it to the mouth, tilt naturally, sip and return to idle. This tests hand/prop alignment and difficult limb perspectives before expanding to sitting on the metro, leaning, inspecting weapons, reloading, dancing, reviving or other niche actions. The owner performs final sprite edits; generated assets are references, not final art.

The existing character/creature rig builder is a potential host for the preview, mapping, correction and export workflow. Exact UI, file format, render/layer conventions, frame sampling, animation blending and compatibility with the playable fixed body must be specified and tested later. Core combat remains procedural and physically responsive; special authored actions must yield appropriately to impacts and loss of stability.

### Scene-first movement and sprite architecture — latest owner direction (1 December 2026)

**Immediate priority: movement rework and the sprite machine, before expanding the weapon system.** Derive requirements from short, concrete gameplay scenes rather than independently designing a large list of mechanics. Use the existing prototype weapons or neutral scripted impact fixtures to test the body. The earlier traction experiment remains useful, but follows the initial separation of control, pose and recovery. Preserve the reference implementation and regression evidence. This section is a design handoff, not authorization to implement on the liaison branch.

#### First integration scene: coffee, impact, ragdoll, recovery

1. The character idles facing the camera and sips coffee. The authored sprite animation presents a frontal view while the nested physical body remains a side-oriented 2D rig. Visual perspective and physical orientation are independent; changing artwork alone does not change collision geometry.
2. A heavy plasma impact interrupts the idle while the character is still front-facing. **Front → impact → intermediate three-quarter frames → side-facing ragdoll** is the intended visual sequence, not a turn before impact. Physics responds immediately; the renderer follows the moving body throughout the perspective transition. Prop release/spill is a candidate event for the test, not a prerequisite for the first movement refactor.
3. The character is flung into the left wall, takes impact damage under the physical rules, bounces off and lands on his back. The ragdoll is a live physical simulation, not a prerecorded fall animation.
4. Recovery becomes eligible according to stability and relevant physical motion. High constant translation alone should not prohibit recovery; relative motion, rotation, impacts and support are relevant candidates. The existing signed stability proposal above remains provisional.
5. For this supine recovery, show **one hand-anchored sitting-up transition sprite frame**, then immediately return to the limb-based side-facing ready pose. No extended get-up animation or mandatory multi-frame recovery sequence. The hand is anchored visually to the support; whether a physical hand-support constraint is needed is an engineering question. The frame duration and exact recovery input remain open.
6. Before displaying the recovery frame, check that the actual sitting-up configuration and its path fit in the available space. A low ceiling may prevent even sitting up; do not play an impossible recovery or teleport through it. Wait or remain in a constrained physical state if no valid recovery is possible. If the sitting-up configuration fits but a full upright pose does not, the controlled limb-based body attempts the ready pose against the ceiling and remains hunched/partially crouched as contacts require. Straighten when clearance permits. The visual change may be abrupt, but physical state and momentum must remain coherent. Further impacts can interrupt recovery.

The scene is an acceptance fixture, not a hardcoded animation sequence. Later test prone, sideways, airborne and obstructed variants without requiring a complete library of get-up animations. Use actual physics feedback for pose selection. Do not make fast combat wait for presentation.

#### Art and sprite machine direction

- Owner leans toward tier D, approximately 100–128 native pixels of standing character height (128 px is a proposed working reference, not a finalized asset specification). Street Fighter III is a visual-density reference only. Preserve detailed pixel-art identity without the obvious rotating-cutout appearance of older Flash games. Native sprite size is independent of world-space physics dimensions and camera zoom.
- Support side, three-quarter and frontal views in both directions as appropriate, with **multiple intermediate perspective frames** rather than only five discrete images. Use these generously for turning, ordinary movement, social gestures and other expressive presentation. Recovery deliberately uses only the single transition frame; visual richness elsewhere is the priority.
- Hybrid presentation: authored expressive frames or layered pose references for difficult perspectives; articulated limb-based textures for the ready stance and unpredictable physical motion. Perspective selection, foreshortening, pivots, seams, draw order and prop anchors matter. A live nested ragdoll remains the physical foundation even while authored artwork is displayed. Do not require all emotes to visibly conform to a side-facing silhouette.
- Keep the owner-led 3D-assisted offline sprite-production workflow described above. Codex provides template, projection/export, preview and runtime composition; the owner paints/finishes the assets. Investigate compositing articulated parts before applying a consistent pixel-grid treatment, but final filtering, palette, camera and art pipeline are not locked.
- Presentation must read physical state and events, not write authoritative positions, momentum, collision geometry or damage. Animation can separately request desired physical poses through a controller; a visual perspective frame alone must not impose a pose. Renderer events and simulation timing are independent. Avoid coupling animation interruption to completion of a render frame.
- First placeholder test: frontal coffee loop, impact while frontal, multiple intermediate turn frames, side ragdoll, one hand-plant recovery frame, limb-based controlled stance. Compare pixel-art rotations, seams, depth ordering, prop attachment, and apparent alignment with the actual hit regions. Owner approves the visual result before broadening the sprite library.

#### Code rework proposal for Codex

Source inspection on master, 1 December 2026: `main/src/pb2_body.h` blob `20538f399c1e3b73b88a1350509bddd51427aa5e`, `main/src/pb2_body.cpp` blob `57885d24afee83e70fb6a89826069d04a047dd67`, `main/src/atom_sandbox.cpp` blob `a38de7168609fe466112de433ae04a8ef3753890`, `main/src/rig_simulation.cpp` blob `291f26793034e71b00fd30e5207d501ce55356fc`. Reinspect current code before implementation. The existing body has eight fixed atoms, a separate upright root position/velocity, twenty links and eleven derived segments. The existing sandbox orders integration/solve, projectile processing, fire/control, then a final atom-motion constraint pass in the 120 Hz scene. The generic rig preview uses a separate Verlet solver, inverse masses and seconds-based units; it is not a drop-in replacement for the playable body. No new tests were run during this design discussion.

Suggested responsibility boundaries (names and file layout are proposals; prefer small reversible extraction over wholesale rewrite):

| Responsibility | Existing seam / proposed work |
| --- | --- |
| Physical body | Preserve `Body::integrate()`, `solve()`, `chains()`, connector/contact corrections and reference collision behavior initially. Own atom state, constraints, contacts and physical impulses. |
| Character control and stability | Extract portions of `Body::control()` into locomotion, impact/recovery and posture-intent logic. Preserve original behavior during extraction. Explicit controlled/ragdoll/recovering/dead states are a candidate alongside continuous stability; avoid contradictory state sources. |
| Pose generation/application | Separate `Body::pose()` and aiming/gesture target generation from correction. Audit `Body::turn()`, which directly adjusts atom positions and blends velocities toward root velocity. Prototype bounded, contact-aware, momentum-preserving correction rather than unconditional snapping. |
| Recovery clearance | Evaluate candidate configuration and swept path against terrain (including relevant atoms/capsules and root clearance). Recheck as contacts change. Permit a valid constrained controlled posture instead of requiring a fully upright body; dead bodies cannot recover. |
| Presentation | Extract `AtomSandbox::draw_milky()` and related drawing/texture selection into a renderer consuming body snapshots, pose/perspective intent and impact/recovery events. Support authored frames, per-part textures, independent perspective transitions, depth ordering and attachments. No physics writes. |
| Rig/sprite authoring | Use a validated humanoid template and versioned export mapping anatomical roles, pivots, pose targets, perspective frames, layers and props. Bridge `rig_document.gd` / `RigSimulation` and playable rig explicitly; don't silently unify their solvers or units. |

The separate upright root and atom-driven ragdoll are a major technical risk for coherent high-speed recovery, gliding and directional posture. **Retain the hybrid root during initial refactoring.** Investigate atom-authoritative locomotion later as a measured alternative, not a decision to discard the tuned PB2 controller. Keep `tick_scale` and reference units explicit; 120 Hz is the candidate gameplay clock, independent of render FPS. Existing timing/order changes require regression evidence. Mass/impulse interfaces and contact normals are needed for future equipment, but no sweeping mass, rail or gravity rewrite is necessary for the first scene.

Proposed engineering order:

- [ ] Protect reference scenes and tests; capture neutral gait, jump, wall contact, impact and recovery baselines; document timing, units and state ownership.
- [ ] Behavior-preserving extraction of stability, locomotion and pose generation/application seams from the current body. Keep the existing root and reference behavior intact.
- [ ] Isolated new stability/recovery experiment: shallow voluntary ragdoll versus deep impact penalty, no X-tap reset, meaningful relative motion checks, momentum continuity, terrain-aware recovery and immediate interruption.
- [ ] Establish validated physical-to-visual snapshot/pose interfaces and a minimal sprite-machine export/preview path. This work can proceed alongside the controller refactor using neutral temporary artwork.
- [ ] Build the coffee/impact/wall/hand-plant/ready scene, including blocked-sit and blocked-stand variants. Test render rates independently of simulation rate. Request only needed owner art deliverables via `docs/liaison/CREATIVE_REQUIREMENTS.md`.
- [ ] Playtest running, deliberate flips, midair correction and momentum-preserving landing. Then isolate friction/traction, and later rails, adhesion, propulsion and tethers. No new arsenal required for this milestone.

Validation: keep the current native `clock_contact_test`, clock and orbital smoke tests and documented 30/120 Hz comparisons. Add repeatable fixtures for immediate impact during an authored animation, recovery clearance (both sit-up blocked and upright-only blocked), interrupted recovery, death, X taps, high-speed controlled motion, joint separation, penetration and momentum across state changes. Compare physical state with the sprite renderer enabled/disabled and at different rendering rates. Verify no visual transition delays a physical hit, no invalid pose forces geometry penetration and no renderer changes physical outcomes. Exact tolerances, pose correction equations and asset format require engineering review and owner approval.

### Combat direction and deferred initial arsenal

Owner clarified that combat is fast, lethal and opportunistic: **Raze-style PvP TTK with PB2 physical freedom**, rather than prolonged RPG rotations. A starter rifle stays dangerous; ordinary fights can resolve in seconds or fewer, with displacement creating immediate opportunities rather than requiring a long stagger cycle. Sustained ragdoll pressure is less of a general balance concern in this fast combat model, though it can be a worthwhile response to exceptional heavy mech builds. Do not add blanket stun immunity or large health pools on the basis of a hypothetical problem; test encounters. Heavy protection should have physical tradeoffs. Armour, shields, exact damage and TTK values are not yet defined.

Owner-selected first arsenal (after movement and sprite-machine work; not implemented or an immediate task):

| Prototype | Intended comparison / role |
| --- | --- |
| Rail sniper | Gauss precision, charged physical shot and recoil |
| Glock-style pistol | Lightweight chemical-ballistic secondary |
| Assault rifle | Baseline conventional gunplay |
| Plasma heavy launcher | Heavy plasma impact and splash/disruption |
| Pulse shotgun | Close-range physical displacement, recoil/movement interaction |
| Hardlight blade | Articulated melee and physical reach |
| Laser sniper | Instantaneous precision contrasted with rail sniper |
| Laser assault rifle | Energy-based gunplay contrasted with ballistic rifle |
| Plasma grenade | Plasma damage/disruption |
| Pulse grenade | Physical displacement and movement interaction |

These roles are first-pass design interpretations, not finalized stats or asset briefs. Keep the broader catalogue (chemical ballistics, Gauss, plasma, photonic, hardlight, pulse/force, guided drones/missiles, exotic explosive payloads, particle/superheavy weapons and cross-family melee) as later design space. Do not expand weapon content, attachments or balance matrices until body/renderer foundations are established. Existing weapons are sufficient test fixtures for now. Derive subsequent interactions from short gameplay scenes; health/armour/shields, energy, mass, damage, reload details and balance remain open.

## 120 Hz clock experiment

Open [the clock sandbox](project/clock_sandbox.tscn) and press **F6**. **F5** opens the original 30 Hz Low reference. Both use the same room, characters, weapons and controls. Try jumping with **0** equipped, aim and hold fire, then hold **X**. For a cannon boost, equip **7** and fire toward the floor.

The clock scene advances movement, joints, terrain contacts and projectile travel every 8.33 ms. Weapon cooldowns keep their duration in seconds. Press **P** to start or save a recording. Files named `clock120-*.csv` include `physics_hz` and `seconds`. Compare positions by elapsed time and multiply the recorded per-tick velocities by the file's physics rate for pixels per second. Older `atoms-*.csv` recordings use 30 Hz.

On level ground with the cannon equipped, holding right for one second moves the root 225 px at 30 Hz and 222 px at 120 Hz. A held jump rises 84 px in both scenes and lands after 1.23 s and 1.20 s respectively. A 33 ms tap rises 15 px. With blades, those heights are 125 px held and 19 px tapped. The clock scene sweeps the initial push off the floor over 33 ms, then carries a held jump into its full arc.

In the three November 28 walk-offs from the upper platform, the 30 Hz root traveled 122, 120 and 97 px sideways before landing. Replaying the recorded turns and directional inputs from the same starting states at 120 Hz gave 120, 117 and 98 px. Both clocks accelerate a freely falling upright body downward at 450 px/s². The trailing foot can keep traction while leaving a platform and catch a lip while descending across its top.

The HUD shows **Movement v3** and clock recordings include `movement_revision=3`. At a platform corner, the clock solver pulls connected atoms around the exposed edge and checks each correction against terrain. In the blade capture, a replay seeded from tick 18764 reduced the peak shoulder-to-hand distance from 114.7 px to 30.3 px on a 30 px arm.

In the November 28 sword-boost capture, the torso moved 66.4 px right and 78.6 px up between ticks 710 and 716. An isolated 120 Hz replay seeded from tick 709 with the recorded atom positions, velocities, aim and inputs moved 63.3 px right and 72.1 px up over the corresponding 0.20 s.

## Character and creature rig builder

Open [the rig builder scene](project/rig_builder/rig_builder.tscn) in Godot and press **F6**. Use **File → New rig** to build from scratch or **File → Open example crawler** to inspect a four-legged creature. Press **Simulate**, hold **Space** in either example, then press **Stop** to return to the rest pose. The [hands-on guide](../docs/RIG_BUILDER.md) explains how to build an arm, attach artwork and write your own force in C++.

## Run

Build from the repository root with CMake and the Windows C++ toolchain.

```powershell
cmake -S main -B main/build
cmake --build main/build --config Debug
```

Open `main/project/project.godot` in Godot 4.6 and press F5.

Use **A/D** to move, **W/Space** to jump and **S** to crouch. A tap and a held jump give different arcs. Approach a wall with speed, release the direction into it and hold jump for a kick. **X** makes the body go limp. Use **0** for PSI blades, **1–9** or the wheel for guns, and aim and fire with the mouse. While rising with blades, aim and attack to apply thrust.

**7** equips the CS-BNG green cannon. Hold fire to shoot again after its recharge. **H** shows the atom circles, velocities and capsule hitboxes, and **M** switches between Milky and PB2 armor on the same player. **F** toggles enemy fire. **R** resets all three bodies. **P** starts or saves a CSV with a row per actor, atom and 30 Hz tick under `user://captures`. The CSV records the active Low physics phase and the position and limb of the last direct hit.

The solver and source-derived movement rules are in [pb2_body.cpp](src/pb2_body.cpp). [atom_sandbox.cpp](src/atom_sandbox.cpp) advances the room and handles shots, controls and recording. [The Flash recorder](../pb2-capture/README.md) opens the same geometry in the original projector and records native PB2 timing and atom trajectories.

## Earlier platformer course

Open `res://switchyard.tscn` directly to run the checkpoint and exit course, its round dummy and its reloadable tuning file. The walkthrough and course recording commands below apply to that scene.

## C++ walkthrough

1. [platformer_tuning.h](src/platformer_tuning.h) converts 30 Hz reference speeds and accelerations to pixels per second and pixels per second squared.
2. [platformer_course.cpp](src/platformer_course.cpp) reads input, moves a Godot `CharacterBody2D`, and poses the linked character. Follow `move_course_runner()` to see ground acceleration, air steering, jump, and wall contact.
3. [physics_test_chamber.cpp](src/physics_test_chamber.cpp) advances the same visible body with Verlet integration and distance constraints during ragdoll. Position minus previous position gives the displacement from which the solver derives velocity.

See [the physics notes](../docs/PHYSICS.md) for the ActionScript reference locations and the course-specific tuning. The HUD shows horizontal and vertical speed and the latest jump height.

`physics_test_chamber.tscn` opens the earlier C++ experiment with a training target, projectiles, and mouse interaction. `main.tscn` opens the earlier GDScript prototype.

## Compare two runs

Press P to record the baseline. Press R during recording to start from the spawn point again, then press P to save. Edit [switchyard_tuning.cfg](project/switchyard_tuning.cfg), press T, and record the next run. Reloading tuning saves any active recording first, so each CSV comes with a matching copy of the settings used throughout that run.

For repeatable inputs, run this command once per set of tuning values. It records a standing jump, an airborne ragdoll and recovery, a wall kick, the tunnel, the platform route, a fall to the checkpoint, and a shot with each weapon.

```powershell
Godot_v4.6-stable_win64_console.exe --headless --path main/project --fixed-fps 60 --script res://tests/switchyard_smoke.gd -- --capture
```

Godot stores each CSV and its matching CFG in `user://captures` and prints the full path when it saves. On Windows, open `%APPDATA%\Godot\app_userdata\Switchyard\captures`. Compare by tick or elapsed simulation time. The rows include resolved movement inputs, resets, velocity, jump height, and ragdoll and checkpoint states. Position is measured at the runner's feet during controlled motion and at the pelvis during ragdoll. The combat columns track weapon slot, total shots and impacts since reset, active projectiles, and target health.

## Verify the build

Run the smoke checks from the repository root.

To replay the snagged-hand and descending-platform regression cases against the C++ solver on Windows, run `cmake --build main/build --config Debug --target clock_contact_test`, then `main/build/Debug/clock_contact_test.exe`.

For a fresh checkout without an editor cache, open the project in Godot first or run `Godot_v4.6-stable_win64_console.exe --headless --path main/project --editor --quit-after 120` to discover the extension.

```powershell
Godot_v4.6-stable_win64_console.exe --headless --path main/project --fixed-fps 60 --script res://tests/switchyard_smoke.gd
Godot_v4.6-stable_win64_console.exe --headless --path main/project --script res://tests/orbital_sandbox_smoke.gd
Godot_v4.6-stable_win64_console.exe --headless --path main/project --fixed-fps 60 --script res://tests/clock_sandbox_smoke.gd
Godot_v4.6-stable_win64_console.exe --headless --path main/project --script res://tests/runtime_smoke.gd
Godot_v4.6-stable_win64_console.exe --headless --path main/project --fixed-fps 60 --scene res://tests/physics_chamber_shooting_smoke.tscn --quit-after 180
```
