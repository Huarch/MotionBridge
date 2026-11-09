# Experiment gate audit — 2026-11-09

All-contact sampling removes action-to-contact annotations. It does not prove
which spawned actors belong to the local experiment. This distinction applies
to preparation, main, Special and ending sections inside that experiment.

| Gate | Current source | Decision |
| --- | --- | --- |
| Local experiment entered/exited | Playtest `local_player_action_gate.lua`, validated callback argument 3: actions 2/4 enter, 0 exit | Keep the validated enum behavior. Do not infer local participation from nearby actors or visible Montages. |
| World change | Playtest `hanime_runtime.world_changed`, detector registry reset | Keep. Discard borrowed actors, all bindings and desktop session state. |
| Current experiment actor membership | Existing detector's exact family bindings and role/slot constraints | Keep as a compatibility acquisition fallback until a name-independent local group reference is proven. The current fallback is not proof of ownership. |
| Actor/component alive | `Safe.is_object`, `Registry.is_live`, complete bound components | Keep. A newly spawned actor is only a discovery candidate. |
| Main body mesh and rig | `SkeletonCatalog.match_component`, `is_primary_component`, `resolve_primary_sibling` | Keep. Exclude POV/helper/opacity meshes; select edition-specific native bones. |
| Visible/recently rendered | Discovery heuristics only | Must not become an ongoing eligibility gate: first-person and hidden-body VR may keep valid animating meshes invisible. |
| Exact action category and per-section target annotation | Legacy `hanime_motion_contract` and selector | Remove from the new all-contact sampling/selection path. Preserve the legacy path for old streams. |
| Valid reference and target positions | Generic sampler and contact router | Keep. Missing data is not no-contact evidence and cannot start Driven. |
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

## Unfinished ownership replacement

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

The new branch therefore retains existing actor acquisition. Removing the last
experiment-name dependency is still open. The next acceptance check must bind a
local scene object and its live actor list, reject simultaneous remote scenes
and previous generations, survive preparation/Special/body replacement and VR
visibility changes, and clear immediately at exit/world change. Unknown group
membership must produce waiting, not a guessed participant list.

Demo has its own HManager/Montage gate, not Playtest's validated local enum hook.
Its lifecycle replacement needs separate evidence. Legacy049 and 1.3.1 retain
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
- Core, protocol/schema, UI control and build checks are offline evidence;
  they do not establish multiplayer ownership, real VR or physical-device
  behavior.
