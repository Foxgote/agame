# Articulation lab

Open `main/project/project.godot`, open `overhaul_playground.tscn`, then press **F6**. For a side-by-side movement reference, run `clock_sandbox.tscn` in a second instance and select slot 7. The lab needs no reference art archive. [Prototype scene](../main/project/overhaul_playground.tscn) · [120 Hz reference](../main/project/clock_sandbox.tscn)

| Input | Action |
|---|---|
| A/D or Left/Right | Accelerate along support. In flight the axis follows gravity. In zero gravity it follows the body. |
| W/Space or Up | Push off a supported boot. Release early for a shorter jump. |
| S or Down | Bend the hips and knees and shorten the stride. |
| Hold X | Relax the joint motors. A/D adds a bounded turning assist. Release X to restore effort. Contact with a load-bearing surface helps turn the body back onto its feet. |
| Hold E | Reach for the amber ledge with one arm. The ring appears once the palm makes contact. Release E to let go, or hold X to interrupt and tumble. After an overload, release E before trying again. |
| G | Cycle gravity through down, right, up, left and zero. |
| F | Switch the simulation between 120 and 60 Hz. |
| H / R | Toggle the diagnostic overlay / reset the body in the current gravity. |
| P | Start a physics recording. Press P again to save. Closing the scene also saves an active recording. |

From spawn, let the boots settle, then press **A + Space + E** together. When the ring appears on the ledge to the left, release A and Space. Keep holding E to hang, then release it mid-swing to feel the carry. For a backflip, use the flat floor, jump, briefly hold **X + A** after takeoff, then release X and hold D through the landing.

The orange boots are the jump contacts. With debug enabled, teal outlines show collision disks, teal lines show requested joint directions, orange lines show contact normals, and the orange dot marks the center of mass. Peak load shows the largest fraction of any active motor's torque budget used that tick. The hand's separate load readout shows the fraction of available grip force in use.

Recordings appear as `xpbd-*.csv` in the checkout's [captures folder](../captures/). Standalone builds use `user://captures`. Each row represents one fixed simulation tick and includes the inputs the solver received, gravity, body motion, boot support, grip state and load, plus position, velocity and touched surface IDs for every particle. Distances use pixels, velocities use pixels per second and angles use radians. Particle indices follow the order in `humanoid()`. The `seconds` column measures simulated time since recording started and continues across resets and clock-rate changes.

## How a tick works

The rig owns particle positions and velocities. Center of mass, momentum, spin and support are measurements of those particles. The renderer interpolates the last two positions. A frame can consume up to eight fixed steps and the HUD reports discarded backlog in seconds.

1. `Body::measure` checks each boot's contact against the current gravity and surface position. A grazing hit can appear in diagnostics without enabling a jump. Other load-bearing limb contacts can help recovery.
2. `Body::drive` reads input and support, ramps motor authority and requests a pose. Ground acceleration is limited by traction. Jump, aerial steering, and voluntary spin are explicit gameplay assists. The spin assist applies velocity around the mass center. Fast drift carries through an input in the same direction.
3. `Body::step` predicts particle positions in pixels and seconds. Each iteration solves structural distances, signed joint limits, finite-torque pose motors, the active hand attachment, then terrain. Ragdoll removes active effort while retaining passive structure. The solver reconstructs velocity once and applies a velocity-level surface response.
4. `slide_disk` sweeps against the faces and circular tips of finite two-sided segments. Solver passes begin from the previous terrain-safe positions. Interior points along each bone also sweep, distributing their response to the endpoints by inverse mass and location on the bone. The bounded slide discards unresolved travel at a tight corner.

Holding E requests shoulder and elbow angles for the nearest reachable handhold. Only a recorded palm collision still within 0.15 px of that surface can start a grip. A compliant point constraint pins that palm at its contact position and caps force each tick. The planted arm uses 45% of its usual motor torque so the elbow can yield. The torso's recovery assist waits for boot support while hanging. Releasing removes the constraint, so the body enters the next step with its current velocity. [Hand plant](../main/src/overhaul/hand_plant.cpp)

The material model uses a static friction threshold and a kinetic slip budget derived from normal correction per second. Restitution acts on approaching impacts above 45 px/s. The lab surfaces are stationary and use zero restitution. This first implementation approximates shafts with overlapping swept disks. Exact continuous capsule rotation, moving surfaces, self-collision and actor-to-actor collision are later work. [Solver and rig](../main/src/overhaul/solver.cpp) · [Terrain](../main/src/overhaul/terrain.cpp) · [Godot input and drawing](../main/src/overhaul/playground_node.cpp)

## Tune it

| Change | Where to start |
|---|---|
| Takeoff or short taps | In `Tuning`, change `jump_speed` (px/s), `jump_cut_window` (seconds), or `jump_cut_fraction`. Compare four held ticks with 32 at 120 Hz. |
| Run-up or aerial steering | `speed` is the requested running speed. `ground_accel` and `air_accel` are in px/s². Adjust floor material separately when testing traction. |
| A limb's mass or proportions | `humanoid()` defines the rest positions, masses, radii, bones and actuator triples. Moving a rest point recalculates connected rest lengths and angles. The rig is authored in C++. Locomotion requires designated hip, chest and boot indices. |
| A joint feels limp or too forceful | Higher compliance permits more angular error. Torque caps the accumulated motor multiplier at torque × effort × authority × step². `damping_time` controls resistance to rate error. Adjust the passive bend bounds separately so the relaxed joint still bends as intended. |
| Crouch or walking silhouette | Each joint has a signed gait amplitude and tuck offset in radians. The walk cycle follows measured tangent speed. Foot planting and authored animation layering are open. |
| Surface grip or solver budget | `playground()` defines endpoints and materials. `Tuning::iterations` sets the solve budget independently of Hz. Check the bone error and per-step time after changing it. |
| Handhold strength | Mark a static segment with `handhold`. Lower `grip_force` to make the hand slip sooner. Higher `grip_compliance` permits more give. The current grip breaks after 60 ms at capacity with over 4 px of drift, or immediately over 20 px. |

## Verified checkpoint

The implementation branches from the handover at `65817aef`, which includes published gameplay through `5ebf6867`. The owner's local v6 Switchyard experiments remain in their original worktree. The prototype uses its own solver, scene and controls. [Original brief](PHYSICS_OVERHAUL_HANDOVER.md)

At 120 Hz, the Godot scene test applied the same inputs to a resting prototype and the slot-7 reference. The measurements use the prototype's mass center and the reference controller's root.

| Measurement | Prototype | Reference |
|---|---:|---:|
| Distance after 32 ticks holding right | 33.6 px | 34.9 px |
| Jump apex, 4 ticks held | 15.0 px | 15.1 px |
| Jump apex, 32 ticks held | 84.7 px | 84.1 px |

In a separate flat-floor native fixture the prototype ran 221.6 px in one second at 120 Hz and 222.8 px at 60 Hz. With a half-second of input from rest, the ordinary floor gave 94.3 px and the slick material gave 9.1 px. Other checks cover unequal masses, fixed and coincident endpoints, signed limits during tumble, recovery, a body in a low slot, disk sweeps into a thin wall/corner/tip, a quarter-turned room and gravity, and 1,200 px/s horizontal drift in zero gravity. The scene test also checks render grouping at 30/60/120/144 FPS and reports dropped time for an injected stall.

In the flat-floor backflip check, X + A begins 75 ms after jump. At 120 Hz, a 240 ms hold produced 395° of backward turn by first boot contact and five consecutive upright, supported, forward-moving ticks by 1.26 s. At 60 Hz the same hold undershot a full turn. A 300 ms hold produced 375° and met the same walking check by 1.27 s.

The Godot test jumped from spawn and caught the marked ledge in 0.24 s at 120 Hz and 0.27 s at 60 Hz. At both rates it held the same anchor for two seconds with both boots clear. In a separate early-release trial, speed across the release tick went from 98.7 to 96.2 px/s at 120 Hz and from 103.4 to 98.3 px/s at 60 Hz. Native tests also exercise overload, interruption with X, ordinary unmarked surfaces and release in free space.

Two Release runs on an Intel i7-12800HX measured 29–31 µs median and 39 µs p95 per tick. The slowest tick in each run was 0.33 ms and 4.32 ms respectively. Each run covered 1,800 ticks with one body, 11 bones, 10 joints, 12 static segments and 10 solver iterations. Peak bone error was 1.34 px on that trace with E released. These are elapsed CPU-side solver timings collected while scene checks also ran. GPU frame time, large crowds and projectile workloads still need profiling. The current terrain loop scans all segments with swept bounds rejection. A spatial index belongs with the larger-world trial.

Build and run from the repository root on Windows with the C++ toolchain and Godot 4.6.1. Use the path to your Godot console executable in place of `godot`.

~~~powershell
cmake -S main -B main/build -DGODOTCPP_USE_HOT_RELOAD=OFF
cmake --build main/build --config Debug --target agame_ext
cmake --build main/build --config Release --target overhaul_check
main/build/Release/overhaul_check.exe
godot --headless --path main/project --editor --import
godot --path main/project --script res://tests/overhaul_smoke.gd
godot --path main/project res://overhaul_playground.tscn
~~~

The next small traversal test is a shallow step at boot height. Compare whether a grounded walk clears it from either direction before extending the grip to moving ledges.
