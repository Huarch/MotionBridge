# Experiment gate audit — 2026-11-09

All-contact sampling removes action-to-contact annotations. It does not prove
which spawned actors belong to the local experiment. This distinction applies
to preparation, main and ending inside that experiment. Playtest additionally
has Special actions; Demo verification does not include user-facing Special.

| Gate | Current source | Decision |
| --- | --- | --- |
| Local experiment entered/exited | Playtest `local_player_action_gate.lua`, validated callback argument 3: actions 2/4 enter, 0 exit. Demo all-contact uses its local owned HAnimManager requested state plus actual playback state. | Keep the edition-specific lifecycle. Do not infer local participation from nearby actors or a manager's existence. Demo's new reflected path still needs runtime acceptance. |
| World change | Playtest `hanime_runtime.world_changed`; Demo World notification clears detector/instance registry caches | Keep. Discard borrowed actors and bindings; propagate waiting/exit or freshness loss to the desktop. |
| Current experiment actor membership | Edition-specific all-contact `experiment_binding.lua`: Playtest current performer and reciprocal room/manager graph; Demo local controller's four current interface slots and owned components | Require the complete edition-specific graph. No action-name or nearest/global-manager fallback. One Demo Desktop Alet/male scene is verified live; other scenes and the Playtest graph remain open. |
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
It requires `IsMyHPerformer == true`, the local room's
`ClientHManager.hManager`, `controller.RoomxManager`,
`controller.MyHPerformer` and `performer.AnimInstanceList` to agree. A live
Playtest Desktop single room on 2026-11-11 showed that `room.HPerformer` and
`client.Room` are empty: requiring them blocked every participant before bone
sampling. The current controller's performer is also the source used by the
game's `GetMyHPerformerCharacters`; the old local-action event gate is retained.
All objects must share one world; every actor must belong to that performer.
Each contact actor must
resolve to one verified main body component, a unique preferred AnimBP, or a
verified native synchronized body animation group. Cached mesh identity and readable primary-body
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
name-dependent acquisition is implemented for Playtest all-contact source.
The corrected instance graph and item classification have 71 object-mock
checks plus one live Desktop Alet/MaleB experiment: the stream became active
and the installed desktop UI showed online/running. Preparation/Special
transitions, simultaneous remote scenes,
body replacement and Desktop/VR must each be checked with actual runtime data.

The Playtest binder also now supports an unavailable reflected registration API
by requiring a current animation instance owned by the same component. Its
owned current AnimInstance requirement remains separate from the local event
gate. The 18 native nonhuman actor classes now declare exact normal/opacity
body fields from the current Playtest mapping, plus their own AnimBP classes.
This fixes a second acquisition omission: most species had an empty primary
field list despite being recognisable by asset. A real-catalog/binder fixture
covers both body modes, helper exclusion and ambiguity for all 18 species.
Live Hound exposed an additional legitimate layout: normal and opacity bodies
both own the same AnimBP and appear in native `AnimInsts`, while the display
child's `MainMesh` is empty. The binder now accepts that native animation group
only for identical nonhuman rig, mesh asset and owned known animation class,
with complete registration and per-sample group validation. Registration order
selects the sampling body; helper meshes and unrelated instances remain blocked.
On 2026-11-11 Playtest Desktop, the same Alet/Hound experiment recovered active:
2,636 frames/5,272 participant packets before an explicit F10 reload, then active
again. Alet supplies 35 bones and Hound 12. Other species and VR remain unverified.

Both editions now distinguish scene items from contact actors using their own
source-backed `ItemCharacter == true` field. Items retain world/membership and
classification checks but contribute no bones and require no character rig.
Unmarked unknown actors still fail acquisition. Demo source confirms five item
Blueprint defaults; its four current interface slots and requested/playback
state gates are unchanged. The updated Demo binding fixture has 78 checks.
These changes do not use nearby actors, visibility or action names.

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
no-contact evidence. The shared section parser also contains SP1..3 handling,
but that code is not evidence of user-facing Special actions in Demo. Demo
verification covers preparation, standard experiment and ending without a
per-action allowlist.

Two shortcuts were rejected from the actual source: `AllTragets` is a spawn
cache of 19 actors, including props and other groups; `AnimManager.Gruop` is
assigned in the Desktop controller graph but not in the VR controller graph.
Spawned actor Owner is also not Playtest's performer relationship. None of
these may be used as shared current-participant proof.

The nine relevant decoded function structures agree between installed Demo
Desktop and VR packages. A 71-assertion object mock executes the actual Demo
binder, detector dispatch and sampler, including exit during a bone read.
The source comparison is static/offline evidence. Demo Desktop has since
confirmed interface-property conversion, the local instance graph and real
all-contact frames for one Alet/male experiment. Full exit/re-entry, other rigs,
other scenes and hidden-body VR remain unverified.
The source ledger is `fallen-doll-demo/data/demo-experiment-binding-source-v1.json`
in the GameMod workspace. No offsets or game-package modifications are used.

Live Demo Desktop (2026-11-10) found two acquisition mistakes that the original
mocks did not represent. `IsRegistered` resolves to a non-callable TrivialObject;
an unavailable call now requires a valid `GetAnimInstance()` whose outer is the
same component. A returned false/nil result still fails. Also, the current
slots include `CharacterHandcuff_C`, not just contact actors. Its exact class
path, one current `Mesh_DoubleDildo` component and one-bone rig identify a scoped
attachment. The complete slot graph is validated before and after sampling,
including that attachment; only the two contact actors emit bone packets.
Unknown actors cannot use the attachment exemption. The binder/detector/sampler
mock suite now has 71 assertions, including changed attachment and borrowed or
missing animation instances.

The tester distinguished preparation from the subsequent formal vaginal phase.
Preparation captures must not be used as evidence of incorrect formal contact.
In the formal capture, the router repeatedly rejected a physically valid vaginal
point solely because its landmark plane normal had absolute axis alignment below
0.25. Removing that extra contact veto preserves the engine's blend/fallback and
neutral rotation behavior. Replay of the same 3,390 formal frames changes 1,968
no-contact decisions to contact, with zero remaining route transitions. This is
captured-input replay evidence; updated live GUI and hardware acceptance remain
separate.

Legacy049 and 1.3.1 retain
their existing producers; this branch does not claim a new all-contact gate for
those builds.

## Verified here

- The installed Playtest Mod is 0.18.0 and still samples targets by action.
- The inspected Playtest AletHound Vaginal01 Montage contains S2, S4 and SP1; SP1 references the
  `_04_special` sequence. These are sections, not separate contact contracts.
- Both edition samplers/serializers deliver all nine declared target surfaces
  across synthetic Demo preparation/main/ending and Playtest
  preparation/main/Special frames, with stable concrete actor
  keys. The desktop parser preserves these candidates and routes actual foot
  contact even when the diagnostic category says hand.
- All 17 Demo and 29 Playtest rig entries resolve without an action ID. Each
  of the 6 Demo and 10 Playtest female rig entries declares all nine target
  surfaces. This checks catalogue coverage, not live bone availability.
- Playtest's real binding module, detector dispatch and sampler were exercised
  with 64 object-mock assertions, including missing graph fields, multiple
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
