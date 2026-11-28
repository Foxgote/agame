# Creative requirements — owner request queue
The owner handles art, story, UI design and music; Codex implements code and integrates supplied assets. This is a request ledger, not an art brief invented by ChatGPT. Codex should fill in precise requirements after inspecting code and receiving task approval.
Status: awaiting engineering specification.

| ID | Requested deliverable | Why / dependency | Technical specification | Priority | Status |
|---|---|---|---|---|---|
| CR-001 | Initial character/rig artwork template | Body authoring and skin pipeline | Codex to specify canvas, layer names, pivots, coordinates, poses and file formats | Near-term, pending inspection | Spec needed |
| CR-002 | Rough HUD design and state layouts | Combat/ability feedback | Codex to list actual HUD data, states, prompts, resolution/scaling and placeholder interface | Near-term | Spec needed |
| CR-003 | Character/build designer UI flow | Build authoring and testing | Codex to specify required screens, slots, states, data and constraints | Near-term | Spec needed |
| CR-004 | System/ability builder UI flow | Developer authoring tools | Codex to specify primitives, controls, validation and preview needs | Near-term | Spec needed |
| CR-005 | First representative weapon/ability concepts | Offline combat/build slice | Codex to specify attachment points, timing and event hooks, functional constraints and candidate effects | When combat/ability tasks approved | Spec needed |

For each request: add precise deliverables, example placeholder, acceptance criteria, blocking vs optional, code dependency/interface, and owner approval. Do not request final content prematurely. Owner makes creative decisions; Codex asks instead of inventing final assets. Generic test geometry and plainly labeled functional UI are allowed for engineering, not final UI design. Add story/music/other requests only when relevant or owner chooses to work in parallel.
