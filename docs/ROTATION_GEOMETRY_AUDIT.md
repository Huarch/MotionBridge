# Contact rotation audit, 2026-11-10

The reported Demo Desktop R1/R2 jumps had three code-level causes:

1. Rotation reused the plane-intersection cutoff `abs(dot(axis, normal)) <
   0.25`. Intersection divides by that dot product; the swing calculation
   does not. A 90-degree direction remains measurable.
2. The stateless candidate evaluator disabled declared rotation axes whenever
   its current angle was unavailable. This bypassed the stateful engine's
   rotation hold/return and immediately commanded neutral.
3. Vaginal rotation used a torso/thigh plane normal as an entrance direction.
   In the retained Demo Alet frames this estimates roughly 69-88 degrees of
   tilt and saturates the default 30-degree R2 range. The rigid genital bone
   axis estimates roughly 3-21 degrees using the same recorded transforms.

The solver now keeps intersection conditioning separate from rotation validity.
It preserves equivalent normal signs in the current reference basis through
perpendicular poses, avoiding a second discontinuity at 90 degrees. Missing
landmarks and the ambiguous antipodal swing still degrade rotations only.
Position-only declarations remain rotation-disabled. No device range was
increased to conceal saturation, and no activation-pose zero was added.

## Rigid entrance evidence

The Demo exports under
`data/mmd/exports/controlled-hanime-evidence-demo/demo-ue4.25/Game/Characters/`
contain `Alet/Body/Meshes/Mesh_Alet.pskx` and
`Eirka/Body/Meshes/Mesh_Erika.pskx`. Their REFSKELT records place the central
labia beneath `M_Gen`, predominantly along local -Y, with bilateral separation
along local X. In centimetres:

| Rig | Central inner labia in M_Gen coordinates | M_Gen parent-relative quaternion xyzw |
| --- | --- | --- |
| Demo Alet | approximately (0, -5.7758, 1.0950) | (0.0472, 0, 0, 0.9989) |
| Demo Erika | approximately (0, -6.0833, 0.6061) | (0.0472, 0, 0, 0.9989) |

The independently exported Playtest Alet at
`data/mmd/exports/playtest-alet-repair/Paralogue/Content/Characters/Alet/Body/Meshes/Mesh_Alet.pskx`
has the same local positions and equivalent quaternion rotation (opposite
quaternion sign). These three exact catalog entries now declare
`orientationBone=M_Gen`, `orientationUpAxis=+local_y`,
`orientationRightAxis=-local_x`. This establishes a rigid direction estimate,
not the physical entrance position: `M_Gen` is an internal pivot. The later
34-bone Demo recording exposes that distinction. The verified Demo Alet/Erika
and Playtest Alet entries now anchor position at the live midpoint of
`L_Labia_Minora3` and `R_Labia_Minora3`, while retaining the rigid `M_Gen`
orientation. Missing rim bones do not fall back to the internal pivot.

PSK rest coordinates and sampled UE local coordinates differ in Y sign. The
live inverse-rotation displacement of `M_AnusInside` relative to `M_Gen`
confirms that conversion; fixed PSK offsets must not be copied into live
coordinates unchanged. The implementation uses live rim positions instead.

Other Playtest women, nonhuman targets, anal and mouth direction estimates are
not assigned this mapping by analogy. Their existing estimates remain, and
their anatomical offsets still need separate edition/rig checks.

## Comparison with the inspected SR6Control v3 source

Both `MotionSource/Targets/FemaleTarget.cs` and
`MotionSource/AdaptivePersonMotionSource.cs` derive the vaginal up direction
from VaM's labial and vaginal rigid-body positions. They do not use a
spine/thigh plane for that target direction. `Device/TCodeDevice.cs` measures
signed projected angles; `TCodeDevice.UI.cs` defaults rotation calculation to
`Target-Reference`, with `Target-Plane` as a separate option. There is no
equivalent 0.25 intersection-alignment gate on its rotation calculation.

MotionBridge retains its independently implemented swing/twist decomposition
and explicit missing-data handling. The comparison does not establish that
VaM projections are free of all degeneracies, or that different games share
local bone axes. No SR6Control implementation was copied.

## Verification

The saved formal Demo Alet/male capture contains 3,390 complete frames. The
tester explicitly distinguished it from preparation. A replay uses the
production native parser, selector and engine; the revised rig declaration is
applied without changing bone transforms, identities or capture timestamps.

| Result | Original code/declaration | Revised code and rigid declaration |
| --- | --- | --- |
| Current valid rotation frames | 1,422 | 3,390 |
| R2 steps above 0.1 normalized travel | 340 | 0 |
| Largest R1 raw step | about 0.0665 | about 0.00276 |
| Largest R2 raw step | 0.5 | about 0.09287 |
| R2 range | neutral/endpoint switching | about 0.529-0.849 |
| Contact route transitions after the earlier position fix | 0 | 0 |

Removing the cutoff alone also yields valid rotations throughout, but leaves
R2 saturated at zero. That intermediate result is insufficient; the rigid
declaration is required to correct the demonstrated plane mismatch.

Native integration tests retain the original three recorded frames, then
reuse the new declaration parsed from a fixture generated by the actual Demo
serializer. They check contact, orientation validity, unsaturated R2 and
retained measured motion. Geometry sweeps exercise both tilt axes through
plus/minus 90 degrees, equivalent landmark flips and changing world bases.
Missing-orientation tests use actual absent landmarks rather than treating a
90-degree angle as missing data. All 10 CTest executables pass. UI checks cover
both themes, popup keyboard selection, exclusions and advanced controls.

The game was closed for these changes. This is offline replay and source/static
rig verification. Demo Erika and Playtest Alet have static axis evidence, not
new live runs; VR, other scenes and physical-device motion remain unverified.

## Preparation/main transition follow-up

The later Demo Desktop capture contains 535 complete frames with the live
labial pair. The largest L0/L1/R2 steps coincide with switching between
`vaginal_origin` and `anal_origin`. The reported formal target was vaginal.
At the large pose transition, the physical vaginal midpoint is about 7.9 cm
from the short Penis01-to-Penis02 axis but only 0.6 cm from the finite
Penis01-to-Penis09 segment. The proximal segment is not a reliable whole-shaft
direction when the animation bends it. Humanoid all-contact declarations now
use the same base/tip segment for direction and length. Nonhuman and female
reference chains retain their own declarations.

The router ranks entrance candidates by distance to the shaft/surface
intersection, including finite-end displacement, instead of infinite-line
radial proximity alone. This changes ranking, not rotation validity or the
existing physical contact/distance gates. A new target must complete its
confirmation even if the incumbent briefly loses contact. An unconfirmed
neighbour cannot be reported as a valid incumbent contact.

The retained 201-frame later main-motion clip has zero losses/adjacent-target
selections with the actual updated reference declaration and unchanged
measured poses. Its maximum raw L0/L1/R2 steps are below 0.07/0.04/0.05.
The full older capture still contains boundary non-contact samples and a real
pose discontinuity; this is not evidence of seamless game animations.
The new fixture preserves a separate 21-frame transition clip as well.
Numeric requested/playing states were not recorded in that older capture, so
its exact stage boundary cannot be assigned retrospectively.

Demo now exports both numeric states and `hanimePhase=experiment:<playing>`.
The phase is output-transition metadata: all active numeric states retain the
same scoped participants and geometry binding. A stage change resets the
input interpolation timeline and restarts the existing enabled soft start
from the last command. Confirmed contact changes and reacquisition after
safety return do the same. Normal updates and short Holding intervals do not
restart it. Safety return still follows every engine return sample, and raw
geometry is unchanged by output protection. No user setting was increased.

The anal pivot/direction, other unverified rigs, Playtest numeric stage
notifications, VR and hardware behavior are not newly calibrated or accepted
by this Demo replay. Physical anal-ring coordinates were explored separately
as a static hypothesis and were not shipped as a guessed rigid axis.

## Safety return after an interrupted handoff

A composed MotionEngine/OutputSignalProcessor reproduction found a separate
output discontinuity after the geometry correction. With an 800 ms soft start,
L0 reaches 0.608 at 240 ms while its engine target remains 1.0. At 260 ms the
engine begins its 600 ms safety return, whose first unprotected target is
0.991667. Previously the output processor copied that target directly: a
0.383667 forward step at the moment input was being released. Speed/smart
limits can create the same difference between target and actual command.

Snapshots now carry the engine's normalized safety-return progress. The output
processor anchors the return at its last actual command and uses the remaining
engine progress to reach each configured return position at the original
deadline. It does not delay emergency stop or extend return time. A delayed
first sample that is already at progress 1 still returns immediately. These
fields are internal snapshots, not new required game-protocol fields.

The same reproduction now keeps 0.608 on the first return sample, has a maximum
return step of about 0.003661, and is idle at the same 860 ms sample as before.
The engine's unshaped targets and geometry are unchanged. Additional composed
checks cover all six custom return positions, speed limits, interrupted stage
handoff, reacquisition, regressed progress and a skipped return deadline.

A second identity edge was checked: explicit experiment exit clears the live
engine binding but retains its last pose during Holding/Returning. Output used
the cleared live key and could restart soft start on that held pose. The
measured binding now travels with each snapshot, so exit preserves the held
pose's identity until a genuinely new active pose arrives. A regression
verifies the original transition still completes during that Holding interval.

These are deterministic software reproductions. The game stream still ends at
the previous 2026-11-10 21:30 capture; no new game/device outcome is claimed.

## Erika: ill-conditioned entrance ranking

A new Demo Desktop Erika/MaleB capture on 2026-11-10 confirms that the updated
Mod is loaded: Erika exports 34 bones with the live labial midpoint and rigid
M_Gen direction; the male reference already uses Penis01-to-Penis09. All 473
retained frames are active, with playing-state phase `experiment:4`. This is
not missing character recognition or an experiment gate dropping out.

The vaginal midpoint is 0.22-1.96 cm from the finite reference, inside the
approximately 4.26 cm contact radius throughout. It is physically closer than
the anal pivot in every retained frame. However the absolute dot product of
its estimated normal and reference direction ranges from 0.00048 to 0.287.
The raw line/plane intersection used by ranking reaches roughly 4.91 metres.
That unstable score promotes the adjacent anal candidate. Its radial distance
crosses the contact radius; challenger confirmation then exposes false losses.
The previous router selects anal in 330 frames, has 28 Standard/Idle route
transitions and yields 369 Active / 93 Holding / 11 Returning snapshots.

Ranking now reuses the signal engine's existing conditioned, bounded axial
surface correction. It falls back continuously to finite-segment proximity at
grazing angles rather than dividing by a near-zero plane alignment. There is
no new angle veto, distance expansion or change to producer geometry. The
same capture and current Auto configuration (15 cm maximum distance, 250 ms
confirmation) yield 473 vaginal contacts, no route transitions and no release.
Measured L0 motion remains, rather than being held or filtered away.

A focused router sweep and native-parser regression retain the conditioning
case; the existing Alet regressions are included in the native-parser check.
No broad test sweep or checksum validation is needed for this change. This
establishes the selection/false-release correction for recorded inputs; it
does not independently establish physical rotation calibration or device
motion for Erika. The observed grazing normal is kept as measured rather
than changed merely to align with this single animation.
