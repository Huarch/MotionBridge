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
multiplayer and Desktop/VR verification. Demo retains its existing separate
HManager/Montage acquisition until a current participant list and lifecycle
signal are proven; see `EXPERIMENT_GATE_AUDIT.md`. This acceptance item is not
complete across editions.
All-contact samples retain the complete admitted participant group. A failed
participant discards the whole sample; a new participant/rig/contact inventory
resets Auto's no-contact timer. Empty waiting/exit records retain their mode.
Missing full surface calibration may use an explicitly declared position-only
`point` from the edition's existing functional rig facts. It never borrows
another character's plane and keeps unsupported rotations neutral.
