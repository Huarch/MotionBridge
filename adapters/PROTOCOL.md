# Motion input contract

## All-contact experiment streams

An adapter can declare `contactSelection: "all"` and require `all-contacts/v1`.
This means `action.active` covers the local experiment, including preparation,
main, Special and ending sections. The action ID/category/phase are diagnostic
metadata and do not select a body part. Experiment exit still publishes an
inactive frame. Do not open the experiment gate from unrelated room animations.

Each participant supplies all its declared `targetFrames`, and optionally
`referenceFrames`. A reference frame declares `referenceOriginBone`,
`referenceDirectionBone`, `referenceTipBone`, `referenceSupportBone`, optional
`referencePlane`, `outputAxes`, `l0Normalization` (`reference_length` or
`activity_window`), and the existing calibrated `axisFallback` format. Keep
native names and send each unique bone once. Multiple appendages remain
separate reference candidates on the same actor. Stable keys identify concrete
actor components across sections and change when an actor is replaced.
An explicit target `mode: "point"` requires only `sourceBone` and `originBone`.
It carries a known position with no calibrated surface orientation; rotational
output remains unavailable. The other modes still require their landmarks.

The consumer selects geometric contact across the supplied surfaces/references,
applies part exclusions and maximum distance, and routes Standard, Driven or
Auto. An all-contact packet cannot contain action-specific `contactPairs`.
Missing positions/reference geometry are invalid input, not proof of no contact.
The no-contact delay uses valid sample time and resets after a source gap or a
change in the admitted participant/rig/contact inventory. A failed participant
must not be silently omitted to produce a smaller, apparently complete group.
All-contact native `skeleton_frame_end` records retain `contactSelection: "all"`
when waiting or stopped, including zero-participant records.
Legacy packets without this capability retain their existing action mappings.

See `motion-frame-v1.all-contacts.example.ndjson`. Driven is a live relative-pose
response with a displacement anchor, velocity follow, springs, damping,
boundary stiffness and bounded speed. It never generates an autonomous wave
after source loss. Its normalized response is an independent implementation
inspired by SR6Control v3; it does not move objects in the game.

## Independent body pose for Driven

A participant may additionally declare `drivenPose` with `rootBone`,
`targetBone`, `upAxis` and `rightAxis`. Both bones are real world poses in that
participant's `bones` array; their names must differ. Axis values are signed
`local_x`, `local_y` or `local_z`, with distinct up/right dimensions. A native
Fallen Doll participant carries the same object in its trailer. The field is
optional; old consumers may ignore it.

MotionBridge creates a virtual reference in the selected target's root space.
The initial target defines its center and basis. Configurable reference length
scales L0; existing lateral/angular ranges scale the other axes. Incremental
quaternion rotations accumulate angular motion in this initial basis, avoiding
absolute-angle branch cuts. No virtual actor or bone is sent back to the game.
`drivenTargetParticipant` selects a body independently of physical reference
selection. A producer must still enforce experiment/world/ownership/body gates
and complete-frame boundaries. Missing required body poses stop acceptance.

This source permits single-character Driven and Auto fallback without a real
shaft/target pair. It reports body motion, not actual contact or toy geometry.
Standard retains its real-contact route. Auto still requires valid evidence of
no contact and its configured delay, confirmation and minimum mode duration.
Without a declared body pose the original pair-based Driven remains compatible;
a declared but invalid pose cannot silently switch to another reference source.

## Responsibilities and coordinates

The producer identifies the active action and exact participants, reads their functional bones, and declares contact semantics. The consumer validates a complete sample, resolves its contact, calculates motion, and applies user output settings. Recognition alone does not prove the contact mapping or resulting motion is correct.

All positions in a frame share one world coordinate system and are measured in metres. Quaternions are normalized rotations in `[w,x,y,z]` order, consistent with those positions. A producer with a different basis must convert both positions and rotations coherently. No implicit centimetre conversion is performed on public bone positions. The legacy `axisFallback.lengthCm` field is explicitly centimetres.

The six output axis names are `L0`, `L1`, `L2`, `R0`, `R1`, `R2`. An input axis declaration limits the calculated output; it does not add device transport capabilities. In particular, the current Intiface route sends its selected linear feature, while USB/Wi-Fi TCode can carry all six axes.

## Public complete frames

`motion-frame/v1` is one complete JSON object per NDJSON line. Required fields are `schema`, `gameId`, `sequence`, `monotonicUs`, `action`, and `participants`. `sequence` and `monotonicUs` are nonnegative integers; zero is valid. Use integers at most `9007199254740991` for interoperable JSON numeric handling.

Use a new nonempty `sessionId` for every producer restart. Keep `sequence` increasing within the session. `monotonicUs` is the producer's capture clock in microseconds, not a receiver clock or a counter multiplied by a nominal frame period. Device timeout and return timing use the receiver's own elapsed clock; cross-process timestamps must not be subtracted without clock synchronization.

`action.active` is a boolean. `action.id` and `action.category` identify the current action. Optional `state` is one of `active`, `inactive`, `waiting`, `stopped`, or `error`; `reason` explains a non-active state. Non-active updates can have an empty `participants` array. Publish a state transition promptly rather than leaving the receiver to infer every transition from a timeout. A crashed producer still requires timeout handling.

Each participant has a nonempty unique `stableKey` and an array of uniquely named bones. `participantTag`, `participantSlot`, `catalogId`, `role`, and `skeletonId` provide additional identity and selection metadata. Stable keys distinguish simultaneous actors, including actors sharing the same skeleton. They are session-scoped and must not be recycled for a different live actor.

The receiver limits a line to 4 MiB, a public frame to 64 participants, and each participant to 512 bones. Oversized lines are discarded through the next newline so their tail cannot be interpreted as a new record. These are defensive limits, not recommended sample sizes; export only functional bones.

## Functional mapping and contact selection

Optional root `contactMapping` supplies `originBone`, `directionBone`, `tipBone`, `supportBone`, and `targetBone` in the producer's native bone names. Omitted fields use the existing functional names `Penis01`, `Penis02`, `Penis09`, `M_Hips`, and `M_Gen`. This in-band mapping is the supported extension point; the descriptive `adapter.json` is not loaded as runtime configuration.

`contactBones` is an ordered list of candidate contact bone names. `contactPairs` narrows those choices for a reference participant:

```json
{"reference":{"stableKey":"reference:1"},"target":{"stableKey":"target:1","bone":"entrance"}}
```

A reference can instead use `participantSlot`. A target may also declare `participantTag` and/or `catalogId`. Every supplied identity constraint must match. A missing explicitly named target must not be replaced by a different nearby actor. Without explicit identity, priority and distance selection remain available for older producers. A `semantic` label describes the contact; it does not authorize guessing a bone name.

Participant `targetFrames` describes a contact surface using `sourceBone`, `originBone`, `forwardBone`, `leftBone`, and `rightBone`. Supported oriented modes are `plane_normal`, `axis_tangent`, `plane_intersection`, `foot_surface`, and `hand_surface`. `translationMode: "plane_intersection"` additionally requests surface intersection for translation. These bone references remain native names. Selecting a target must select its corresponding contact frame before motion calculation.

`mode: "hand_surface"` declares an individual `right_hand` or `left_hand`.
The wrist origin and two actual palm knuckles form a finite triangle; optional
`contactSegments` adds up to 32 explicit pairs of adjacent finger-bone names.
Contact is the minimum distance between these bounded regions and the finite
reference segment. It uses the existing radius and maximum-distance limits.
Missing declared joints reject the hand candidate. The signal follows the
stable palm centroid, independently of the closest point used for contact:
sliding or bending a finger must not pin L0 to a reference endpoint. In
all-contact mode, palm L0 measures real displacement about its initial offset
before clipping, at reference-length scale unless the existing preference
controls request expansion. Explicit calibrated L0 ranges retain priority.
No action name, fixed world offset or fabricated periodic motion is involved.

`mode: "foot_surface"` opts a declared `right_foot` or `left_foot` into finite area contact. The live ankle origin and the two forefoot landmarks define a bounded triangle; the reference remains a finite shaft segment. Selection, contact admission and translation use the closest point on that triangle, rather than measuring only the ankle pivot. The ankle-to-forward direction and lateral landmarks define foot orientation. Missing or degenerate landmarks reject that candidate; no unbounded plane or enlarged distance limit substitutes for the region. Each foot is independent; a `secondaryOriginBone` or relocated `originMode` is not supported by this mode. Other modes keep their existing signal origins and contact rules. This skeletal approximation is not full mesh collision.

Public and Fallen Doll inputs validate declared contact models with the same rules: known fields must have the declared types, calibrated orientation axes must be complete and distinct, and paired L0 limits must increase. A participant cannot declare two frames for the same source bone. Missing sampled direction bones are allowed; a malformed declaration is rejected rather than silently changing the calculation. Older Fallen Doll records may omit contact frames or use a null placeholder.

An entrance frame may explicitly declare `contactSemantic: "vaginal_origin"` together with plane intersection. This selects the vaginal contact model: L0 uses the live reference-axis length unless an adapter supplies an explicit calibrated L0 range; L1/L2 use shaft-local transverse displacement normalized by that same length. Rotation uses the relative entrance frame and reference basis, without an activation-frame zero. Swing is removed before calculating axial twist; opposite surface normals and the half-turn symmetry of the lateral line are equivalent. The initial normal chooses the nearest reference hemisphere; subsequent samples preserve its reference-local branch across 90 degrees. The plane-intersection alignment threshold does not invalidate rotation. Missing or degenerate direction data, including an ambiguous antipodal swing, holds and then returns only rotations while available positions continue. `ContactStatus.rotation_valid` distinguishes current geometry from held/returning rotations. Declare a rig-verified rigid `orientationBone` and signed axes where available. A torso plane is only a body-orientation estimate and must not be assumed to represent an anatomical entrance direction; deforming surface bones are likewise unsuitable as an unverified substitute. Reliable contact motion is the intended domain, not unrestricted body revolutions. Unknown optional contact semantics retain the generic model. A bone alias or action name never opts into this model.

`anal_origin` and `mouth_origin` select the corresponding entrance model with the same independent position/orientation handling. A mouth frame can declare `orientationOriginBone` as a rigid head origin and use `orientationLeftBone`/`orientationRightBone` for the eyeball origins (older declarations reuse `leftBone`/`rightBone`): head-to-eye-midpoint defines the face direction, independently of the jaw contact point. This is a geometric direction estimate; its anatomical offset and in-game validity still need edition-specific checks. It takes priority over lip-surface orientation.

`originMode: "lateral_midpoint"` explicitly locates a physical contact at the midpoint of `leftBone`/`rightBone`. Updated mouth catalogs use the lip corners for this position, keeping the jaw pivot only as the source identity. Separate `orientationLeftBone`/`orientationRightBone` carry eye landmarks when confirmed. A missing eye direction degrades rotations; a missing required lip position holds the contact instead of using the jaw pivot. Older declarations retain their bone origin. `originOffsetMeters` may declare a measured three-component offset in the origin bone's local frame; no unmeasured rig offsets are inferred. Position/orientation bindings and travel calibration include these origin declarations. Mouth centers and rig direction offsets still need in-game visual calibration.

An entrance may explicitly declare `contactInteriorBone` to describe a finite contact channel from its physical opening to that sampled inner landmark. Contact distance is the shortest distance between this channel and the finite reference segment, using the existing reference radius and maximum-distance limits. Selection and signal acceptance share this geometry. L0, transverse translations and rotations continue to use the physical opening; the inner point does not replace their origin. Both endpoints are required: missing opening landmarks or a missing inner landmark cannot silently fall back to a point. Other surfaces and entrances without this field keep their existing contact model. This declaration describes a rig, never a particular action or phase.

`right_hand`, `left_hand`, `right_foot`, `left_foot`, `right_breast_contact`, and `left_breast_contact` select surface contact. The surface normal is not treated as an insertion axis. Hands/feet retain the longitudinal tangent defined by their lateral landmarks and surface normal for swing, including rotation within the surface; their radial normal supplies twist. Breasts use the closest shaft direction in the surface for swing and their declared lateral tangent for twist. `orientationBone`, `orientationUpAxis`, and `orientationRightAxis` can instead supply an explicitly calibrated rigid-bone basis. That declaration must be complete and its signed axes distinct; it takes priority over surface landmarks.

Held contact rotations expire after the hold/return interval. Restored geometry starts from its current angle rather than unwrapping against an expired angle. Demo and Playtest samplers keep a declared target contact when at least one source/origin position pair can be read, and emit only successfully read bones. Missing orientation landmarks and unselected-side candidates therefore reach the engine's rotation/selection degradation paths. References and older contracts without target frames still require their complete bone set. An explicitly required secondary contact remains an engine constraint; its absence never silently enables a single-sided contact.

Explicit inactive/stopped frames reset angular continuity, gain envelopes and live travel learning while preserving the existing output hold/return path and cached travel profiles. A brief waiting/error frame retains bounded continuity, so a transient sampling gap does not reverse a rotation crossing its representation seam.

Surface L0 retains the legacy input window unless the adapter supplies `l0MinMeters`/`l0MaxMeters` on the selected frame, root direct calibration, or explicit reference-length normalization. Root direct calibration has highest priority, followed by the selected contact's calibrated range. The historic Alet Hand01/02/03 declaration preserves 0.08–0.27 metres and its declared right-hand axes. Historical runtime/replay confirmation was recorded for Hand01; the inherited Hand02/03 declarations and their use in current editions do not establish fresh runtime validation. This range is not a universal physical shaft length. All declared contact models use shaft-local transverse positions, avoiding axial leakage into surge/sway.

An explicit `secondaryOriginBone` on a surface contact requests the midpoint of two simultaneous contacts on the selected participant. If that required position is unavailable, the contact is held/returned rather than silently switching to one side. Merely emitting both side candidates never requests averaging: priority, contact pairing, and selection locking still determine the primary contact. Contact-basis fields are included in the binding identity so held rotations cannot cross different sides or calibrations.

Root `directGeometry` supports a `referencePlane`, L0 normalization/calibrated minimum and maximum in metres, `l0Inverted`, `outputAxes`, and an optional axis fallback. A calibrated maximum must exceed the minimum. L0 inversion composes with the user's inversion override. An explicit axis list is authoritative; unknown names are invalid. Optional `targetBasis.up` and `targetBasis.right` declare signed local axes (`+local_x`, `-local_x`, `+local_y`, `-local_y`, `+local_z`, `-local_z`) for the single-bone orientation fallback. A selected contact surface takes precedence. Surface landmarks describe geometry, not a full skeleton.

In all-contact streams, `activity_window` uses the reference length only as its initial L0 scale. After six consistent half-strokes, or the existing complete-loop observation window, measured axial travel defines the source interval (10–90% by default). This normalization is independent of the optional preferred device interval; preferred travel is applied within that normalized source scale. Reversals must exceed 0.5 mm and accepted half-strokes must span at least 2 mm. A stationary pose, one-way drift or sub-threshold jitter cannot establish a window. Learned mappings blend over 500 ms, reset with the binding, and retain rotation-dominance suppression. Legacy action-mapped streams keep their previous physical-scale behavior. Contact distances and hold/return timers do not depend on the learned L0 scale.

## Curved reference chains, decoupled scales, and single-solve geometry (`reference-chain/v1`)

A `referenceFrames` entry may optionally declare:
- `referenceChainBones`: an ordered array of 2–8 native bone names (root to tip, no consecutive duplicates) describing a finite piecewise-linear centerline. When all declared chain bones are present in the sample, MotionBridge evaluates contact distance, arc-length projection, local smoothed tangent, and a Rotation Minimizing Frame (RMF / parallel transport from the declared body plane) once into a shared `ContactObservation` consumed by both `ContactRouter` and `MotionEngine`. If any optional chain bone is missing, the reference falls back cleanly to its 2-point `origin → tip` segment. When `referenceTipPositionMeters` is present and the final chain bone matches `referenceTipBone`, the calibrated mesh tip replaces the final joint position.
- `referenceId`: a stable string identifying an individual appendage on multi-appendage actors.
- `referenceRadiusMeters`, `referenceAxialSpanMeters`, `referenceLateralSpanMeters`: positive physical scales decoupling contact radius, L0 axial span, and L1/L2 lateral span from total centerline arc length. When `referenceAxialSpanMeters` is declared on an all-contact `reference_length` stream, L0 anchors to the first contact arc position at 1:1 physical scale from frame 1, shifting inward only if a stroke clips past `[0, 1]`, while leaving gain expansion strictly under the user's Preferred Travel setting.

In all-contact streams, presentation-only `action_phase` changes do not reset the source timeline or trigger output soft-start as long as the physical contact binding remains continuous.

## Compatibility and required capabilities

Optional `capabilities` advertises features. `requiredCapabilities` lists features necessary to interpret a frame correctly. Recognized feature identifiers are `contact-pairs/v1`, `target-frames/v1`, `direct-geometry/v1`, `contact-mapping/v1`, `lifecycle/v1`, `all-contacts/v1`, and `reference-chain/v1`. Unknown optional fields can be ignored. Unknown required capabilities are rejected rather than silently approximated.

Existing v1 frames without capability declarations remain supported. Producers should require the features whose omission would select a different actor or calculate different geometry. Schema version changes are distinct from Mod release versions. An exporter version is useful diagnostics but is not a capability negotiation mechanism.

## Fallen Doll compatibility stream

Existing `fallen-doll-ue-world-v1` records use `type: "skeleton_binary"` despite carrying JSON bones. Older records contain one participant per line, grouped by `timestampMs`; this legacy format has no reliable complete-frame marker.

Updated producers add `sessionId`, `frameSequence`, `frameParticipantCount`, and `frameIndex` to participant records, and finish a sample with a `skeleton_frame_end` record containing `sessionId`, `frameSequence`, `participantCount`, and `state`. The consumer must wait for the terminator and validate count and identities before publishing. Incomplete samples must never be joined to a different session or frame. Lifecycle terminators can describe a frame with no participants.

Historical Fallen Doll serializers emit `outputAxes: []` when no axis restriction was supplied. The Fallen Doll compatibility reader retains the old unrestricted default in that case. Public `motion-frame/v1` uses the explicit empty-list meaning (all axes disabled); producers must not transfer the old placeholder convention to the public protocol.

`sampleUnixMs = os.time() * 1000` and `clockKind: "wall_seconds"` remain diagnostics with **one-second resolution**. They cannot measure 20 ms arrival jitter. No CPU-time clock is presented as capture wall time.

Demo/Playtest additionally attempt a contextual `UGameplayStatics.GetRealTimeSeconds` call. When available, all records in a sample carry the same `captureMonotonicUs` and `captureClockKind: "ue_world_real_seconds"`. This is world-relative engine time, expressed in microseconds; it does not promise microsecond precision or a globally monotonic epoch. The provider needs edition-specific runtime verification. Missing/invalid reflection results omit the source clock. `nominalIntervalUs` declares the sampling cadence; when only nominal timestamps are available, the consumer marks them `nominal_sampling` rather than measured time. Public frames retain their producer `monotonicUs` clock and may declare `nominalIntervalUs`.

The desktop retains source-timed samples and maps their clock to receiver time using a bounded history of arrival offsets. A short buffer adapts to observed delivery batches; six axes interpolate at one source time instead of discarding the intermediate points. Unknown-clock legacy records keep their direct path. A clock restart, source/contact switch, or explicit stop invalidates history. No motion beyond the last measured point is extrapolated; stream-loss hold/return remains authoritative. Buffering adds bounded latency and cannot recover animation points that were never sampled.

Reconstruction uses shape-preserving cubic Hermite segments with neighboring measured points and nonuniform source intervals. Interior slopes use the PCHIP weighted harmonic rule; a measured extremum or stationary segment has zero slope, and values remain between that segment's endpoints ([algorithm reference](https://docs.scipy.org/doc/scipy/reference/generated/scipy.interpolate.PchipInterpolator.html)). All six axes and contact measurements share the same playback time, while retaining their independent sampled trajectories. Two-point history falls back to a straight segment; the newest endpoint slope uses available history only. Arrival-offset or buffer-delay changes can temporarily hold the playback cursor but never move it backwards. This reconstruction does not add unmeasured cycles, calibrate hardware acceleration, or override configured output protection.

Native `hanimePhase` and optional public `action.phase` distinguish logical stages of the same action. A stage change separates angular continuity, gain envelopes, travel profiles and buffered trajectories. The engine also observes normalized physical axial reversals using capture time, with a 0.5% reversal threshold and a 120 ms stationary threshold. Snapshots expose direction, the sampled extremum timestamp and a cycle period only after a repeated turn; this observation never predicts unmeasured motion or generates auxiliary axes from L0. Nominal timing is marked estimated and unclocked legacy inputs have no cycle timing. Travel-learning transitions use the same source clock, resetting live timing state when that clock changes.

For declared physical contact models, auxiliary output continuously smooths small changes about its current measured offset before user tuning. A time-based 40 ms response blends continuously toward direct following as the position error approaches 0.0025; it never accumulates displacement behind a release threshold. Uniform slow drift remains continuous, a constant twist at 90/100 remains there, and strong measured movements pass directly. Raw axes retain geometry. Contact/stage/clock resets clear filter state; rotation loss bypasses smoothing so the existing bounded orientation return remains authoritative. These constants are numerical policy rather than per-rig noise measurements; L0 and cross-axis relationships are not synthesized.

Device output observes unquantized positions even when equal integer targets are skipped. USB and automatic Intiface timed-position commands derive their movement duration from the quantized target difference and the fresh signed trajectory velocity, with nominal output time as a lower bound. Timing is independent per axis; idle time is not counted as moving time, and reversals use fresh velocity. TCode intervals use positive signed 32-bit millisecond integers rather than a fixed 999 ms ceiling ([protocol reference](https://buttplug.io/stpihkal/protocols/tcode/)). Automatic Intiface duration may exceed 100 ms and is clamped to the device's advertised range; the existing manual 50-100 ms override remains explicit. Integer targets use 0.1 device-unit rounding hysteresis to suppress boundary chatter. UDP still refreshes all axes, but repeated targets carry their remaining arrival time instead of restarting a short interval. Stops and reconnects clear timing state. These are sender-side timing guarantees; they do not establish device arrival time, physical resolution or hardware acceleration limits.

Updated Mods bound spool growth with `skeleton_spool_max_bytes` (default 64 MiB; zero disables rotation). A completed, flushed frame may schedule rotation; the next sample reopens a fresh spool while preserving the active `sessionId` and monotonic `frameSequence` so continuous contact tracking is not reset mid-experiment. The receiver checks the first record as well as file size to detect restart/rotation even when the replacement has already grown past the old read offset. No partial sample may carry across that boundary.

Demo, Playtest, and Legacy049 keep separate recognition and skeleton data. Common framing does not imply equal action coverage or interchangeable bone mappings. Retain edition/runtime identity in diagnostics and never infer one edition's runtime validation from another edition's tests.

## Verification

Validate structural examples against `motion-frame-v1.schema.json`, then exercise the real serializer, reader, contact resolver, and engine together. Important cases include native mappings, same-name bones on multiple actors, absent explicit targets, split writes, incomplete frames, lifecycle transitions, producer restart, old-format streams, and unsupported required capabilities. Schema validation does not establish in-game or physical-device fidelity.
