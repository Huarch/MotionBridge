# All-contact experimental branch

Scope: experiment preparation, main, Special 1–4 and ending while the local
experiment is active. Menus, room movement and experiment exit remain gated.

The collaboration ledger (2026-10-02) contains 669 Playtest card rows, including
489 with named Special phases (696 names), and 195 Demo rows. Its per-phase
bone annotations are reference evidence, not runtime routing requirements.

Implementation acceptance:

- Sample all edition-specific declared contact surfaces and reference chains
  for verified experiment actors, without selecting bones by action category.
- Preserve physical bone names, stable actor identities, metres, wxyz rotations,
  complete frame boundaries, session reset and explicit invalid input states.
- Select actual geometric contact, with per-part exclusion, maximum distance,
  time-based switching confirmation and stable preference for equal candidates.
- Standard, Driven and Auto route a single result. Auto waits for a configured
  continuous no-contact interval and confirms contact before returning.
- Driven follows live relative poses with displacement, velocity follow,
  spring/damping, boundary force and speed limits. Invalid input cannot start it.
- Preserve legacy streams. Expose and persist controls and selection diagnostics.
- Verify producer, protocol, core routing, timing, invalid inputs and application
  build. Real game, VR and physical-device confirmation remain separate.

SR6Control v3 inspired the behavior. Its implementation is CC BY-SA; the C++
solver and selection here are independently implemented rather than copied.

Current state: all-contact acquisition/output, geometric selection, per-part
controls and Standard/Driven/Auto are implemented as an experimental branch.
Playtest all-contact acquisition now uses a strict local controller/performer/
participant-instance graph, independent of action names, with no legacy action
fallback on failed ownership. Its outer local-action gate is retained. The
complete graph has 57 object-mock checks, but still needs real-game reflection,
multiplayer and Desktop/VR verification. Demo now has a separate instance path
using the reciprocal local-player/controller relationship, owned animation/group
components and four current interface slots. Requested state 0 closes the gate;
preparation starts at 1, while absent actual playback produces waiting. The
Demo path has 54 object-mock checks and nine matching Desktop/VR bytecode
structure comparisons. Both editions retain the old name-based path only when
all-contact sampling is disabled. Live reflection and lifecycle acceptance
remain incomplete across editions; see `EXPERIMENT_GATE_AUDIT.md`.
All-contact samples retain the complete admitted participant group. A failed
participant discards the whole sample; a new participant/rig/contact inventory
resets Auto's no-contact timer. Empty waiting/exit records retain their mode.
Missing full surface calibration may use an explicitly declared position-only
`point` from the edition's existing functional rig facts. It never borrows
another character's plane and keeps unsupported rotations neutral.

Geometry consistency checks (2026-11-10): selection now shares Standard's
calibrated contact origins and orientation precedence. Physical distance is
measured against the finite reference segment while retaining the engine's
contact-validity gate. Driven uses the declared reference plane, Standard's
axis signs and configured ranges, with unclamped pose inputs for velocity.
Offset-calibrated feet remain individual candidates instead of forming an
inaccurate midpoint. Interrupted challenger advantage restarts confirmation.
The build and all 10 CTest executables pass; these checks do not establish
live bone calibration or physical-device behavior.
