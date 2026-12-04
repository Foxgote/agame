# Platformer Physics

## Orbital sandbox

The default scene is `main/project/orbital_sandbox.tscn`. Both the projector recorder and Godot use the terrain and spawn points in `main/project/assets/pb2/switchyard.xml`. Coordinates are PB2 stage units. The C++ simulation advances in 1/30-second steps, independent of rendering. Flash smooths elapsed time over successive frames in `get_fps`, and the player's `GSPEED2` can differ from the enemy's `GSPEED`. A 30 FPS stage setting still allows timing jitter. The recorder saves both values.

The relevant ActionScript is `pb2 decompiled/scripts/scripts/pb2_re34_fla/MainTimeline.as`. Follow `create_player` for the toe, two feet, two hands, body and two head atoms and their twenty links. `Physics` and `Physics2` integrate and constrain those atoms. `TurnBone` drives both position and velocity toward pose targets. `Collision` and `PlayerLogic` drive the root, feet, arm reach, crouch, wall kick, ledge step, PSI boost and X fall. `ApplyLimbDamageToPlayer` and `ApplyWaveDamageToPlayerAtom` resolve direct and radial impacts.

In PB2 1.59 a short jump touches the velocity-expanded floor on the following frame. At full stability and a steady nominal tick, the unarmed launch velocity is −10 and the one-frame tap raises the root by 19 units. Holding jump through the second contact applies another launch. The Flash regression checks the tap against the actual recorded step size and checks that the held jump rises farther. The Godot regression checks armed and unarmed jumps, the blade boost, wall kick, ledge step, aim reversal, ragdoll recovery, weapon hits and render-independent stepping.

The comparison room uses PB2's single-player Low physics setting. On alternating ticks the engine predicts one set of actors from saved atom positions and advances the other set with a doubled step. It solves the chains with one quarter of the nominal spring impulse and averages the saved and solved positions. The native recorder writes the effective `GET_LITE_PHYS()` value and the Flash phase at exit-frame. Godot records which actor was predicted on each tick. Flash also has a multiplayer room setting labeled Classic or New Physics.

Milky's Unity sprite layers follow the player atoms. Elbows and knees bend between the simulated endpoints. Eleven capsule hitboxes span the arms, legs, torso, neck and head. Direct shots test the capsules and atoms against the nearest wall. Terrain can push a connector when a platform edge fits between its supporting atoms. These connectors extend the original atom geometry and can change contact at platform corners. Press M to see the PB2 armor on the same pose.

The armor and weapon atlases use the local XFL symbols. Rebuild them with `python main/tools/export_atom_skin.py` and ImageMagick. The CS-BNG uses upgrade three in both rooms. The orb travels 30 units per nominal tick, applies a proximity blast after its third tick and detonates on contact. Its fire and impact sounds come from the 1.59 XFL. The animated gun, orb and blast frames come from the local 1.37.2 sprite export. Rebuild those assets with `python main/tools/export_bng.py <archive-directory>`.

## Earlier Switchyard course

The [checkpoint course test](../main/project/tests/switchyard_smoke.gd) runs the earlier controller. The terrain rectangles feed both the Godot movement collider and the C++ ragdoll solver. During play, the runner's collider stays upright and the visible joints follow a procedural pose relative to the runner's feet. Holding X passes the joints' current positions and velocities to the particle solver. Releasing X lets the runner get up within reach of a clear surface once its pelvis slows. If there is only crouching clearance, the runner gets up in a crouch.

The local reference is `pb2 decompiled/scripts/scripts/pb2_re34_fla/MainTimeline.as`. The frame rate declaration is near line 25, gravity integration is near 32193, ground and air movement are around 32812–32959, the wall kick is near 22072, and the fall and stability logic starts near 33385. Those sections provide the basis for these C++ values at a scale of 1.6 game pixels per reference unit.

| Term | Reference units at 30 Hz | Switchyard units |
| --- | ---: | ---: |
| Ground acceleration | 3.3 units/tick² | 4,752 px/s² |
| Air acceleration | 0.44 units/tick² | 633.6 px/s² |
| Gravity | 0.5 units/tick² | 720 px/s² |
| Standing jump launch | 10 units/tick upward | 480 px/s upward |
| Wall kick | 7 units/tick per axis | 336 px/s away and upward |

The course uses a 576 px/s run cap, ground braking, a 100 ms jump buffer, and a simplified wall-contact window and stand-up rule. Air input accelerates toward 144 px/s in the held direction while retaining faster momentum already moving that way. The 60 Hz standing jump measures about 164 px in the HUD. The ragdoll is a linked set of collision circles with terrain friction. Its overlapping limbs share the same small space without self-collision.

## Particle Physics Lab

The earlier C++ chamber uses the particle solver for both controlled and free motion. Its [shooting test](../main/project/tests/physics_chamber_shooting_smoke.gd) instantiates the chamber directly.

## Solver

- Each body part is a circular particle with position, previous position, radius, and inverse mass.
- Verlet-style integration advances particle positions and applies gravity.
- Distance constraints connect particles into a skeleton and are iteratively projected to their rest lengths.
- In controlled mode, damped pose springs restore the standing or crouching pose; free ragdoll mode suspends those pose forces.
- The front-facing character moves laterally without turning, for a 2D sidescroller camera.
- CU Milky's 17 playable sprite layers are reconstructed at prefab scale, offsets, sorting order, and tint, then anchored to the lab's particle rig. The CU prefab colliders are not imported; only the lab's circular particles participate in physics. Press `H` to show or hide their overlay.
- Walking acceleration, reduced air steering, jump impulse, and gravity are scaled from the PB2 reference's normal movement values using its 30 Hz tick rate and the lab's 1.6x horizontal viewport scale. Horizontal speed is bounded at the reference's 20-units-per-tick stability threshold.
- A spatial hash narrows particle-particle collision checks to nearby grid cells.
- Circle overlap correction handles particle collisions; swept top contacts and velocity projection keep particles supported by platforms.
- Mouse-aimed projectiles use swept segment tests against platforms and the physical training target to avoid tunneling. Each projectile damages and impulses the target once, then is consumed.
- Mouse drag pins a selected particle to the cursor. A right-click impulse applies distance-falloff velocity changes to nearby particles.

This is an original implementation of general particle-simulation techniques, informed by the broad behavior visible in the PB2 decompilation. It is not a port or exact reproduction of PB2's solver.

## Controls

- `A` / `D`: move the controlled character
- `Space`: jump when either foot is grounded
- `C`: toggle a crouch pose bias
- `X`: toggle free ragdoll mode (suspends player control)
- `H`: toggle circular particle/hitbox overlay
- Left mouse button: fire one projectile toward the cursor
- Middle mouse button: drag the nearest particle
- Right mouse button: apply a radial impulse
- `R`: reset the lab

The training target is a separate physics particle with 100 health. Three hits break it and disable its collider. Each impact transfers momentum to the target.
