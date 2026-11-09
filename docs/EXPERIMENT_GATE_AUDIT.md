# Experiment gate audit — 2026-11-09

All-contact sampling removes action-to-contact annotations. It does not prove
which spawned actors belong to the local experiment. This distinction applies
to preparation, main, Special and ending sections inside that experiment.

| Gate | Current source | Decision |
| --- | --- | --- |
| Local experiment entered/exited | Playtest `local_player_action_gate.lua`, validated callback argument 3: actions 2/4 enter, 0 exit. Demo all-contact uses its local owned HAnimManager requested state plus actual playback state. | Keep the edition-specific lifecycle. Do not infer local participation from nearby actors or a manager's existence. Demo's new reflected path still needs runtime acceptance. |
| World change | Playtest `hanime_runtime.world_changed`; Demo World notification clears detector/instance registry caches | Keep. Discard borrowed actors and bindings; propagate waiting/exit or freshness loss to the desktop. |
| Current experiment actor membership | Edition-specific all-contact `experiment_binding.lua`: Playtest current performer and reciprocal room/manager graph; Demo local controller's four current interface slots and owned components | Require the complete edition-specific graph. No action-name or nearest/global-manager fallback in these paths. Both are mock-tested but not yet verified in a running game. |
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

## Demo source-backed instance path

Demo's legacy HManager/Montage acquisition remains available only when all-contact
sampling is disabled. The all-contact path now binds a unique local
`HSceneManager_C` or `VRManager_C`, verifies its reciprocal `LocalPlayer`
relationship, and requires its `AnimManager` and `CharacterGroupManager` to be
owned by that controller in the same world.

Freshly extracted installed Demo Desktop and VR resources show that
`HAnimManager.SetupTargets` copies four `IHAnimActor_C` interface inputs to
`FemaleAnimInstance` / `TargetAAnimInstance` / `TargetBAnimInstance` /
`TargetCAnimInstance`, then constructs `AnimInstanceList` from those four slots.
The binder requires both representations to agree. Optional null slots are
allowed; destroyed non-null actors, duplicates and cross-world objects are not.
Each actor must supply one catalogue-approved primary component in its current
`BodyParts`, not an arbitrary same-role component from the registry. Scope is
rechecked before and after bone reads.

`PlayAnim` stores its requested state in `AnimState`. Both pose-selection paths
request state 1 for preparation; state 0 is used for group idle/reset. The
all-contact path closes on requested 0 and additionally requires an actual
`PrevAnimState` in 1..15. The latter is refreshed from the primary actor's
Montage section by `CheckAnimStateChange`; absent playback is waiting, not
no-contact evidence. Generic sections include preparation/main/ending and
SP1..3 without a per-action allowlist. The branch does not assert that every
numeric section is used by every Demo animation.

Two shortcuts were rejected from the actual source: `AllTragets` is a spawn
cache of 19 actors, including props and other groups; `AnimManager.Gruop` is
assigned in the Desktop controller graph but not in the VR controller graph.
Spawned actor Owner is also not Playtest's performer relationship. None of
these may be used as shared current-participant proof.

The nine relevant decoded function structures agree between installed Demo
Desktop and VR packages. A 54-assertion object mock executes the actual Demo
binder, detector dispatch and sampler, including exit during a bone read.
This is static/offline evidence. Live interface-property conversion and local
player ownership, real transitions and hidden-body VR remain unverified.
The source ledger is `fallen-doll-demo/data/demo-experiment-binding-source-v1.json`
in the GameMod workspace. No offsets or game-package modifications are used.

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
- All 17 Demo and 29 Playtest rig entries resolve without an action ID. Each
  of the 6 Demo and 10 Playtest female rig entries declares all nine target
  surfaces. This checks catalogue coverage, not live bone availability.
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
