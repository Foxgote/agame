# Genuine XPBD parity candidate

The owner's requirement is identical observed movement in a side-by-side comparison, NOT running Clockwork twice. The old compatibility port is now archived in paired_clockwork_exact.tscn; it is NOT the candidate in paired_clockwork_xpbd.tscn. The historical paired_plains.tscn is unchanged as a historical test.

New mode uses 12 real positive-mass particles, source-sized rest geometry, ordinary XPBD distance and anatomical angle constraints, actual terrain sweeps and reconstructed velocities. A relative vector constraint uses gradients +I/-I and the accumulated XPBD lambda. Its compliance factor is derived from the desired per-step response k: alpha=w(1-k)/k, with k=1-(1-reference_weight)^(30 dt response_scale). Relative velocity damping is a mass-balanced impulse. The active posture is procedural; Relax removes torso/leg tracking and preserves arm aim. The body receives a generalized angular/linear impulse matching the desired reference-style endpoint impulse on its own mass/inertia. There is no angular velocity setpoint, target trajectory from the reference, second simulated root, or post-solve correction. All contacts are candidate contacts.

Contact response uses pre-impact speed, restitution and tangential braking independently of position correction. The new rig still differs from Clockwork physically; e.g. real knees/elbows collide where the reference inferred them. Carry and takeoff conversion are explicit hypotheses derived from reference travel. They require differential measurement, and coefficients are starting values, NOT fitted results. Firing/weapon impacts are outside this movement checkpoint; the paired input records the trigger but candidate shooting dynamics are not matched.

Open main/project/paired_clockwork_xpbd.tscn after rebuilding. Both views use the same Milky renderer, camera transform, cursor and input. Only the left renderer reads reference atoms; candidate rendering uses solved physical points. The live readout and CSV compare actual 12 mapped positions and link angles (including derived left knee/elbow vs real right knee/elbow). A solver step counter and profile flag expose bypasses.

Native differential test:
```sh
g++ -std=c++17 -O2 -I main/src main/tests/clockwork_physical_check.cpp main/src/pb2_body.cpp main/src/overhaul/solver.cpp main/src/overhaul/terrain.cpp main/src/overhaul/hand_plant.cpp main/src/overhaul/armed_control.cpp -o clockwork_physical_check
./clockwork_physical_check
./clockwork_physical_check --gate
python calibration/fit_physical_parity.py ./clockwork_physical_check
```
CMake target clockwork_physical_check. The measurement mode logs independent high-drop, rotating drop, stationary jump, moving jump and two jump-X sequences; the strict gate fails unless every point and segment is within 1 px and 1 degree. This is a provisional visual tolerance, not exact equality. Offline bounded coefficient fitting uses only native test measurements and a separate held-out set; it writes a report, not source defaults. No reference poses ever feed the candidate during play.

Known limitations: source port and general XPBD still differ in geometry of terrain corner contacts, actor interactions, support logic and time integration. The candidate is not proven to meet the visual target, and the native compiler cannot fetch this connected repository from the authoring environment. Build/run on the local checkout before claiming parity. Do not replace the solver with the compatibility path to pass a test.
