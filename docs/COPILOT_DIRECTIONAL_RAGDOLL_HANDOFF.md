# Copilot handoff — directional ragdoll and pose bias

Date: 2026-12-04
Branch: prototype/physics-overhaul
Reviewed baseline: b275e772e4e37f363a971c8e18b9ac9c2a6d97a9
Status: follow-up design/review notes; the owner has approved the regional Relax and mouse-sweep experiments below. Remaining proposals are not automatic authorization. Recheck current HEAD and local uncommitted work before editing.

## Owner feedback and protected baseline

The current armed XPBD controller is a good base. The owner likes its responsiveness, general recovery, and slight A/D-induced rotation during voluntary ragdoll. Do not remove these. The owner wants the movement to approach the natural flow of PB2's reference capture: a jump or dive through a window should carry the body along its travel direction, rather than look like a loose skeleton collapsing on itself while spinning. They suspect weights and directional bias need adjustment.

Previous feedback remains relevant: normal A/D air displacement is too fixed; PREPARE should allow intentional wall clinging; substantial head-first impacts should destabilize the body rather than bounce immediately into standing; PB2-style self-boosting and momentum continuity are desired. Do not implement all of these simultaneously in an unreviewable patch. Prioritize directional pose/authority in this pass and preserve current feel. The earlier ARMED_WALL_JUMP_PROTOTYPE.md section 3E prohibition of A/D rotation is superseded by the owner's latest feedback. Keep A/D rotation and mouse aim steering.

## Source observations (reviewed baseline, not guaranteed current HEAD)

- main/src/overhaul/armed_control.cpp: Body::drive_armed and Body::track_armed_pose.
- main/src/overhaul/solver.h: ArmedTuning and ArmedControl. Current defaults include air_acceleration=145, air_roll_speed=5.5, air_roll_acceleration=45, ragdoll_pose_retention=.08.
- main/src/overhaul/solver.cpp: humanoid rig masses, passive links and anatomical limits, Body::measure, Body::solve_joint, Body::step.
- main/src/overhaul/hand_plant.cpp: Body::motor_cap.
- main/project/armed/poses.json: authored Ready, Backstep, Wall brace, Drive off, Open landing, Absorb.
- main/src/pb2_body.cpp: legacy C++ PB2 port reference, specifically Body::pose, Body::turn and Body::control (inspect actual lines).
- pb2-capture/README.md: original Flash capture format, simulation timing, actor/atom mapping. Original Flash JSONL was not found in the reviewed Git branch tree. Locate owner-provided reference capture in the local checkout/workspace if present; do not pretend legacy C++ code is a measured original Flash trace. Existing captures/armed-*.csv are prototype data; captures/atoms-* and clock120-* are port/reference experiments. Identify actual provenance before comparison.

Current positional pose tracking uses one scalar authority except for weapon elbow/hand, which receive max(.57, authority). During Relax this is .08 for most points vs .57 for weapon chain. Angular motors independently give the weapon chain max(.58, authority). This may leave the torso insufficiently coordinated relative to aiming forces; the ratio alone does not prove a cause. Ragdoll currently selects PreparePose because recovering is set on relaxation, and body-relative targets follow the instantaneous hip/chest spine. A folded or noisy spine can make those targets unhelpful. Both positional PD-like tracking and XPBD angular motors act on the same body; inspect their combined effect rather than multiplying both indiscriminately.

The poser mass-centers targets, removes mean velocity correction, and in body-relative mode subtracts the angular impulse component. Preserve this momentum-aware design unless a measured bug requires a local correction. Audit target-rate calculation when rotating the body-relative frame: subtracting COM velocity alone includes global rotational velocity in the measured rate; the target-rate cap and stale targets at transitions may create internal shape damping or conflicts. Consider a consistent co-rotating frame for deformation rates, with controlled spin handled separately. Do not assume this is a proven fault.

The reference port's Body::pose biases torso/head targets by horizontal velocity and uses asymmetric airborne foot targets derived from horizontal AND vertical velocities. This is controlled-air pose behavior, scaled by stability; do not claim it directly specifies voluntary ragdoll posture. Body::control applies a head couple for aim, opposing upper/lower-body velocity changes for A/D fall input and a separate horizontal torso assist. Body::turn has nonlinear strength, position corrections and velocity blending. These are useful behavioral clues, not coefficients to transplant into XPBD. Legacy units are nominal tick units, not the prototype's units/sec.

## Proposed next iteration (small, reversible, tunable)

1. Establish a baseline first. Run the existing armed wall jump and armed freefall scenes if possible. Keep the current code path or a feature toggle for A/B comparisons. Do not rewrite the solver, replace the controller, discard uncommitted work, alter assets, modify unrelated scenes, or merge to master. No changes to global gravity, damping, mass, joint limits or passive link stiffness in the first experiment.

2. **Completed:** Introduced regional positional retention for voluntary Relax only. Current defaults are pelvis/chest .25, neck/head .20, knees .15, feet .10, free elbow/hand .08, weapon elbow/hand .57. The uniform .08 fallback remains available through the F3 profile toggle. Angular motor authority is unchanged. The defaults are provisional, not calibrated; evaluate the user's captures and playtest before further tuning.

3. Add a continuous directional airborne pose layer, not a new hardcoded animation per action. Use COM velocity projected into gravity-relative and/or body-local frames, jump/steering intent and actual spine orientation; avoid fixed world-Y assumptions and avoid forcing facing to match velocity. A fast forward dive should have modest torso lead, pelvis follow-through, trailing/asymmetric knees and feet, and free-arm response. Preserve independent aim and backward jump ability. Blend from the existing authored pose and constrain targets to reachable anatomy. Distinguish ascent, apex, descent, intentional tuck and landing preparation; cap and smooth bias, fade toward zero at low speed, handle zero gravity. Do not apply absolute velocity as a target position or manufacture translation by moving the pose center. Use consistent units and preserve COM/angular momentum in internal shape corrections. Do not over-tuck by default: the user's current complaint is collapse. Start with modest extension/leg-trailing bias and tune before more aggressive tucking.

4. Only if necessary, compare current whole-body spin field (delta-v = perp(p-COM)*spin_step) with an optional PB2-inspired upper/lower-body distributed couple. Apply mass-balanced impulses so an internal-style shape/rotation assist does not accidentally translate COM; any intentional horizontal assist must be a separate bounded input-driven term. Keep mouse rotation, A/D direction and the pleasing slight spin. Do not require angular velocity to follow a fixed target regardless of actual carried momentum, force body orientation to follow travel, or erase faster externally acquired spin. Avoid simultaneous duplicate spin assists. Preserve the current method as fallback until playtested.

5. Treat active voluntary relaxation and passive disruption as different authority profiles, not separate physical bodies. A voluntary dive retains limited coordination; a bad landing can collapse with much lower active authority. This is a proposed design direction, not permission to add a large state-machine rewrite. The current PREPARE gate, immediate recovery and head impacts remain separate work items unless needed to isolate a defect. For future work: update_wall currently explicitly rejects a.recovering; ordinary air control is small and contact-gated; head-impact handling needs actual pre-impact normal velocity/impulse rather than every head touch. Preserve ordinary recovery and wall behavior.

## Completed mouse-sweep experiment

- The owner clarified that the intended backflip input is a cursor sweep (front-right, over the top-left, then down), as in the Clock reference, rather than holding the cursor above the character.
- In `armed_control.cpp`, voluntary Relax now detects explicit cursor movement and uses its signed angular sweep rate around the body as the mouse spin target. This target is retained through the sweep so the lower arc does not reverse the requested backflip. A/D roll remains additive; the former instantaneous vertical-aim behavior remains available via the F3 toggle when no sweep is active or when sweep assist is disabled.
- Defaults: `mouse_sweep_assist=true`, `mouse_sweep_gain=.2`; F3 exposes the toggle and gain. Gain scales the sweep-rate target, which is clamped by the existing `turn_speed`.
- Evidence (capture provenance matters): Clock reference `clock120-2026-12-04T20-17-00-22238471.csv`, first x_fall interval 22.383–23.308 s, A held, cursor angle about -341 degrees and estimated body-axis turn about -299 degrees. Prototype `armed-2026-12-04T20-13-29-7728-115933892.csv`, second Relax interval 3.825–4.767 s, A held, cursor sweep about -218 degrees, body turn about -120 degrees, then floor contact before feet-ready. These are capture observations, not proof of original Flash/PB2 parity.
- The deterministic smoke test replays a 341-degree cursor sweep with A and measures about -334.6 degrees of body rotation. The full armed wall/freefall smoke suite and `overhaul_check` pass. This validates the controller path, not interactive feel; request a fresh prototype capture for the next comparison.

## Forward-facing A/D roll damping

- During relaxed airborne roll, A/D input aligned with the current facing uses a reduced roll target and acceleration; input opposite facing keeps full roll authority. Facing determines whether A or D is damped, so the behavior mirrors when the character faces the other way.
- The F3 tuning panel exposes `forward_air_roll_scale` (default `.35`, range `0`–`1`); `1` restores the previous symmetric A/D roll response. This only changes A/D-induced ragdoll roll, not grounded movement or mouse-only steering.
- `overhaul_check` verifies the reduced forward input for both facing directions and confirms backward input remains unchanged at 60 and 120 Hz.

## PB2-inspired gun self-boost

- The PB2 port applies an aim-directed boost while rising in its fall/blades state, whether or not X is held. The armed controller follows that rule for any upward, unsupported shot, even if the ray misses.
- Boost charge refills to `1.0` while standing at `12/s`; a shot uses the PB2 kick fraction (`.33` of charge) and spends `.45` of that kick. `shot_boost_speed` defaults to `180` and is adjustable from F3. Because this solver uses different velocity units, treat the default as a playtest starting point, not a parity claim.
- X now seeds its low-stiffness fall pose from the current body shape instead of snapping into Prepare. Target history is reset at the pose-frame change, preserving jump momentum and avoiding an artificial rotation kick; the reduced regional tracking weights retain only mild aim-arm structure. The solver checks X-entry momentum and rotation continuity at 60 and 120 Hz.
- Captures now include `self_boost_charge` and `self_boosts`; checkout runs save captures under the repository's `captures/` folder, with user-data storage as a fallback outside a checkout. Solver tests verify grounded shots are rejected and rising shots boost both with and without X. The armed scene smoke sequence also checks jump + X + click.

## Post-Relax wall-cling window

- Releasing X while recovery is still in progress now allows the normal wall-reach/brace checks to run. Holding X still blocks wall contact, and ordinary recovery without a preceding X release remains unchanged. The exception ends when recovery completes, X is pressed again, or a wall jump launches.
- Cling still requires the existing valid hand-and-foot brace; a wall reach alone cannot launch. A fresh jump press is buffered through a brief Reach phase and launches only once the brace is valid.
- A wall jump clears recovery and its post-X window. The short Push phase then transitions to active Air rather than falling back into Prepare; contact-triggered recovery is deferred while the push impulse is active.
- `overhaul_check` covers ordinary recovery, held X, release-to-brace, and wall-jump launch at both 60 and 120 Hz. This is solver-level coverage; interactive scene feel still needs owner playtesting.

## Reference comparison and acceptance

Read the original reference capture if available locally; use its simulation time, input transitions, actor/atom identities and native velocity units. Align comparable input sequences by takeoff, X press/release and impact rather than wall-clock times. The reference has 8 atoms vs prototype's 12; compare equivalent hip/chest, head axis, hands/feet and derived body measures, not raw particle indices or frame counts. Distinguish controlled-air, voluntary ragdoll, recovery and passive impact. Use comparable gravity/launch direction and report differences. If no original trace is available, explicitly label port-based observations and ask owner where the reference is rather than inventing results.

Existing test scenes: main/project/armed_wall_jump.tscn and main/project/armed_freefall.tscn (F6; F3 tuning, P capture). Existing captures record COM velocity/spin, pose error, motor use, particle positions/velocities, contact information, authority, phases and inputs. Prefer adding small useful diagnostics only if needed: region weights, spine vs travel angle, relative foot/hip extension, actual vs target joint angles, moment of inertia, angular momentum, per-step COM velocity changes and reason for each deliberate assist. Distinguish shape changes from actual loss of structural length; log max_stretch. No charts requested in reports.

Compare ordinary jumps in both directions with aim forward/backward, X dives with A/D and neutral input, freefall rotations, X release midair and head/feet-first landings. Acceptance: pose flows along travel, torso holds useful structure, legs respond asymmetrically without collapsing into a ball, A/D spin still enjoyable, aim still independent, no forced facing or automatic guaranteed landing, no loss of legitimate COM momentum across state changes, no extra jitter/constraint instability, normal recovery/ground movement unchanged. Self-boosting through contact and active player effort should remain possible; no unconditional toggle velocity multiplier. A freefall COM should obey gravity plus explicit external input assists, not gain unexplained energy from pose corrections.

Report what changed, why, exact tuning defaults, source evidence vs hypotheses, tests actually run, remaining uncertainties, and how to revert each change. Stop at a playable checkpoint for owner feedback. Do not claim natural movement or reference parity without actual playtesting/capture evidence.

Design principle: the body should cooperate with momentum, not merely spin while fighting to hold a pose.
