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
