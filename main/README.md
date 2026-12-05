# Switchyard

The new [Articulation lab](../docs/ARTICULATION_LAB.md) is a separate playable 12-particle physics prototype. Open [its scene](project/overhaul_playground.tscn) and press F6. The guide covers controls, C++ tuning and comparisons with the reference.

## Armed movement test scenes

Open [Parkour Plains](project/parkour_plains.tscn) and press **F6** for a flat baseline using Clockwork-matched run tuning. Its [smoke test](project/tests/parkour_plains_smoke.gd) checks run-up, stopping and reversal. Floodworks retains its faster course-specific run profile.

Open [Paired Plains](project/paired_plains.tscn) and press **F6** to compare Clockwork and Parkour side by side with shared 120 Hz inputs. The always-on live stream at `project/.godot/paired-live-stream.csv` is overwritten twice per second and retains only the newest 1,200 ticks (10 seconds). **P** saves the same bounded rolling window as a paired CSV in the repository's `captures/` folder; **F3** opens Parkour tuning and **R** resets both. **X** maps to Clockwork fall and Parkour Relax.

While Paired Plains is running, live tuning commands can be written to the local ignored file `project/.godot/paired-live-tuning.json` as `{"sequence":1,"values":{"relax_horizontal_drag":150}}`. Increase `sequence` for each command; the scene applies recognized F3 values on its next poll and writes the applied settings and tick to `project/.godot/paired-live-status.json`. This bridge is local-file only and opens no network listener.

Captures from paired, Clockwork, Parkour, and Switchyard scenes go to the repository's `captures/` folder when run from a checkout. Outside a checkout, they fall back to `user://captures`.

Open [Floodworks](project/armed_parkour.tscn) and press **F6** for the 5,140 px parkour course. Run either way through the spillway gaps, take the upper gantries or the lower passage, back-jump into the amber wall in Brace bay, then take the high launch or the return steps in Drop well. At Brace bay, aim right, press **A + Space**, release Space, then tap it again when **Braced** appears. Use **X + mouse** and fire during the push-off.

The six illuminated pads are retry points. Land on one to activate it, press **R** to retry, or use **[ / ]** to jump between drills. Missing a spillway gap returns you to the active pad. **F3** tuning survives a retry. **P** starts and saves a `captures/parkour-*.csv` recording with the active pad coordinates and reset ticks. **H** shows the physical rig and **F2** opens the pose editor.
In Floodworks, holding **A/D** with **X** while airborne adds directional acceleration; release X for the normal air-steering limit.

Open [Armed wall jump](project/armed_wall_jump.tscn) and press F6 to test the wall-brace sequence. For unobstructed airborne movement and ragdoll tests, open [Armed freefall](project/armed_freefall.tscn) and press F6. The freefall scene has no terrain surfaces, spawns above the camera center, and follows the character vertically. Both scenes use the same controls and F3 live-tuning sliders. In freefall, use **A/D** to steer and roll, **X + mouse** to tumble, **G** to cycle gravity, **R** to reset, and **P** to capture.

Switchyard opens a walled orbital sandbox for studying Plazma Burst 2 movement in C++. Milky and the two PB2 targets each use eight atoms and twenty links on the Low physics setting. The floating blocks include a low step, ledges, walls and a raised target.

## 120 Hz clock experiment

Open [Ray Gun Range](project/ray_range.tscn) and press **F6**. Each of the two Switchyard dummies tracks health for its torso, head, arms and legs. Every weapon can break a region by depleting its health. Slot **7** is the CS-BNG and can break regions with its blast alone. Slot **9** starts equipped with the range's C-01y test weapon. **U** switches between stock (three bolts at 0.9 power each) and upgrade 3 (four at 2.1 each). **G** toggles visible blood, **R** restores the dummies, and **P** starts or stops a CSV capture. Direct hits add blood to the affected atoms. Those atoms can keep shedding droplets as they move. The range plays separate firing, dummy-hit and surface sounds. A blood unit spawns three slow-moving droplets and one short splat. The lightly armored dummies can also shed sparks on larger hits. Droplets can settle on a wall or floor and fade. Slot 9 reads the C-01y animation and sounds directly from the same local PB2 1.37.2 archive as the CS-BNG. The default location is the desktop folder `Plazma_Burst_2_Archive-1.37.2`. If you move it, set **PB2 Archive Dir** on the range root. The clip uses its original frame size and advances on the weapon's 30 Hz clock. **Ray Gun Sprite** and `project/assets/range/c01y.png` still accept a single-frame override. On a machine without the archive, the override and built-in sounds are available.

Range projectiles carry their remaining power into the next hit. A direct-hit bolt keeps 30% when the dummy survives and 60% when the dummy is down after the hit. Bolts can pass through thin platforms or ricochet on a shallow hit. The BNG still detonates. A range capture includes cumulative `body_passes`, `wall_passes` and `ricochets`.

For the original visuals, sounds and 30 Hz behavior, launch the [Flash recorder](../pb2-capture/run.ps1) and choose **Switchyard**, then **Normal**. Walk right from spawn to the ray pickup or up the first step for the BNG. The [capture guide](../pb2-capture/README.md) describes the JSONL export. An isolated upgrade-3 torso hit on the first dummy in Flash takes 56.7 health and 52.5 torso health and adds 4.2 blood to its body atom. Later pellets and bleeding can change these numbers before the next recorded frame. The C-01y uses class-zero projectiles. The BNG adds blast damage. The Godot range releases actual limbs and simulates them at 120 Hz, so their paths and the particle images can differ.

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

The checkpoint course still runs through the scripted test below. It exercises the round dummy, checkpoint and exit, and reads the course tuning file.

## C++ walkthrough

1. [platformer_tuning.h](src/platformer_tuning.h) converts 30 Hz reference speeds and accelerations to pixels per second and pixels per second squared.
2. [platformer_course.cpp](src/platformer_course.cpp) reads input, moves a Godot `CharacterBody2D`, and poses the linked character. Follow `move_course_runner()` to see ground acceleration, air steering, jump, and wall contact.
3. [physics_test_chamber.cpp](src/physics_test_chamber.cpp) advances the same visible body with Verlet integration and distance constraints during ragdoll. Position minus previous position gives the displacement from which the solver derives velocity.

See [the physics notes](../docs/PHYSICS.md) for the ActionScript reference locations and the course-specific tuning. The HUD shows horizontal and vertical speed and the latest jump height.

## Compare two runs

For repeatable inputs, run this command once per set of values in [switchyard_tuning.cfg](project/switchyard_tuning.cfg). It records a standing jump, an airborne ragdoll and recovery, a wall kick, the tunnel, the platform route, a fall to the checkpoint, and a shot with each weapon.

```powershell
Godot_v4.6-stable_win64_console.exe --headless --path main/project --fixed-fps 60 --script res://tests/switchyard_smoke.gd -- --capture
```

Godot stores each CSV and its matching CFG in `user://captures` and prints the full path when it saves. On Windows, open `%APPDATA%\Godot\app_userdata\Switchyard\captures`. Compare by tick or elapsed simulation time. The rows include resolved movement inputs, resets, velocity, jump height, and ragdoll and checkpoint states. Position is measured at the runner's feet during controlled motion and at the pelvis during ragdoll. The combat columns track weapon slot, total shots and impacts since reset, active projectiles, and target health.

## Verify the build

Run the smoke checks from the repository root.

To replay the snagged-hand and descending-platform regression cases against the C++ solver on Windows, run `cmake --build main/build --config Debug --target clock_contact_test`, then `main/build/Debug/clock_contact_test.exe`.

For a fresh checkout without an editor cache, open the project in Godot first or run `Godot_v4.6-stable_win64_console.exe --headless --path main/project --editor --quit-after 120` to discover the extension.

`res://clockwork_plains.tscn` is the open, flat 120 Hz Clockwork test scene; `res://clock_sandbox.tscn` keeps the Switchyard geometry.

```powershell
Godot_v4.6-stable_win64_console.exe --headless --path main/project --fixed-fps 60 --script res://tests/switchyard_smoke.gd
Godot_v4.6-stable_win64_console.exe --headless --path main/project --script res://tests/orbital_sandbox_smoke.gd
Godot_v4.6-stable_win64_console.exe --headless --path main/project --fixed-fps 60 --script res://tests/clock_sandbox_smoke.gd
Godot_v4.6-stable_win64_console.exe --headless --path main/project --fixed-fps 60 --script res://tests/clockwork_plains_smoke.gd
Godot_v4.6-stable_win64_console.exe --headless --path main/project --script res://tests/runtime_smoke.gd
Godot_v4.6-stable_win64_console.exe --headless --path main/project --fixed-fps 60 --scene res://tests/physics_chamber_shooting_smoke.tscn --quit-after 180
```
