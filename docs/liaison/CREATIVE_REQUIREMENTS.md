# Creative requirements — owner request queue
The owner handles art, story, UI design and music; Codex implements code and integrates supplied assets. This is a request ledger, not an art brief invented by ChatGPT. Codex should fill in precise requirements after inspecting code and receiving task approval.

Engineering briefs for Exchanges 002–003, incorporating the December scene handoff. **First owner review: one frontal coffee pose, one side pose and the hand/cup alignment on the engineering template.** The fixture can run entirely on placeholders. The owner can choose the drawing tool, final scale and rendering style after seeing the comparison in motion. [Scene direction](../../main/README.md)

| ID | Owner deliverable | When needed | Status |
|---|---|---|---|
| CR-001 | Coffee, impact turn and hand-plant pose study | First visual review | Trial PSD, measured side rig and round-trip example delivered to the owner's local `art ref` folder. Two rough poses requested. |
| CR-002 | Rough HUD states and priority | Alongside the scene, before player-facing HUD layout | Brief ready. Diagnostic labels cover the fixture. |
| CR-003 | Player character/build designer flow | When a selectable template and map-scoped gear rules exist | Queued. An annotated flow can proceed in parallel. |
| CR-004 | Developer ability-builder flow | When one effect has a validated runtime and trace | Queued. Engineering supplies the supported operations first. |
| CR-005 | One movement ability's intent and cue | After movement and sprite review, before the chosen ability playtest | Deferred. Current impact fixtures suffice for the first scene. |

### CR-001 — sprite and rig study

Engineering should first supply a transparent canvas with a labeled overlay of the actual simulated side rig, plus a round-trip example. For a reversible trial, use a **192 × 192 px RGBA PNG per frame**, a nominal **128 px standing figure**, common untrimmed bounds and an origin marked on the template. Image coordinates start top left, +X right, +Y down. Engineering records the transform to world space. Changing native sprite resolution must preserve the body dimensions. The owner can submit a transparent PNG and marked-up copy. Engineering can enter the metadata.

Start with one frontal coffee pose and one side ready reference. Mark pelvis/root, cup grip, mouth and supporting palm in pixel coordinates. Identify front/back overlap and any asymmetric detail that cannot be mirrored. After that review, the minimum sequence study adds a sip loop, at least two intermediate perspective drawings from frontal impact toward a side ragdoll, and **one** supine hand-plant sit-up drawing. Use the side-facing articulated parts for unpredictable falls and ready posture. Optional layers can use the roles `body`, `rear_arm`, `cup`, `front_arm`, with frame-specific order supplied by the owner. Full-frame drawings also fit the trial. For 3D-assisted reference, keep the orthographic camera and scale fixed and export the same named points. A 3D source file is optional.

The proposed clip reader consumes frame ID, exposure in milliseconds, root/palm/grip points and draw order. Physics supplies the impact and recovery ticks. Engineering placeholders are a numbered silhouette, a cup square and pivot crosses. Accept when the grip tracks the cup, the impact begins while frontal, the turn follows the displaced body, and the hand meets the support in the eligible frame. Owner reviews seams, depth and readability at gameplay zoom before producing more art.

### CR-002 — rough HUD

One annotated wireframe or photo of a sketch at the current **1280 × 720** reference viewport is sufficient. Mark which information persists, which appears on impact, and what should take priority during blocked recovery. Supply normal, impact and recovering variants; mark what may collapse at a smaller window size. The current `body_state` exposes HP, slot, stability, grounded state and hit count. Ordered impacts and a recovery-blocked reason are proposed additions. Shields, magazine and ability cooldown may be absent until their mechanics exist. Engineering can display plain labels and tick-stamped events in the meantime. Accept when a player can identify what hit them and whether control has returned with no color-only cue or obscured action. Owner approves layout and feedback hierarchy. [Existing state](../../main/src/atom_sandbox.cpp)

### CR-003 — player character/build designer

Supply a single annotated flow showing preview, appearance change, equip/remove, incompatible or map-forbidden selection, test room, and return to the saved build. A sketch or PDF is enough. Mark focus order, cancellation and where a temporary loaner is identified. Engineering binds skin ID, template slot, equipped definition ID, map eligibility and reason, and a separate temporary loadout. Placeholder controls can be a list, text reason and preview. Accept when a player can change appearance under a mobility ban and return from a loaner session with the original build. Owner approves interaction and wording before final UI implementation.

### CR-004 — developer system/ability builder

After engineering demonstrates a single effect, supply one annotated flow for selecting a trigger, choosing a valid anchor, changing one parameter, running a preview, reading an invalid definition and resetting. A labeled sketch with edit/error/run states is sufficient. The proposed interface binds definition/version, input edge, allowed effect, unit-labeled parameters, limits and an activation trace. Engineering supplies limits, error messages and a plain property inspector. Accept when an author can identify why a configuration fails, correct it, rerun it and reproduce the result from the saved definition. Owner decides whether the final workflow uses a graph or a form.

### CR-005 — movement ability and later weapons

After the recovery scene, the first candidate in the handoff is a traction toggle. For its review, one short text note or two-frame sketch can specify the intended entry and exit cues, what steering or braking should feel like, and how another player reads gliding. Engineering can show an on/off label, contact state and speed trace. Proposed events are activation, contact change and deactivation. Accept when a tester can distinguish traction loss from added thrust and explain how they restored control. For the coffee impact use the existing hit event and a labeled flash. Defer weapon sheets, sound files and permanent ability icons until the owner selects the next playable experiment. Story and music work can proceed independently of this fixture.
