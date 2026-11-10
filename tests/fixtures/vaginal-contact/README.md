# Vaginal contact wire fixtures

These are synthetic poses serialized by the actual edition Lua modules, with a fixed mock clock. They are not game recordings or device measurements.

- `demo.ndjson`: Demo Alet's live labial-midpoint position and rigid `M_Gen` direction contract.
- `playtest-alet.ndjson`: the separately verified Playtest Alet midpoint/direction contract.
- `playtest-ada.ndjson`: Playtest ADA's separate lowercase `gen` target contract.

Regenerate them with `fallen-doll-demo/tools/test_vaginal_contact_model.py --output-dir <this directory>` from MotionBridge-GameMod. The producer test loads the real catalogs and stream serializers; `input_protocol_tests` verifies that native bone names and the explicit `vaginal_origin` semantic reach the geometry engine without requiring a software normalization setting.
