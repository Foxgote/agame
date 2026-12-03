# Sprite requests

**First delivery: two rough, transparent poses.** Open `pose-template.psd` and make a copy for each pose. The top layer is yours to draw on. Hide both guide layers for each PNG export. Keep the full 192 × 192 canvas.

| Filename | What to draw | What we want to see |
|---|---|---|
| `coffee-front.png` | Facing the camera with a cup in hand, just before a sip. | The fingers read around the cup and we can see where it will meet the mouth. |
| `ready-side.png` | Facing right, standing ready with the hands forward. | The pelvis lines up with the guide and the stance reads at gameplay size. |

Put the two PNGs in this folder. Keep your layered PSDs if you like. On a separate guide layer or marked-up copy, indicate the grip, mouth and palm if the attachment point would be hard to guess. Choose the silhouette, palette and level of detail yourself. Rough drawings are enough to review alignment. The turn frames and single hand-plant frame come after that review.

**Template coordinates.** The top left is (0, 0). The pelvis is (96, 106), and the separate controller root near floor level is (96, 162). Both are marked. The side overlay comes from the actual eight atoms and eleven segment centerlines of the 120 Hz clock scene at tick 240, standing with weapon 1 and aiming right. The trial scale is 1.673 image pixels per world unit, roughly 128 pixels tall including the atom radii. Use the side rig to register the pelvis and scale for the frontal drawing.

**Preview example.** In the rig builder, open `side-placeholder.rig.json`. It contains a transparent registration drawing attached to a single pinned pelvis point. The placeholder was imported, saved and reopened in Godot with identical RGBA pixels.
