# All-contact fixtures

`fallen-doll-demo.ndjson` and `fallen-doll-playtest.ndjson` are generated with
the real edition samplers/serializers and synthetic bone values. Demo covers
preparation/main/ending; Playtest covers preparation/main/Special. They check
protocol and selection behavior, not live-game compatibility.

`demo-desktop-oblique.ndjson` contains three complete native frames selected
from a real Demo Desktop Alet/male formal vaginal capture on 2026-11-10. The
tester distinguished that phase from the preceding preparation. Frames span
low, median and high entrance-plane alignment in the measured final 240-frame
window. Actor identifiers, absolute positions and timestamps are normalized;
bone-relative positions, rotations and contact declarations are retained.
The fixture checks that an oblique landmark plane cannot veto physically valid
positional contact or a valid orientation. The integration test also replays
these unchanged bones with the rigid entrance declaration from the real Demo
serializer fixture, verifying that the old torso-plane tilt no longer saturates
R2. This amended declaration is a calibration replay, not a new game capture.
Position-only declarations still keep unsupported rotations neutral. This is
not a timing, other-scene, VR or physical-device acceptance test.

`demo-desktop-transition.ndjson` retains two contiguous clips (original
sequences 185-205 and 335-535; 222 complete frames) from the subsequent
34-bone Demo Alet/male capture. It contains the two competing entrance
contracts and only their actual required bones; no missing anal-ring bones
are synthesized. Actor identities, absolute origin and wall-clock timestamps
are normalized. The measured inter-frame capture intervals, intervening gap,
relative positions, rotations and original reference declaration are retained.
The first clip contains a large pose change near the reported preparation/main
transition; that capture had no numeric stage diagnostics, so the exact state
boundary is unknown. The later main clip reproduces false losses and L0/L1/R2
jumps when selecting the neighbour with the short proximal axis. The test
applies the real producer's revised base-to-tip direction to unchanged poses:
all 201 later frames remain vaginal contacts, with bounded raw steps. This is
recorded-data replay, not a new game/VR/device acceptance test.

`demo-erika-grazing.ndjson` retains the first 70 complete frames of the Demo
Desktop Erika/MaleB capture saved on 2026-11-10 after the earlier Mod updates.
It keeps the two competing entrance contracts and their actual required
bones, with identifiers, absolute origin and wall clock normalized. Relative
poses, rotations, source intervals and `experiment:4` phase remain unchanged.
The vaginal midpoint is the closer finite-segment candidate throughout, while
its estimated normal grazes the reference. Raw plane-intersection ranking
promoted the farther anal candidate and caused false contact losses. The test
requires stable nearest-entrance selection and continuing measured L0 motion;
it does not assert a new rotational calibration or physical-device outcome.

`demo-erika-orbit.ndjson` contains 111 complete, unmodified Demo Desktop
Erika/MaleB frames (sequences 150-260) captured on 2026-11-10. The user
identified this rotating motion as vaginal contact. The physical rim moves
outside the point-contact radius while the inner M_Gen landmark remains
inside; the old rule switches to the neighbouring opening and enters return.
The test replays the same bones with the producer's explicit finite-channel
declaration. It requires continuing vaginal contact and measured L0 motion,
not per-action positions or an extended return timeout. This is recorded-data
validation, not physical-device or other-edition verification.
