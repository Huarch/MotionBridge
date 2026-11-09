# Experiment gate audit — 2026-11-09

All-contact sampling removes action-to-contact annotations. It does not prove
which spawned actors belong to the local experiment. This distinction applies
to preparation, main, Special and ending sections inside that experiment.

| Gate | Current source | Decision |
| --- | --- | --- |
| Local experiment entered/exited | Playtest `local_player_action_gate.lua`, validated callback argument 3: actions 2/4 enter, 0 exit | Keep the validated enum behavior. Do not infer local participation from nearby actors or visible Montages. |
| World change | Playtest `hanime_runtime.world_changed`, detector registry reset | Keep. Discard borrowed actors, all bindings and desktop session state. |
| Current experiment actor membership | Playtest all-contact `experiment_binding.lua`: local controller, current performer, reflected actor list and reciprocal room/manager relationships | Require the complete graph. No action-name or global/nearest-manager fallback in this path. The graph is mock-tested but not yet verified in a running game. Demo retains separate existing acquisition. |
| Actor/component alive | `Safe.is_object`, `Registry.is_live`, complete bound components | Keep. A newly spawned actor is only a discovery candidate. |
| Main body mesh and rig | `SkeletonCatalog.match_component`, `is_primary_component`, `resolve_primary_sibling` | Keep. Exclude POV/helper meshes; accept catalogued hidden-body alternatives only with an unambiguous primary binding. Select edition-specific native bones. |
| Visible/recently rendered | Discovery heuristics only | Must not become an ongoing eligibility gate: first-person and hidden-body VR may keep valid animating meshes invisible. |
| Exact action category and per-section target annotation | Legacy `hanime_motion_contract` and selector | Remove from the new all-contact sampling/selection path. Preserve the legacy path for old streams. |
| Valid reference and target positions | Generic sampler and contact router | Keep. Missing data is not no-contact evidence and cannot start Driven. |
| Complete admitted participant group | Both all-contact samplers | Keep. A failed participant invalidates the entire sample even if the survivors still form a reference/target pair. Missing optional surface bones remain declared, so the router can distinguish incomplete data from no contact. |
| Continuous no-contact evidence | Contact router | Reset on participant/rig/contact-inventory change, stream/session reset, incomplete no-contact data or explicit exit. A replacement participant cannot inherit the previous group's delay. Packet ordering and diagnostic action names do not reset it. |
| Complete frame/session/sequence | Skeleton serializer and desktop input reader | Keep. Never mix actors from different frame boundaries. |
| Distance and actual contact | Contact router | Keep as output eligibility, independent of the experiment lifecycle. |
| Armed transport, axis limits and emergency stop | Existing device/output pipeline | Keep. Entering an experiment never arms hardware automatically. |

## Role recognition

The sampler needs a mapping from the concrete main-body component to a rig
profile. It does not need character names as action rules or a male/female
heuristic. Characters with identical verified rigs may share a profile, while
ADA's generated rig, legacy humanoids and nonhuman appendage chains remain
separate. Match once when a component is acquired, cache that binding, and
invalidate it if the actor, mesh/rig or world changes. Current catalogue IDs
remain more specific than reusable rig groups; combining them requires proof
that physical contact bones and orientation landmarks agree, not just a similar
bone-name subset.

## Playtest instance binding and remaining runtime evidence

Playtest's validated local-action callback currently forwards only an enum. It
does not supply an admitted participant list. BeginPlay queues recognised main
components from the room; it does not prove local scene membership. Replacing
the exact-family binding with every queued component would admit remote or old
actors, including another instance of the same female/nonhuman rig.

The experimental pose-sharing code names a possible relationship through
`ClientHManager`, `hManager`, `MyHPerformer` and `AnimInstanceList`. Its own
runtime notes explicitly record unresolved formal relationships. These are
investigation leads, not a validated input adapter. Do not copy native offsets
or borrow actor lists from a nearest/global manager as a substitute.

The new Playtest all-contact path now implements a conservative reflected graph:
main component -> outer actor -> owning `A_HPerformer` -> local room controller.
It requires `IsMyHPerformer == true`, `room.HPerformer`,
`room.ClientHManager.Room`, `client.hManager.RoomxManager`,
`controller.MyHPerformer` and `performer.AnimInstanceList` to agree. All objects
must share one world; every actor must belong to that performer. Each actor must
resolve to one verified main body component (or an unambiguous preferred
AnimBP among accepted bodies). Cached mesh identity and readable primary-body
properties must remain unchanged. The sampler validates scope before and after
bone reads and discards a sample if membership changes during the read.

Discovery components are seeds only. A previously verified room may locate its
new current performer, but the complete graph is checked again. More than one
valid local scope, unreadable relationships, invalid components, stale owners or
an unsupported actor list produce waiting. No native offsets, player-ID guesses,
visibility test, global manager or legacy action-name recovery may admit actors.
The validated outer local-action enum hook remains unchanged. Exit/world change
also clears the cached room and participant generation.

The old exact-family acquisition is retained only for legacy mode. Removing
name-dependent acquisition is implemented for Playtest all-contact source, but
its real-game acceptance is still open: static declarations and 57 object-mock
checks do not establish that the full relationship is populated and reflected
in a running scene. Preparation/Special transitions, simultaneous remote scenes,
body replacement and Desktop/VR must each be checked with actual runtime data.

Demo has its own HManager/Montage gate, not Playtest's validated local enum hook.
Its cached HManager discovery ranks global candidates and its configured object
properties are diagnostic leads, not a verified current participant list or
name-independent lifecycle signal. Its lifecycle/acquisition replacement needs
separate evidence; those existing gates have therefore not been removed.
Legacy049 and 1.3.1 retain
their existing producers; this branch does not claim a new all-contact gate for
those builds.

## Verified here

- The installed Playtest Mod is 0.18.0 and still samples targets by action.
- AletHound Vaginal01 Montage contains S2, S4 and SP1; SP1 references the
  `_04_special` sequence. These are sections, not separate contact contracts.
- Both edition samplers/serializers deliver all nine declared target surfaces
  across synthetic preparation/main/Special frames, with stable concrete actor
  keys. The desktop parser preserves these candidates and routes actual foot
  contact even when the diagnostic category says hand.
- Playtest's real binding module, detector dispatch and sampler were exercised
  with 57 object-mock assertions, including missing graph fields, multiple
  same-rig actors, simultaneous local scopes, room/performer replacement,
  remote actors, mesh replacement and membership changes during bone reads.
- Playtest all-contact wire identities include the concrete performer,
  component and exposed mesh identities within the source session. A new
  performer or mesh cannot inherit an unchanged component name's history.
- Zero-participant waiting/exit records retain `contactSelection: "all"`, so
  the desktop keeps the all-contact state and resets Auto on those transitions.
- Both producer tests reject a failed third participant while the other two
  remain usable. Desktop routing tests reset the no-contact delay on a changed
  participant inventory and retain it across packet reordering.
- Core, protocol/schema, UI control and build checks are offline evidence;
  they do not establish multiplayer ownership, real VR or physical-device
  behavior.
