# Codex mission — PB2 movement identification and automated calibration

Date: 2026-12-05
Target: Foxgote/agame, prototype/physics-overhaul
Reviewed baseline: 85f372b353491473297309e43e3d3e7f068e1289
Purpose: reproduce the PB2 jump -> X voluntary ragdoll -> rotate -> aim -> shoot -> momentum carry -> recovery flow in the new armed XPBD controller. Focus on this sequence, not expanding the game. This is a request to build and run a reproducible calibration workflow, not to replace the working controller.

## 1. Owner's latest correction and priorities

The owner distinguishes ordinary jump-X self-boost from weapon-assisted boost and sword boost. In PB2, jump followed by X alone already produces a useful self-boosting movement technique. The owner reports that it is absent from the new system. Treat that as the first behavior to identify, measure and reproduce. It is not synonymous with a weapon shot, the legacy blade boost variable, a jump-height change, or a generic multiplier on ragdoll toggling.

The owner likes the current base controller, including responsive movement/recovery and slight A/D-induced roll during X. Preserve these and the expressive physical movement. A natural dive should flow through the travel direction with coherent torso/hip movement and trailing or asymmetrically bending limbs, not collapse into a ball or rotate like a rigid stick. A deliberate flip should not prevent independent aiming at the end. Keep the existing one-body XPBD architecture, passive anatomy, gravity-relative design and 120 Hz target. No unrelated features or charts in reports.

Read, in order:
- docs/COPILOT_MOVEMENT_REPLAY.md (measured replay findings)
- docs/COPILOT_DIRECTIONAL_RAGDOLL_HANDOFF.md (implemented and proposed behavior)
- docs/ARMED_WALL_JUMP_PROTOTYPE.md and PHYSICS_OVERHAUL_HANDOVER.md (historical context; latest owner feedback supersedes prohibitions on A/D roll)
- main/src/overhaul/armed_control.cpp, solver.h, solver.cpp, hand_plant.cpp, armed_scene.cpp, playground_capture.cpp
- main/src/pb2_body.cpp, pb2_body.h and the legacy Clock capture code
- pb2-capture/README.md and recorder, main/tests/overhaul_check.cpp, existing smoke tests and local build scripts.

Check current HEAD, build environment, current worktree, local captures and uncommitted changes first. The earlier handoff and reported defaults may be stale. Do not reset, stash away, overwrite or discard owner work. Preserve the playable baseline; isolate calibration harness, parameter overrides and experimental behavior behind explicit switches/configurations. Do not automatically merge to master or overwrite production defaults with a numerical winner.

## 2. Delegate implementation work to Copilot; Codex owns scientific validity

The owner reports that Codex has access to their Copilot and wants to use it extensively for routine work, preserving Codex reasoning for difficult decisions. Discover the actual available local integration/CLI/agent mechanism rather than assuming a particular command. Use it only within the owner's existing permissions and environment; do not expose credentials, upload private data to new services or bypass limits. The owner considers its available capacity effectively unlimited, but actual availability, quotas and concurrency must be checked. If delegation is unavailable, proceed locally with scripts and report the limitation; do not block the whole mission.

Codex responsibilities:
- Own experiment design, physical interpretation, source/provenance checks, parameter ranges and objective definitions, decisions about whether a missing mechanism needs a new model, critical code review and final acceptance.
- Establish a frozen baseline and approve the harness contract before delegating. Specify exact files/interfaces, reproducible inputs, expected outputs, safety/invariant tests and non-goals.
- Review all agent-generated diffs and independently rerun a small representative subset. Resolve conflicting results from measurements, not by agent consensus.

Good Copilot work packages:
A. Capture parser, manifest, semantic atom mapping, unit conversion, event segmentation and input replay fixtures.
B. Native headless replay harness and configuration serialization, using the actual production solver/controller.
C. Batch runner, seed handling, parallel worker process isolation, result cache, failure classification, resumability and plain-text reports.
D. Sensitivity analysis, Sobol/Latin hypercube sampling, optimisation orchestration, held-out evaluation and ranked profile export.
E. Deterministic regression fixtures, slider/config plumbing and implementation of small, specifically approved candidate model variants.
F. Running independent experiment shards and collecting their structured results.

Give each package a narrowly bounded write scope; do not allow multiple agents to edit the same controller or harness files concurrently. Prefer isolated scratch directories/worktrees or patches for independent changes, reviewed and integrated by Codex. No recursive agent spawning, uncontrolled retries, or mass code churn. Use actual compiled simulations rather than spending model calls guessing individual slider values. Record exact commands, parameters, seeds, binary/version, capture identifiers and exit status. Stop workers on repeated systematic errors and fix the harness rather than consuming an unlimited budget on invalid trials.

## 3. Evidence before tuning: establish exactly what self-boost means

Latest available recordings on reviewed branch:
- captures/parkour-2026-12-05T05-36-18-18932-4725469.csv
- captures/parkour-2026-12-05T05-36-29-18932-15961028.csv
- captures/clock120-2026-12-04T20-17-00-22238471.csv (previously measured gesture)
- other recent clock120 and armed captures, including 20:49:31, 20:50:25 and 20:57:45. Inspect actual timestamps, inputs and provenance rather than assuming these are paired.

The two 05:36 parkour captures contain 12 jump-X sequences combined and no recorded shot/self_boost increments. They are useful precisely because they isolate ordinary movement. Prior review found no substantial airborne COM velocity discontinuity on X entry/exit; vertical acceleration is consistent with 720 px/s^2 in unobstructed portions. Some recoveries show strong opposite-direction rotation (around 10 rad/s), possibly excessive assistance; diagnose contact/control contributions, do not assume all opposite spin is a bug.

Locate the owner's newer reference recordings locally, including original Flash JSONL if available. The prior remote tree contained Clock port CSVs but no original Flash capture. Label original Flash, legacy C++ Clock port, armed and parkour recordings distinctly. Do not claim original Flash parity from the port alone. Build a manifest with scene, build revision, timestep, inputs, equipment, start state, tuning, recording provenance and whether each take is usable. If data is incomplete, report it and still proceed with valid port-based comparisons; request the smallest missing recording after useful work is delivered.

Investigate legacy Body::control, Body::pose, Body::turn, integration/constraints and root/atom authority transition. The inspected port sets pos from TOE/feet and velocity from TOE when unstable, has different atom and root velocities, and has an explicit separate blade-state boost branch. This suggests a possible source of jump-X apparent acceleration but does NOT prove that the authority transfer causes the owner's self-boost. Do not confuse pelvis velocity, root velocity, COM velocity, changing posture and the displayed character's displacement. Track each independently. Determine when X changes stability, pose drive, root ownership, ground contact, upper/lower-body roll assistance and velocity. Inspect takeoff timing and held-jump behavior. Distinguish an instantaneous event from a sustained force and from mere pose-dependent reach/apex.

Identify a repeatable jump-X effect using matched initial conditions:
- Jump without X; no shot, no sword.
- Identical jump with X, no shot, no sword.
- X timing sweep after takeoff (several delays including owner's recorded gesture).
- A, D and neutral with forward/backward aim; mirror equivalent cases.
- Hold X vs release X before landing.
- Separate later aim-and-shoot cases and sword/weapon boost cases only after no-shot effect is characterized.

Compare trajectories, initial/final velocities, gravity-corrected velocity changes, pelvis/torso motion and airborne duration. Quantify differences and uncertainty. If existing controller tuning cannot explain a genuine reference effect, propose the smallest bounded explicit gameplay assist or alternative controller model, tied to the observed timing, velocity, input and/or contact. Do not add an unconditional bonus for every X press or repeated toggle. Do not introduce a second simulated root. Never tune a new boost just to match landing position while misrepresenting the underlying motion. Model alternatives should be switchable and evaluated separately before parameter optimisation.

## 4. Fix replay validity before optimisation

Prior replay report: reference cursor sweep ~341 degrees, body turn ~303 degrees; prototype default A ~-343.7, neutral ~-90, D ~+30.5 degrees for the same gesture. Neutral input at 30/60/120 Hz sample delivery produced -219.8/-112.1/-90.0 degrees at fixed 120 Hz physics. These numbers describe the earlier replay build and conditions, not necessarily current behavior.

Resolve input timing/cursor reference issues before searching weights: use actual sample intervals, distinguish cursor motion from moving torso, preserve world cursor sample-and-hold at reduced cadence, and replay exact input edges. Do not make synthetic new cursor updates each physics tick from a held offset. Separate mouse steering and A/D acceleration so ordinary A/D doesn't reverse a deliberate mouse flip merely by selecting a different acceleration budget. Distinguish angular momentum after a gesture from active steering latch. Preserve the owner's desired A/D roll and evaluate neutral/forward/backward independently. Reproduce the existing report first or disclose why not. Fix or account for R resetting native tuning while F3 displays stale values; verify effective config from solver state after reset.

Build a fast native C++ harness against the exact production Body implementation (not a simplified surrogate). Reuse existing test/build conventions. For scene-only behavior such as firing events, input coordinate mapping or Godot integration, use a headless Godot replay fixture or a shared production function; verify native/headless equivalence before trusting native batch scores. Simulate at fixed 120 Hz initially, with 60 Hz and 30/60/120 Hz input sampling sanity cases. Reconstruct initial state and equivalent geometry from reference captures where possible, or explicitly record unavoidable mismatches. Keep different terrain scenarios separate. Native runs must be deterministic for a fixed input/config/seed or have quantified variance.

Align at events (takeoff, X down, aim gesture, shot event if relevant, X up, first impact, feet-ready), not arbitrary recording start. Compare common units using documented character-size and time conversion; avoid letting time warping hide incorrect jump duration or rotational timing. Flash has eight atoms and native tick velocities; new rig has twelve points. Use semantic joint/end-point mapping and measured torso axes, not direct point-index equality. Use actual cursor relative to body for reference gesture mapping. Preserve input intent and direction, not only path. Use a common physical scale, not per-candidate scaling.

## 5. Search parameters systematically

Implement a versioned calibration config with independently overrideable existing tunables, actual effective values in logs, bounded ranges and an explicit baseline profile. Read exact current defaults and slider ranges. Don't invent parameter names that don't map to implementation. Initially freeze gravity, masses, passive links, anatomical limits, solver timestep and ordinary grounded movement. Search limited parameter groups in stages.

Candidate parameter groups:
- Voluntary Relax retention: pelvis/hip, chest/torso, neck/head, knees, feet, free arm, weapon arm.
- Regional angular motor caps if required, independently from positional tracking.
- Positional PD gain, rate damping, aim-chain strength/bias, body-relative target-rate consistency. Avoid duplicate controllers artificially stiffening the same region.
- Mouse rotation gain, roll speed/acceleration, forward roll scale, angular steering budget and separate mouse/A-D mixing.
- Directional airborne torso lead, pelvis follow-through, leg trailing/asymmetry and bounded extension/tuck (only if implementing a justified switchable directional layer).
- Air control and X-entry assist only if no-shot reference identification supports it; vary onset/duration/strength separately.
- Prepare/recovery pose authority and damping only after airborne behavior is matched. Protect normal recovery speed and meaningful failed landings.

Do not blindly change physical masses as a substitute for active authority. If later evidence implicates mass/inertia, use a separate model comparison with controlled total mass and independent validation.

Stage A: baseline and one-at-a-time sensitivity analysis, several values around defaults. Quantify noise, interactions and inactive parameters. Use this to reduce search dimensions.
Stage B: broad bounded Sobol or Latin hypercube search, initially ~512-2048 configurations (start with smaller pilot to verify cost and correctness; scale based on measured throughput). Use log-space for positive gains spanning orders of magnitude. Reuse identical replay fixtures across candidates; cache results keyed by config/build/manifest. Parallelize independent trials within actual CPU/memory resources, avoiding oversubscription.
Stage C: refine promising feasible regions with CMA-ES or another justified derivative-free method suitable for discontinuous contact/state behavior. Separate structural model alternatives from continuous tuning. No need for a heavyweight framework if simple reproducible scripts suffice.
Stage D: validate on held-out takes/directions/timings and sampling rates, not only the reference gesture used to fit. Expand dataset if necessary. Keep entire take/session groups together to prevent train-validation leakage.
Stage E: export several diverse Pareto-good profiles (up to five) for owner playtesting with exact load/reset instructions. Do not overwrite current defaults. Record baseline vs candidates and what each improves or sacrifices.

Search budgets are provisional design choices, not compulsory if early experiments show invalid data or an absent mechanism. Never brute-force around a broken replay or use arbitrary weights to hide a structural mismatch.

## 6. Score actual movement, not a single endpoint

Use a documented multi-component objective, with normalized errors and separate per-event/per-take breakdown. Prioritize no-shot jump-X before shot-related cases:
- Displacement/velocity trajectories relative to takeoff, jump apex, airborne duration, gravity-corrected X-entry delta-v and sustained acceleration where present.
- Signed unwrapped torso rotation and angular velocity, gesture tracking, post-gesture angular momentum; do not treat wrong-sign flips as equivalent.
- Relative pelvis/chest/head positions, leg trailing/asymmetry, body extension and limb configurations. Measure shape relative to body frame separately from global orientation.
- Weapon aim tracking error during voluntary ragdoll as a visual pose/animation metric; aim acquisition should not necessarily force continued body rotation. Compare shot timing as an event; keep weapon boost separate from no-shot calibration.
- Contact timing, landing orientation, recovery duration, support eligibility and legitimate momentum retention.
- Baseline ordinary movement and wall/recovery behavior as regression constraints, not targets to sacrifice for a good flip score.

Compute meaningful distances in common units and report separate terms. Use reference repeatability to scale tolerances where available. Penalize divergence from actual desired trajectory rather than raw solver energy alone. Use robust losses for outliers with disclosed weights, never silently discard failed trials. Avoid overfitting arbitrary scoring weights: rank sensitivity/Pareto tradeoffs and keep a human playtest checkpoint.

Hard rejection criteria: nonfinite state, excessive structural stretch/constraint violations compared with baseline, persistent jitter, teleportation/tunneling, unexplained momentum generation, runaway repeated-X boost, poor grounded responsiveness, broken wall cling, or recovery that bypasses significant head-first impacts. In unobstructed flight, COM changes must match gravity plus explicit intentional assists within quantified numerical tolerance. Angular momentum changes from deliberate control are permitted and should be logged, not automatically called a solver bug. Preserve high legitimate incoming velocity; don't clamp it away to pass a score. No forced facing/automatic upright landing as an optimiser shortcut.

## 7. Deliverables and review gates

Gate 1: provenance/manifest, baseline reproducibility and no-shot jump-X evidence. Explain whether the missing effect is measurable and which source mechanisms are plausible.
Gate 2: replay validity and harness acceptance, including source equivalence, sample-rate test, actual parameter application and deterministic reproduction.
Gate 3: sensitivity results and a small pilot; expand only once objective discriminates good vs bad movement.
Gate 4: broad search/refinement, held-out scores and reproducible configs, ranked profiles for owner review.
Gate 5: interactive playtest by owner. Keep the baseline available. Do not claim success from numerical score alone.

Work through gates as far as practical in the current authorized run; leave resumable scripts and exact next command if local data/tooling blocks a gate. Codex should spend reasoning on decisions and delegate repetitive work to Copilot when available, rather than pause after every trivial task. Do not falsely claim work is running, complete or delegated if it is not.

Commit coherent isolated tooling and documentation to the prototype branch, not master. Avoid committing giant generated result dumps or disposable binaries; retain compact manifests, summaries and reproducibility instructions, plus chosen fixtures/configs where appropriate. Report exact files changed, source vs hypothesis, input data used/missing, number of trials attempted/succeeded/rejected, effective parameter ranges, baseline/validation metrics, actual tests, Copilot work packages and review status, known regressions and individual rollback steps. Plain text or compact tables only; no charts. No changes to production defaults without the owner's explicit approval after playtesting.

The objective is faithful movement and expressive physical control, not the smallest loss value at any cost.
