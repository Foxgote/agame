# Clockwork XPBD v1 — fresh controller experiment

Base: eaf64afa592cc1e214871f0398c36e85b3bec57a, prototype/physics-overhaul.
Goal: recreate Clockwork movement on one authoritative articulated XPBD body. This is working source code for a first isolated controller pass, not a tuning brief or a claim of finished parity. Existing Parkour, Clockwork, exact-root parity scene and tests are retained.

## Why a new policy

The pushed parity stress test explicitly sets relax=false, compares Clockwork root to Parkour hip and uses zero position/velocity tolerances. The old solver then translates the whole solved body and changes every velocity to match a separately integrated Clockwork root, and overwrites support. It can pass root parity without matching actual ragdoll, and the correction occurs after terrain resolution. In the old special Relax integration branch, position is advanced before gravity is added to velocity, and reconstruction subsequently overwrites that gravity change in unobstructed flight.

The new mode never uses either branch. The XPBD body is the only physical authority. Its actual velocity, support, particles, CCD and passive anatomical constraints remain the source of truth. Derived root values are diagnostics only. No automatic selection based on the number or orientation of surfaces.

## Implemented

- Source-derived 30 Hz fractional Clockwork ground brake/drive, air steering and jump command, converted to physical units and evaluated against the actual body. Procedural leg targets respond to both velocity components, and chest/head targets respond to movement and aim, based on Body::pose.
- A single endpoint velocity servo derived from the nonlinear TurnBone position gain, with mass-balanced internal shape corrections. This is a solver-compatible adaptation, not a direct copy of position teleportation. Active angular motors are disabled for this policy; passive limits still solve. Twelve particles and actual knee/elbow joints are retained.
- Relax disengages body posture instead of preserving a frozen pose or using a global angular-velocity target. Both arms continue aim tracking. The original head couple and opposing upper/lower A/D velocity changes are adapted to unequal masses; the source chest horizontal input is logged separately as deliberate external drive.
- Optional Low carry experiment: the reference Clock port integrates unstable atoms with a 1.25 displacement factor at fractional ticks. In a solver whose stored velocity is actual travel velocity, apply a single entry conversion and scale gravity consistently during the relaxed flight. Rearm only when supported in controlled mode. No repeated X-toggle boost. The new scene enables this trial; turn it off in F3 to isolate source limb control. This source observation is not proof of original Flash self-boost or a claim that the multiplier alone is the desired technique.
- Head impact records incoming speed; forceful head/neck impacts interrupt full control. Recovery is support-gated and does not snap the body upright in midair. Weapon boost experiment is disabled in this new movement policy so ordinary X behavior can be isolated; the existing fire/aim presentation and legacy controller are unchanged.
- Independent plain/paired scenes, opt-in policy, telemetry for carry, command and limb delta-v. The new scene only exposes relevant F3 controls.

## Run

Rebuild the existing Godot C++ extension using the project's current CMake workflow. Open main/project/clockwork_xpbd_plains.tscn (new controller alone) or main/project/paired_clockwork_xpbd.tscn (Clockwork vs new XPBD) and F6. R resets; X is Relax; F3 exposes jump/ground/air input scales and Low carry trial. Existing scenes continue to use the old controller.

Native check from repository root (Linux/MinGW; use the equivalent executable path on Windows):
```sh
g++ -std=c++17 -O2 -I main/src main/tests/clockwork_xpbd_check.cpp main/src/pb2_body.cpp main/src/overhaul/solver.cpp main/src/overhaul/terrain.cpp main/src/overhaul/hand_plant.cpp main/src/overhaul/armed_control.cpp -o clockwork_xpbd_check
./clockwork_xpbd_check
```
Or build CMake target clockwork_xpbd_check. The check asserts ballistic COM behavior, one-time carry, and no repeated-X velocity exploit. It also prints direct reference comparisons for no-X/X with left, neutral, right input and carry on/off. The comparison numbers are not acceptance thresholds. Do not advertise parity until they and actual playtesting support it.

## Limits and next work

This is the first new controller, not a completed recreation. No Godot runtime/build is available in the author's environment, so integration and actual feel are unverified. The native check is provided for execution in the real checkout. The reference's two-sample takeoff extension, full root swept support behavior, legacy collision response and recovery kicks are not yet translated. New policy is initially scoped to the Plains comparison; wall/plant, slope-specific interactions, sword/shot-assisted movement, authored poses and full course integration need explicit later work. Zero-gravity uses a defined screen-relative aim frame and no floor classification. Actual incoming momentum, constraints and support remain authoritative. Old controller remains available on its original branch and scenes.

Do not optimise hundreds of sliders first. Compare the source-law controller against Clockwork for controlled jump, then jump-X without shooting, then aim redirection. Check actual hip, COM, relative limb shape and angular motion independently, using matching event timing. Measure the carry trial against a no-carry case and the real reference trace; retain, change or remove it based on evidence. Correct model differences before fitting coefficients.
