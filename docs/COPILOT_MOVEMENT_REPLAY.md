# Replay the player's backflip gesture

Run this small experiment against the current local build of `prototype/physics-overhaul`. The question is whether a player can finish a deliberate backflip with the mouse and then aim the gun at a target without continuing to drive the rotation. Keep the current gameplay, captures and smoke-test expectations intact.

1. Use `main/project/armed_freefall.tscn` with built-in poses, its default tuning and a fixed 120 Hz physics clock. Start each case from the same reset. Base the driver on `freefall_scene()` in `main/project/tests/armed_wall_smoke.gd`. A disposable driver and plain-text results can go under `main/build/`.
2. Take the actual time-varying cursor gesture from the first airborne X interval in `captures/clock120-2026-12-04T20-17-00-22238471.csv` (about 22.38–23.31 s). Use actor 0 once per tick, relative to its body, and map that vector onto the prototype chest. Keep the original tick timestamps, direction changes and pauses. Identify this as the Clock port reference.
3. Replay it with A, neutral and D, first with default roll, then with only `air_roll_speed` set to zero. Report the signed, unwrapped torso turn at gesture end and again after 250 ms of holding the final aim direction with X still down. Keep the simulation clock and cursor path identical. Use a fresh baseline for every case.
4. Repeat just the neutral-key case with cursor samples delivered at 30, 60 and 120 Hz while simulating at 120 Hz. Hold the last sampled world cursor between updates. Record sign errors and the first tick they occur. A render FPS limit by itself does not change the recorded input cadence.
5. Report the precise input, results in degrees, and whether any case reverses or keeps accelerating after the gesture. Relate the result to the mouse sweep latch, the per-tick angle filter and the A/D acceleration selector in `Body::drive_armed`. Distinguish remaining angular momentum from active steering. Do not fit constants from a single gesture. Return the results before proposing gameplay changes.

On this checkout the Godot console is at `C:/Users/Forest/Desktop/Tools/Godot/Godot_v4.6.1-stable_win64_console.exe`. Run from the worktree root with `--headless --path main/project --script <absolute driver path>`.

## Reviewed results, December 4

These measurements use the local development build and its default tuning, including the uncommitted gun boost and X-entry changes. The reference gesture spans actor 0, ticks 2686–2797. Its cursor goes 341° backward relative to the `body` atom. The original player held A and the axis from the toe to the body turned 303° backward. The armed rig measures torso orientation from the hip and chest. Replaying the gesture with other keys is a controlled experiment in the armed freefall scene.

| Direction held | Body turn with default roll | Body turn with roll speed set to zero |
| --- | ---: | ---: |
| A | −343.7° | −90.1° |
| Neither | −90.0° | −90.0° |
| D | +30.5° | −77.8° |

The same gesture can change sign when the player steers toward a target with D. Zero roll speed still allows the key to select a different *mouse acceleration*. The current controller adds key-driven roll to the mouse target and uses the key direction to set the acceleration limit for their combined result. [Armed controller](../main/src/overhaul/armed_control.cpp)

With both keys up and physics fixed at 120 Hz, feeding cursor positions at **30, 60 and 120 Hz** produced **−219.8°, −112.1° and −90.0°** respectively. The controller divides the angle on a new cursor sample by one physics tick, even when input samples are several ticks apart. Work on this first. Estimate the angular speed from the time between pointer samples and separate deliberate pointer motion from the motion of the falling body. A player should be able to repeat a gesture at different render rates before tuning the strength of that gesture.

Two corrections matter when reproducing this. The Clock CSV's `root_x/root_y` is 22–56 px away from the body atom during this interval. Use `x/y` on the `body` row. At reduced input cadence, hold the last **world** cursor between updates. Adding a stored offset to the moving chest every physics tick manufactures fresh cursor input. During the final hold the sweep target can stay latched while X remains down. An extra paired run disabling rotational acceleration only during the hold gave 85.9° of further backward turn with A versus 85.6° with assistance, consistent with momentum carrying most of that particular follow-through.

### Wall jump and reset checks

- In the existing wall jump sequence, aiming down at the dummy and firing at tick 8 after takeoff gave **123 ticks to contact and 329.5° of turn** with the 51-tick X setting. Firing the same shot with its boost strength set to zero gave **139 ticks and 362.0°**. Both hit the dummy. With the boost enabled, the 60-tick X setting gave 354.8° and walking returned one tick after contact. The native suite passed. The armed scene suite still flags its 51-tick full-turn expectation.
- In the earlier 20:57 armed capture, five of eight shots incremented the boost counter. All five produced a gravity-corrected velocity change of about 119 px/s over the shot tick. One changed spin from −4.42 to −4.40 rad/s, so the character was already turning quickly before that shot. That capture predates the change enabling rising shots with X released. [Armed playtest capture](../captures/armed-2026-12-04T20-57-45-39744-48096645.csv)
- Pressing **R** restores the native tuning defaults while the F3 sliders keep their displayed values. Setting roll speed to zero produced −91.2° in the synthetic A + sweep test. Resetting after setting the slider produced −335.0°, the default response. Apply F3 changes **after** resetting when comparing runs. [Body reset](../main/src/overhaul/solver.cpp) · [Tuning panel](../main/project/armed/wall_room.gd)

The reviewed replay driver is available locally at `main/build/codex_reviewed_movement.gd`. Use `main/build/codex_paired_feel_probe.gd` for the wall-jump pairs. Both run headless with the command above. The numeric comparisons describe the controller in these replay conditions. The final choice of how much a steering key should influence a deliberate flip is a playtest decision.
