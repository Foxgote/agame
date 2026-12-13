# Moving Anchor physics handoff

**Use Moving Anchor as the player-movement reference for the official project.** The playable baseline is the right-hand character in `paired_anchor_playtest.tscn`. The left side runs the Clockwork reference with the same input and world-space aim. The December 11 Parallel Battle DLL is a later experiment in simulating crowds. Sketch Body and Pose Factory are separate experiments in proportions and authored poses.

## Open the build

Extract `moving-anchor-win64.zip` into its own directory and open **`reference/project.godot`** in Godot **4.6.1 for Windows x64**. Press **F5**. In the original workspace, the same player build is in `prototypes/agame-anchor-playtest`. The archive includes the installed DLL, native source, Godot C++ bindings, scene tuning, two recordings, and replay tests. [Download the handoff archive](../handoff/moving-anchor-win64.zip).

| Input | In the paired playtest |
|---|---|
| A / D, Space, S | Move, jump, crouch |
| Mouse, X | Aim, release into ragdoll |
| 0 / 1, left mouse | Equip blades or pistol, use the equipped weapon |
| R, P | Reset both bodies, start or finish a paired CSV in `reference/captures` |

## What gives the player its feel

The player has 12 physical points. In frame order they are hip, chest, neck, head, free knee, free foot, lead knee, lead foot, free elbow, free hand, weapon elbow, and weapon hand. The solver sweeps the body against terrain, enforces link lengths and joint limits, applies pose constraints, and reconstructs velocity after contact. The renderer can read every solved point. This lets new artwork follow the same motion.

The native clock defaults to **120 Hz**. `OverhaulPlayground::advance` accumulates elapsed time, takes up to eight fixed steps per call, and records excess time in `dropped_seconds`. The controller still converts several PB2 responses using `dt * 30`. Changing either clock changes carry, braking, and rotation.

On takeoff, a short-lived moving target guides the upper body. X releases that guidance and the body carries its velocity into the tumble. The active scene applies a jump-speed setting of **232.158203125**, an anchor lead of **28**, a peak at **0.124 s**, and an end at **0.25 s**. It also sets weapon-specific values and reapplies jump speed on reset. The complete profile is in `reference/armed/paired_anchor_playtest.gd`.

**One design decision remains open.** The current controller gives A/D a roll impulse while X is held. In `native/src/overhaul/anchor_trial.inl`, find `const Vec roll=` inside `if(in.relax)`. The same block applies a separate aim-driven impulse to the head and neck. The requested official controls give A/D translation and minor air correction, with the mouse controlling voluntary rotation. Keep the saved baseline available when changing this block. Its X+D ground-roll measurements capture the old behavior.

## Where to connect the official project

| Boundary | Starting point in the archive |
|---|---|
| Rig, constraints and collision | `native/src/overhaul/solver.h`, `solver.cpp`, and `terrain.cpp`. These own the points, contact response, joint limits, and step order. |
| Player movement | `native/src/overhaul/anchor_trial.cpp` includes `anchor_trial.inl`. The latter contains takeoff, relax, recovery, step-up, and physical pose targets. |
| Input and terrain | `playground_node.cpp` and `armed_scene.cpp` in the same directory expose `set_cursor`, `advance`, `install_armed_course`, and `armed_frame` to Godot. Terrain uses endpoint pairs in world pixels and one braceable flag per segment. |
| Drawing and pose authoring | `reference/armed/milky_view.gd` draws the character. `reference/armed/poses.json` and `reference/rig_builder` are authoring references. The Moving Anchor movement profile has its own procedural pose targets. |

For the first official scene, use one body on a flat floor. Enable armed mode, select the `clockwork_physical` profile, apply the playtest tuning, and feed world-space aim and movement from one update loop. Read `armed_frame().physical` for the visible rig. Check that `clockwork_physical` is true, `clockwork_exact` is false, and `physical_solver_steps` advances. The paired cameras, comparison body, and CSV writer can stay in the reference project.

The prototype passes tuning through process-wide Windows environment variables. When supporting multiple body types, move those values into per-controller data. A small first terrain test is the reported **slope-to-flat jump gap**. Run over a crest and tap jump on successive ticks around the transition. Record the support flag, normal, jump input and first upward velocity alongside the feet. The archived flat-floor replays leave that case unverified. Wall jumps, alternate body shapes and combat impacts also need their own official-scene checks.

## Verify a port

From the extracted directory, run the following with the Godot 4.6.1 console executable on your machine.

```powershell
.\verify.ps1 -Godot 'C:\path\to\Godot_v4.6.1-stable_win64_console.exe'
```

The jump replay feeds the same recorded inputs to both loadouts. Rise is measured at the **chest**. Contact tick is counted from the jump edge using the test's foot-height threshold. The air-to-slide row measures horizontal displacement at tick offset 47 from detected contact in a separate scripted maneuver.

| Candidate measurement | Pistol | Blades |
|---|---:|---:|
| Chest rise in the jump/X recording | 219.73 px | 198.26 px |
| Contact tick in that recording | 233 | 222 |
| Air-to-slide travel at offset 47 | 175.24 px | 204.28 px |

These values reproduced with the installed DLL and a clean Release build from the packaged source on Windows. The ground-roll test also checks both movement directions, knee depth, and knee bend direction. The tests establish a repeatable player baseline for these inputs. PB2 parity across the whole game remains unmeasured.

## Rebuild and provenance

The archive includes the bindings and source needed to rebuild offline with CMake, Python 3 and Visual Studio 2022 C++ Build Tools. From the extracted directory run

```powershell
cmake -S native -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target agame_ext_anchor_ground_x --parallel 4
```

The output is `build/Release/agame_ext_anchor_ground_x.dll`. To test it, make a second extraction, replace `reference/bin/agame_ext_anchor_ground_x.dll` in that copy, and run its `verify.ps1`.

The overhaul checkout was at `8fc80c263f8d57c749eb54440402f95a7e4e982f` with local edits. Three native build inputs came from the build directory whose output matched the installed player DLL byte for byte: `anchor_trial.cpp`, `anchor_trial.inl`, and `solver.cpp`. The archive preserves them alongside the local supporting source. **Installed DLL SHA-256** is `e12b2af88072c989fc71b8bb3586a9c0dc64901b3e27fab37791636443a0f591`.
