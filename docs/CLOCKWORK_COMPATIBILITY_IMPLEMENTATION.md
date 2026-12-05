# Clockwork exact compatibility profile

Supersedes the approximate v1 experiment for the two Clockwork XPBD scenes. The existing general twelve-particle XPBD profile and historical parity scenes remain available.

The new Overhaul Body mode owns an eight-endpoint reference-ordered simulation; it does not call the legacy pb2::Body or run a second XPBD solve and translate it to the reference. The original implementation is mechanically ported into the separate overhaul::clockwork_compat namespace and the chain stage uses the exact equal-weight, zero-compliance projection previously implemented in clockwork_exact_projection.h. The remaining reference collision, root/control, aim, posture and recovery equations and order are retained. Four knee/elbow positions are derived using the exact source segment geometry, then exposed through the new renderer's existing twelve-point interface. The native eight-point state, not the rendered view, owns dynamics. This is a compatibility policy in the new framework, not a claim that arbitrary extra active XPBD constraints can leave the old trajectory unchanged.

The fixed room is the actual Clockwork Plains XML, including the two NPCs and the actual player root spawn. Both views use the same world-space cursor and physics tick. The exact profile is fixed at 120 Hz with downward reference gravity. No arbitrary gravity, editable masses or independent elbow/knee dynamics in this profile. Those are later explicit extensions with expected deviations. The current Milky renderer has different sprite dimensions from the reference renderer; identical physical endpoints/segment rotations do not guarantee identical RGBA pixels.

Fire handling in this checkpoint includes slot-one pistol's trigger, cooldown, aim posture and movement-side recoil; projectile impacts, damage and other weapon slots are not recreated in this profile. The native parity gate deliberately uses no firing. It compares independent original pb2::Body states to the actual new Overhaul Body for all three actors, every endpoint, native velocity, stored position, segment, controller and contact state, including high drop, repeated jumps/X, rotations and 20,000 randomized ticks. A separate Godot scene smoke test compares the published values on the actual pair.

## Run

Pull prototype/physics-overhaul and rebuild the existing extension. Open `main/project/paired_clockwork_xpbd.tscn` and F6 (left original, right exact new profile). Standalone scene: `main/project/clockwork_xpbd_plains.tscn`.

Native check:
```sh
g++ -std=c++17 -O2 -I main/src main/tests/clockwork_compat_check.cpp main/src/pb2_body.cpp main/src/overhaul/solver.cpp main/src/overhaul/terrain.cpp main/src/overhaul/hand_plant.cpp main/src/overhaul/armed_control.cpp -o clockwork_compat_check
./clockwork_compat_check
```

CMake target: clockwork_compat_check. Godot smoke: `--headless --path main/project --script res://tests/paired_clockwork_exact_smoke.gd`. Do not loosen tolerances on mismatch. Investigate exact first differing stage; no post-solve correction or copying reference outputs.

This source port and the tests were committed through the repository connector; native compilation and Godot execution have not been verified in the author's environment. Treat parity as an objective until the tests actually pass.
