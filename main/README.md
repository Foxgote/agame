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
