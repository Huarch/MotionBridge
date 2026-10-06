# Contact model wire fixtures

These ten three-record samples exercise mouth, anal, hand, foot and breast
contacts separately in Demo and Playtest. They are emitted by each edition's
actual Lua contract and skeleton serializer, with **synthetic bone transforms**
and mocked scheduling/file output. They are not game captures or device tests.

Regenerate from the adjacent GameMod source workspace:

```powershell
python ../MotionBridge-GameMod/fallen-doll-demo/tools/test_contact_models.py --output-dir tests/fixtures/contact-models
```

The C++ input protocol suite replays the framed samples, checks native contact
declarations and compares the native and public input paths through MotionEngine.
These samples use Alet's catalog in each edition. The Lua harness separately
checks declaration coverage for Demo's two and Playtest's ten catalogs; that
check does not prove every character's sampled runtime geometry.

`hand` uses the historically declared AletMale_Hand02 right-hand basis and
8–27 cm L0 window. Only the declared right hand receives that action override.
`mouth` uses Alet's head/eye direction landmarks. Surface samples retain both
side candidates in catalog order; their presence does not enable averaging.
