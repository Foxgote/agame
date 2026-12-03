# Flash physics recorder

From the repository root, launch the local copy of PB2 with the recorder attached.

```powershell
.\pb2-capture\run.ps1
```

The launcher uses the cached game at `%APPDATA%\data.pb2modlauncher\data\pb2_re34.swf`. Pass `-PB2SwfPath "C:\path\to\game.swf"` to select another local PB2 MainTimeline build, or `-PlayerPath` to select another projector. The verified setup uses PB2 1.59, Flash Player 35, Python 3, Java and Adobe Animate 2023's bundled compiler. Use `-BuildOnly` to generate the playable movie without opening a window.

The old launcher hosted the game over HTTP in a child loader, changed its update flags and redirected map requests. PB2 reads stage loading progress and uses its movie URL during initialization. The new launcher builds a separate local movie in `bin/pb2-offline-capture.swf` with PB2 as its document class. It adds a recorder symbol to the first frame and preserves the game's original ActionScript and offline campaign loader. Flash may create separate campaign progress for this movie path.

## Record a take

1. Click through PB2's intro. At the main menu or difficulty screen, click **Switchyard** in the recorder bar or press **F7**, then choose **Normal** for the comparison. The shortcut also works when the bar is hidden. Both games read the same room and spawn coordinates.
2. Once you can play, click **Record**. **F8** hides or restores the recorder bar.
3. Click **Stop**, then **Save JSONL**. Saving opens the projector's native file picker. Cancelling keeps the take in memory for another save attempt. Leaving the map, reaching 18,000 frames or reaching 64 MiB stops sampling.

The recorder stores data locally in memory until saved. Switchyard selects Low physics and starts the player unarmed. The original Ray Gun C-01y sits on the floor just right of spawn. The CS-BNG sits on the first step. Both pickups use upgrade 3. Use slot 9 for the ray gun or 7 for the BNG after pickup. Choose Normal for comparison with the Godot Ray Gun Range. Its CSV records each atom's blood amount, the four region-break flags and the weapon setting. Flash JSONL records the same blood and region state plus the equipped gun's pellet power and count.

## Read a capture

Each line is a JSON object. The session identifies the build, map, start clock and sample phase. The terrain record contains the starting world-space rectangles and materials. Each frame contains the following data.

- `player_id` identifies the controlled entry in `actors`. Each actor has a team, root pose and velocity, health, four limb health pools, grounded and crouch state, stability, facing, aim, movement intent, fire state, equipped gun index, last hit fields and all eight named atoms.
- Each atom contains its original ID, coordinates, previous coordinates, native velocity, radius, simulation status and PB2 contact flag. Native velocity is in game units per nominal step. The simulation step can vary between rendered frames.
- `projectiles` contains the visible projectile slots with owner, path, speed, class, power and PB2's last-hit fields. `ended_projectiles` contains the final state of previously visible slots on disappearance. These are frame snapshots. A projectile created and consumed entirely between samples can escape observation.
- `timing` includes the stage frame rate, measured frame interval, both PB2 speed factors, simulation time, running state, effective `lite_physics` setting and `lite_phase`. The overlay samples at Flash's exit-frame event. Use simulation time to identify frames on which physics advanced.
- Keyboard and mouse transitions have separate timestamped records. The resolved movement actions and world-space aim live on each actor. Screen-space mouse coordinates live on the input record.

## Check on the original projector

```powershell
python pb2-capture/test_projector.py --samples pb2-capture/bin/samples
```

The regression test builds a separate instrumented movie, enters two embedded campaign maps and the shared Switchyard room in Flash Player, then checks actor IDs, all eight atoms, enemy teams and advancing simulation time. In Switchyard it also compares a one-frame jump with a held jump. The checks read the recorder's serialized frame data. The optional samples directory gets the first and last frame from each take, plus the full small jump trajectory in `[frame, GSPEED2, root_y, root_vy, grounded, move_y, weapon]` order.
