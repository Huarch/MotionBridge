# All-contact experimental branch

Scope: Demo preparation, standard experiment and ending; Playtest preparation,
main, available Special phases and ending while the local experiment is active.
Demo has no user-facing Special actions. Menus, room movement and experiment
exit remain gated.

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

Hand contact correction (2026-11-19): Playtest's M_* hand F01 pivots are near
the wrist, while F02 marks the distal palm. The ten native female rigs now
declare finite wrist/knuckle palm triangles and adjacent finger segments;
ADA uses her separate phalange names. All requested names and parent-child
chains are checked against independent UE5.7 reference-skeleton witnesses.
The existing finite entrance-channel model also gains explicit native tongue
roots for mouth contact.

Demo extension (2026-11-19): the three UE4.25 Alet/Erika/Anya bodies were
verified independently against both Desktop and VR native skeletons. Their
all-contact declarations now use the same finite palm/finger model and explicit
tongue-root channel, increasing each body from 35 to 68 unique sampled bones.
The opt-out legacy resolver retains its previous minimal F01 hand declarations
and historical calibrated ranges. The shared application already supports these
declarations. The retained 890-frame Demo VR recording still yields 884 contact
and six initial waiting frames; this is compatibility evidence for that older
recording, not validation of updated hand/oral scenes or physical devices.

Admission measures distance to the actual finite regions, without changing
distance/radius settings. Hand signal generation instead uses the stable palm
centroid and offset-relative physical displacement before clipping, preventing
both a wrist-only miss and a nearest-point-at-tip plateau. Explicit calibrated
ranges keep priority. Idle/missing input does not generate movement. The current
Alet/MaleB Desktop capture has 575 valid active frames: the original declarations
produce zero hand-contact frames, while the new declarations produce 575 with
L0 raw travel from 0.322234 to 0.661147. These are identical recorded bone poses,
not regenerated trajectories. Twenty-four initial scene-wait frames remain
waiting. This is capture/replay evidence, not updated game/device acceptance;
other actions, other rigs and mouth runtime cases remain unverified.

Current state: all-contact acquisition/output, geometric selection, per-part
controls and Standard/Driven/Auto are implemented as an experimental branch.
Playtest all-contact acquisition now uses a strict local controller/performer/
participant-instance graph, independent of action names, with no legacy action
fallback on failed ownership. Its outer local-action gate is retained. The
corrected graph has 71 object-mock checks and one live Desktop Alet/MaleB
experiment. Eighteen nonhuman native body declarations are now covered by
actual-catalog/binder fixtures. Playtest Desktop Alet/Hound additionally confirms
native dual-body animation-group binding and continuous active frames; the
display child's MainMesh is empty in this layout. Other species, multiplayer
and VR verification remain open. Demo has a separate instance path
using the reciprocal local-player/controller relationship, owned animation/group
components and four current interface slots. Requested state 0 closes the gate;
preparation starts at 1, while absent actual playback produces waiting. The
Demo path has 78 object-mock checks and nine matching Desktop/VR bytecode
structure comparisons. A Demo Desktop Alet/male scene now confirms live local
instance binding and all-contact frames, including preparation and the formal
experiment identified by the tester. Both editions retain the old name-based
path only when all-contact sampling is disabled. Other scenes, lifecycle cases
and editions remain incomplete; see `EXPERIMENT_GATE_AUDIT.md`.
All-contact samples retain the complete admitted contact group and validate
scene items separately through the game's explicit item flag. Items do not
require a character bone mapping. A failed contact
participant discards the whole sample; a new participant/rig/contact inventory
resets Auto's no-contact timer. Empty waiting/exit records retain their mode.

Native appendage audit (2026-11-11): both editions' Tentacle rigs now declare
four separately skinned appendages. Playtest's former waist reference, Nightgaunt
wing reference and ElderThing lower-petal reference were replaced using native
skin-region witnesses. Nonhuman totals are Demo 10 rigs/16 references and
Playtest 18 rigs/24 references. All 58 source mesh witnesses resolve required
bones. Demo B/D Tentacle terminal pivots remain inside the skinned tips; no guessed
extension was added. These source corrections are installed for Demo Desktop,
Demo VR and Playtest, with animation contact and hardware acceptance still scoped
to the separately recorded runtime/replay evidence.

Finite foot contact (2026-11-11): a Playtest Yanshi/Ghoul special raises the
right forefoot into contact while its ankle remains farther away. The old
point-based distance calculation missed it. `foot_surface` now measures the
finite ankle/forefoot triangle against the finite reference segment, and uses
the same closest target point for translation. Orientation uses the foot's
longitudinal/lateral landmarks. Both Mod catalogs declare individual feet this
way, with existing distances, limb enablement and lifecycle gates preserved.
In the captured 638-frame replay under the then-current Auto settings, old foot
declarations produced zero selected right-foot contact frames; finite surfaces
produced 129. This is replay evidence, pending an updated live special action.

Stale manual references (2026-11-11): a saved Playtest VR instance filter blocked
a valid Demo VR Alet/MaleB stream even though both participants were sampled.
The pipeline now reviews a manual reference against a complete active reference
group after startup, session/experiment entry, or a positively observed replacement.
An absent saved instance returns to Automatic; a manual choice still present is
retained. Waiting frames, no reference data, and removal without a replacement
do not cause a fallback. The participant picker also refreshes with the current
reference group. In the same 890-frame Demo VR recording, the stale filter gave
890 geometry-unavailable frames; Automatic gave 884 active vaginal-contact frames
and six initial no-contact frames. Updated live confirmation remains pending.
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

Demo Desktop runtime corrections (2026-11-10): the installed Lua interface does
not expose `IsRegistered`. If that call is unavailable, readiness requires a
valid current animation instance owned by the bound component. Explicit false
or malformed registration results still reject the component. The current
four-slot list also includes a handcuff attachment: only its exact Blueprint
path, one-component body and one-bone `Mesh_DoubleDildo` are admitted as a scoped
auxiliary. It stays in pre/post scope validation while the two contact actors
are sampled. Unknown actors and changed prop rigs still reject the whole frame.

The formal vaginal capture exposed an unrelated contact-router defect: it
treated the engine's low-alignment intersection/rotation threshold as a contact
veto. The same 3,390 captured frames produced 1,422 contact / 1,968 no-contact
decisions before the fix and 3,390 contact / zero no-contact decisions after it.
Distance, radial/axial contact validity and lifecycle gates remain unchanged.
Alignment still contributes to ranking. Position-only declarations keep
rotations neutral; temporary loss of a declared orientation uses the engine's
bounded hold/return, rather than disabling the axes in the stateless selector.
Three translated/anonymised native frames preserve the oblique regression in
`tests/fixtures/all-contacts/demo-desktop-oblique.ndjson`. This replay establishes
the correction for that captured scene, not all animations or device motion.

Rotation corrections (2026-11-10): the plane-intersection alignment threshold
does not apply to rotation. A perpendicular normal still defines a valid swing.
Equivalent plane-normal signs now retain their reference-local branch across
90 degrees; missing or genuinely degenerate direction data still uses bounded
rotation hold/return. Demo Alet/Erika and Playtest Alet declare the rigid
`M_Gen +local_y / -local_x` vaginal basis from their own exported skeletons,
instead of treating the torso/thigh plane normal as the entrance direction.
Other rigs and entrance types retain their existing estimates pending separate
calibration. Replaying the same 3,390 Demo Alet frames with the revised
declaration gives valid rotations throughout, no R2 saturation and no R2 steps
over 0.1 normalized travel. This is replay verification, not a new game or
physical-device run. See `ROTATION_GEOMETRY_AUDIT.md` for evidence and limits.

The contact controls use explicit card, checkbox, field, stepper and popup
styling for both themes. Offscreen interaction checks cover mode selection,
part exclusion and advanced controls; these do not establish on-device output.

Preparation/main correction (2026-11-10): verified Demo Alet/Erika and Playtest
Alet vaginal positions use the live central labial midpoint; rigid M_Gen
supplies direction only. Humanoid all-contact references use base-to-tip for
both axis and length, leaving nonhuman/female reference contracts unchanged.
Entrance ranking measures the shaft/surface intersection, and an incumbent
contact loss no longer bypasses challenger confirmation. A pending neighbour
is never marked as current contact. Lifecycle gates and action-name
independence are retained. Demo's 73 binding checks include fresh numeric
requested/playing state diagnostics on cached identities.

Demo playing-state changes are carried as `experiment:<number>` phases,
without changing actor or geometry identity. The shared output pipeline starts
a new timeline segment at a phase boundary and applies the existing optional
soft start from its last command. Contact handoff and return/reacquisition
also restart that transition. Normal samples and Holding do not; consecutive
safety-return samples remain immediate. `demo-desktop-transition.ndjson`
retains measured transition/main regression clips. Other edition stage enums
and physical output require separate runtime acceptance.

Safety-return follow-up (2026-11-10): internal snapshots carry return progress
and their measured binding identity. The output processor returns from its
last actual command while preserving the engine's existing deadline, instead
of jumping to an unprotected engine target after interrupted soft start or
output limiting. Experiment exit keeps the held snapshot identity even when
the live binding is cleared. Composed engine/output tests cover these cases;
geometry, raw axes, Mod gates and user settings are unchanged in this follow-up.

Erika live-capture follow-up (2026-11-10): raw shaft/plane intersection distance
made a grazing entrance rank worse than a farther neighbour. Ranking now uses
the same bounded, alignment-conditioned correction already used by the signal
engine. In the retained 473 active Demo Erika frames, this removes the 28
route-mode transitions and all false releases without increasing distance or
changing the Mod. A 70-frame native excerpt covers the regression, together
with a focused grazing-angle router sweep.

Erika orbit follow-up (2026-11-10): a different live Demo vaginal motion moves
the external rim up to 6.26 cm from the shaft while the inner M_Gen landmark
stays within 2.82 cm. The opening-only contact rule produces 287 route-mode
transitions and 38 Returning frames in the 2,822-frame capture. An explicit
`contactInteriorBone` now declares the finite opening-to-inner-landmark
channel, shared by selection and engine acceptance. The same capture then
stays vaginal and Active throughout. Signal origin, axis calculation, radius,
distance settings, timeouts and experiment lifecycle gates are preserved.
The channel is declared only for Demo Alet/Erika and the already mapped
Playtest Alet rim/pivot pair; other Playtest rigs retain their own geometry.
The 111-frame orbit regression uses the unchanged recorded bones with the new
producer declaration. This remains replay evidence, not other-edition, VR or
physical-device acceptance.

Nonhuman L0 follow-up: all-contact `activity_window` normalizes a confirmed
physical activity interval independently of the full appendage length and
optional preferred device travel. The full reference remains the initial
scale and contact geometry. Six consistent half-strokes (or the existing
complete-loop fallback), a 0.5 mm reversal threshold, a 2 mm minimum travel,
the 500 ms mapping blend and rotation-dominance protection guard learning.
Legacy action-mapped normalization is unchanged. Controlled 2 cm loops on
8/40/80 cm references converge to the same source travel; sub-threshold jitter
and one-way drift retain physical scale. No new nonhuman game capture is
available for this change.

Release is a separate state path: the engine holds the last accepted contact
for 250 ms, then returns for 600 ms. Unaccepted geometry, missing required
positions, bounded target confirmation, input loss and explicit experiment
exit can all reach this path. Small or stationary valid L0 cannot trigger it
by magnitude alone. A controlled bent-reference example reproduces valid
active packets being rejected even with the target at the sampled tip when
the local direction and full-reference endpoint disagree; it is a structural
reproduction, not identification of an unrecorded game action. Out-of-range
diagnostics now compare with the actual contact distance limit instead of
the unrelated farther solver limit. Contact gates and safety timers remain.


## Application-owned virtual reference (2026-11-14)

An optional participant `drivenPose` declares a real `rootBone`, `targetBone`,
`upAxis` and `rightAxis`. MotionBridge captures the initial target pose in root
space and maintains the virtual reference in the application. Nothing is spawned
in Unreal and no bone is inserted into the character. Native source declarations
cover Demo Alet/Erika/Anya (Desktop and VR skeleton witnesses) and all ten current
Playtest female rigs; ADA uses root/gen and its own lateral sign. Other rigs are
not guessed from names. The Mod adds real root samples without changing local
experiment, world, ownership, body-component or complete-frame gates.

Driven character selection is independent of the physical reference selector.
Automatic selection retains a stable instance, using key order to break initial
ties. A valid saved manual target is retained; a saved target absent from a new
session/experiment or positively replaced group is reset to Automatic. Missing
packets and removal alone do not transfer a manual selection. No action names,
phases or per-animation coordinates select the target.

The initial virtual segment is centered on the body target, with a configurable
14 cm default length. Root-relative displacement drives L0 along the declared up
axis; L1/L2 use forward/right, and rotations use the initial reference axes.
Whole-root translation and rotation cancel. Pose displacement and velocity feed
separate spring/damping state with bounded normalized speed. Static input stays
at rest. Equivalent quaternion signs do not change the pose; incremental quaternion rotations
accumulate angular motion before computing velocity. Length is a virtual motion scale, not a
measurement of toy dimensions or actual penetration.

Standard still requires real contact. Driven can use one declared body without
a shaft or second participant. Auto updates the independent virtual source while
observing physical contact, waits the configured no-contact interval, and returns
to Standard after confirmed contact and minimum mode hold. Incomplete physical
geometry is not proof of no contact. A declared but invalid body pose cannot fall
back to the old pair solver; required-bone loss, out-of-range motion and stream
loss stop acceptance and use the existing output hold/return path. The range
limit is checked against the original virtual anchor, never renewed every frame
just because an out-of-range pose persists. Exit/session/group/clock changes
reset binding state. Old producers without `drivenPose` retain pair-based Driven
compatibility; new body motion is explicitly reported as non-contact.

Focused core checks cover single-body input, static/rest behavior, root-space
invariance, quaternion sign and turn continuity, range persistence, Auto timing,
missing bones, manual target and session reset. Protocol checks cover public and
native metadata; Lua checks cover both edition serializers and native skeleton
bone witnesses. These checks do not establish fresh game, headset or physical
device behavior. A female-plus-toy scene uses the woman's body motion in this
mode; actual toy geometry remains a separate, unimplemented reference source.


## Small repeated motion enhancement (2026-11-14)

Preferred travel is an expansion goal for a small measured movement.
It is not an allowed-output range, and reaching both preferred endpoints is not
mandatory. Physical contact acceptance remains separate. A larger natural stroke
is not squeezed into the preferred interval; a single excursion can use device
headroom outside it. The configured gain cap and weak/noisy input may leave the
result below the preferred span. No action-name or phase whitelist is used.
The repetition gate described in the initial implementation was removed on
2026-11-19; enabled adaptive L0 preference now follows each measured half-stroke.

Standard and Driven now share the preferred-axis learning, status, dynamic L0
variation and manual-Gain ordering. Driven previously returned before learning
and dynamic variation. Its solved L0 is expressed in virtual-reference metres
for the activity observer, with its declared reference length carried as internal
metadata only. Rotation-dominance protection still suppresses L0 enhancement.
The fixed eight-source-cycle variation remains optional. All-contact and Driven
variation observe the pre-enhancement physical source rather than treating a gain
transition as a new reversal. Variation extrapolates extra motion beyond its
learned endpoints instead of clipping it to those endpoints. No autonomous
pattern advance is added during a source pause or missing input.

All-contact Standard with enabled L0 preference can observe physical axial
positions before clipping. It keeps the original physical mapping before the
first half-stroke is measured. Adapter-declared source activity normalization
remains distinct; explicit legacy calibrated ranges keep their current paths.
Enabled adaptive preference keeps only the 0.5 mm reversal hysteresis. It does
not require six coherent half-strokes, 2 mm travel, a 60 ms half-stroke duration,
or a twelve-second confirmation window. It does not classify rapid movement as
noise to suppress preference gain. Source-only normalization with preference
disabled retains its conservative repetition and noise checks.

Each new half-stroke updates the measured bounds; larger excursions can reduce
amplification with a 180 ms mapping transition. Larger motion can use the output
headroom beyond the preference; it is not remapped back into a preferred cap.
A smaller range uses a 1.5 s gain-restoration transition without repeated
confirmation. Initial enhancement still blends in over 500 ms.
Existing default-disabled preferences, axis output settings, contact geometry,
transport and safety return behavior are retained.

Focused checks cover pre-clipped offset motion, short fast excursions without
repetition confirmation, source-only noise rejection and one-way drift,
small-loop gain limits, larger natural and extra one-off motion outside the
preferred interval, sustained amplitude changes, held poses, and the actual
virtual-reference-to-engine preferred/dynamic path. These are code checks, not
fresh game or physical-device acceptance.
