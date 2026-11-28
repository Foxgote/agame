# Build your first articulated rig

Open `res://rig_builder/rig_builder.tscn` in the Godot project and press **F6**. If you have just checked out the project, build the C++ extension using the commands in [the project README](../main/README.md). Switchyard and the builder run as separate scenes.

## Feel what mass does

1. The example opens with three atoms. The square inside the shoulder marks it as **pinned**. Click **Simulate** and let gravity swing the hand beneath it.
2. Hold **Space**. The arrow at the hand lights up. Its force pulls the hand up and right. Release the key and gravity swings the arm back. You can also drag a free atom during the preview.
3. Click **Stop**. Select **Hand** in the part list and change **Mass** from 1.5 to 3. Simulate again and hold Space. The same push now produces half the hand's acceleration from that force. The connected arm also responds to gravity and tension at the elbow.
4. Stop, select **Lift hand**, and set **Force X** to zero. Now the push points straight up. Try **Sine wave** at 0.5 cycles per second. The force completes a push in one direction and a pull in the other every two seconds.

## Feel what a capsule does

Open the example arm, turn on **Test rail**, and press **Simulate**. Gravity swings the forearm onto the small round rail. Both joint circles can hang clear while the middle of the forearm bears the weight. Press **Stop**, select **Forearm**, set **Collision** to **None**, and simulate again. Watch the forearm swing through the same spot.

**Rest length** and **Stiffness** belong to the distance constraint. **Collision → Capsule** gives the segment thickness along its full length for contact with the floor and test rail. **Radius (px)** is the distance from the segment's centerline to its surface. A radius of 8 makes a limb 16 pixels thick. **Rig overlay** draws its outline independently of the artwork.

## Build something of your own

| To do this | In the builder |
| --- | --- |
| Start a blank character | Choose **File → New rig**. Place an atom for a shoulder, elbow and hand. Use **Select** to rename the atoms and pin the shoulder in the Inspector. |
| Make a limb | Choose **Segment**, click the shoulder, then the elbow. Repeat from elbow to hand. Two segments sharing one atom form a free hinge. |
| Give a limb collision thickness | Select its segment, choose **Collision → Capsule**, and adjust **Radius (px)**. The example arm and crawler limbs have capsules. New links and the crawler's internal braces start with **None**. |
| Make a torso | Place three atoms in a triangle and connect all three sides. The diagonal brace keeps the torso from folding. The crawler example uses this structure. |
| Add a force | Choose **Force** and drag from an atom. A longer drag makes a stronger push. Edit X and Y numerically in the Inspector. Multiple forces on one atom add together. |
| Make the force follow a limb | Select the force and choose a segment under **Direction relative to**. Its positive X runs from the segment's first atom to its second. Positive Y is 90° clockwise from that direction. The arrow turns with the limb. |
| Pick a control | Choose **While key is held**, click the key button, then press your chosen key. For passive effects use **Always active** or **Sine wave**. |
| Attach art | Select an atom or segment and click **Attach PNG**. Atom art stays centered on the joint. Segment art rotates with its endpoints and fits the distance between them. Prepare limb art pointing down, or use **Angle** to align it. Offsets are in local pixels. **Rig overlay** shows or hides the guides. |
| Adjust the starting pose | In **Select**, drag an atom. Attached segments take their rest lengths from the new pose. Set a different **Rest length** afterward to preload a segment. Preview motion is temporary. |
| Save the creature | Choose **File → Save**. The JSON contains the graph and the attached PNGs. You can move the file to another machine and open it in the builder. |

Use the wheel to zoom around the pointer, middle-drag to pan, and **Fit** to find the rig again. **Ctrl+Z** undoes an edit, including deleting an atom and all of its connections.

## Follow one tick in C++

The preview runs at 120 fixed steps per second. The example's `Lift hand` entry names the target atom, the input key and the force vector. The authoring script resolves those names to simulation indices and calls `RigSimulation::apply_force`. The function adds the vector to that atom's force for the current step. [Force definitions and sampling](../main/project/rig_builder/rig_document.gd)

In `RigSimulation::step`, each free atom first moves according to its previous displacement, gravity and applied force. **Acceleration from a force equals force divided by mass.** For example, a horizontal force of 1,200 on a free atom of mass 2 produces 600 pixels/s² of horizontal acceleration. Gravity is already an acceleration, so changing the mass of an isolated atom preserves its fall rate. [C++ solver](../main/src/rig_simulation.cpp)

The solver then checks every segment. Suppose its ends are 44 pixels apart and its rest length is 40. A stiffness of 1 requests a four-pixel correction. With two equal masses, each moves two pixels toward the other. With one end pinned, the free end moves all four. The solver makes eight passes so a correction can propagate through several connected limbs. Radius determines where an atom touches the preview floor.

### Try writing one force

In C++ code that owns a `RigSimulation`, you can apply your own rule immediately before each `step`. For example, this spring pulls a hand toward a target you can move around. Replace `hand_index` with the index returned by `add_atom`. The target and hand position are both in world pixels.

```cpp
Vector2 hand = simulation->get_positions()[hand_index];
Vector2 offset = target - hand;
double spring_strength = 18.0;
simulation->apply_force(hand_index, offset * spring_strength);
```

When the target is ten pixels to the right, the spring pushes right with a force of 180. Move the target left and the force reverses. Double the gap and the force doubles. This is one building block for reaching or holding a pose. A full character can add joint angle limits, animation targets and a movement controller as separate decisions.
