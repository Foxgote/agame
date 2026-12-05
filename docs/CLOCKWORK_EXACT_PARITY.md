# Exact Clockwork parity — replacement requirement

Owner clarification: pixel positions, trajectories, rotations, and contacts must agree tick for tick under identical input. This supersedes the behavioral-approximation objective and the v1 controller's assumptions. Do not fit slider values to conceal discrepancies.

## Why the current 12-point rig cannot satisfy this as written

Reference `pb2_body.cpp` uses eight independently integrated atoms. Four elbows/knees are derived by `Body::segments` from chord midpoint, perpendicular, side and bend_scale; they are not additional independently integrated masses. Its link table includes equality, minimum, maximum and repeated soft velocity constraints. It uses equal positional corrections about the midpoint; the chain pass stops early depending on stress. Root movement, contacts, pose corrections and velocity changes have a particular order. Its native speed is per 30 Hz unit. The current XPBD rig adds four degrees of freedom, uses mass-weighted, compliant fixed links and angular limits, reconstructs velocities, and applies a different update schedule. Matching one output while changing its transition function cannot guarantee exact equality over arbitrary inputs.

A zero-compliance equal-mass XPBD hard distance constraint has the same mathematical projection as the ordinary reference midpoint correction (for nondegenerate lengths); the reference also has a special divisor, independent velocity corrections and conditional solid compression. Reproduce them explicitly in an exact compatibility profile. Exact parity and additional nonredundant constraints acting on the same trajectory are incompatible; an extension may be independently enabled and then measured as an intentional deviation.

## First implementation checkpoint

`main/src/overhaul/clockwork_exact_projection.h` implements the exact source link table, order, predicates, per-link position and velocity corrections, stress termination, and source norm operation. It is a reusable compatibility projection in the overhaul namespace, not a claim that the entire live controller is now exact. It deliberately preserves the old numerical update, including its nonstandard branches. The original reference code is unchanged so it remains an independent oracle. No legacy state is copied into a live candidate.

`main/tests/clockwork_exact_parity_check.cpp` checks 12,288 randomized independent non-lite chain states in empty space against the actual Clockwork Body::solve, comparing each component with zero tolerance. The test also offers a separate strict full-body gate for the current v1 system. That gate compares all eight real mapped endpoint positions, velocities, seven endpoint chord orientations and support, reports the first mismatch and max errors. It is expected to fail, including initialization (different rest geometry), until the full exact profile is integrated. Chord angles are necessary but not sufficient: final parity must also compare inferred knee/elbow positions and individual segment angles against Body::segments. Neither test was run in the repository checkout by the author; there is no network access from the native compiler environment to clone the connected repo. Run the tests locally before interpreting results.

```sh
g++ -std=c++17 -O2 -I main/src main/tests/clockwork_exact_parity_check.cpp main/src/pb2_body.cpp main/src/overhaul/solver.cpp main/src/overhaul/terrain.cpp main/src/overhaul/hand_plant.cpp main/src/overhaul/armed_control.cpp -o clockwork_exact_parity_check
./clockwork_exact_parity_check
./clockwork_exact_parity_check --full
```

Or build CMake target `clockwork_exact_parity_check`. Default tests the new kernel. --full checks the actual current v1 candidate; it is an intentionally strict failing gate, not proof of parity.

## Required completion order

1. Define an exact compatibility rig with the same eight independent endpoints, initial conditions, radii and native velocities. Derive the four rendered joints using the same bend equations and terrain bend fit. Expose the usual 12 rendered points without introducing four extra independently simulated masses in this profile. Use exact source math and unit conversion (including hypot and operation order), not modified dimensions.
2. Integrate the compatibility projection in the solver using a source-matched schedule: integrate -> chain solve -> connector/bend contact -> control/root/pose -> final constrained atom motion and bend fit. Track reference root, stability, sit, phase, takeoff timer and per-atom stored positions where needed as explicit controller state. A root state is required for the exact controlled phase; it must not be an independently simulated second body that teleports an already-solved body. Reference-native state is authoritative within this profile.
3. Port exact terrain/contact, controlled movement, TurnBone nonlinear updates, jump timing, aim, X entry, head and upper/lower roll, recovery and carry (including the reference's 1.25 displacement factor and velocity semantics). The v1 one-time 1.25 velocity multiplier is NOT the same update and must not be used to claim parity. Preserve separate weapon and sword paths. Add stage-by-stage differential tests so errors are located at the first substep, not fitted after landing.
4. Drive Clockwork and candidate with identical world cursor, input edges, scene solids, initial state, physics frequency, lite setting, and update order. In paired scenes disable independent mouse coordinate differences and compare actual physics state, not smoothed render positions. Also test render parity at identical interpolation fraction and camera transform; the candidate's visual art dimensions may need a separate render equivalence profile.
5. Full zero-tolerance test for freefall, ground, jump, jump-X, aim-only, X release, collisions and repeated inputs. Compare endpoints, derived joints, segment rotations, root state, contacts, stability, velocities and per-stage state. No reference position copying after solve, fake parity telemetry, error tolerance inflation or parameter fitting. If bitwise identity is affected by platform math, disclose measured floating-point differences separately rather than passing a pixel threshold silently.
6. Only after exact compatibility is established, introduce independent masses/joints, arbitrary gravity, improved collision and extensible constraints as isolated changes. Preserve the exact reference mode as a regression oracle. If a new feature changes the trajectory, that is an intentional departure, not exact parity.

This checkpoint keeps the current experimental scenes intact; it does not yet recreate the full Clockwork movement inside the new solver.
