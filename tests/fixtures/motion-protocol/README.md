# Fallen Doll framed stream fixtures

The three NDJSON files are the raw lines written by each edition's actual
`skeleton_stream.lua` module. A mocked UE callback supplies two participants:
reference bones `Penis01`, `Penis02`, `Penis09`, `M_Hips`, `M_Spine1`,
`L_Thigh`, `R_Thigh`; target bones `M_Gen`, `M_Clit`, `L_Labia`,
`R_Labia`. It also supplies a target frame and direct geometry. A model label
contains tab and control bytes to exercise JSON escaping.
The geometry uses `activity_window` L0 normalization and an empty target
translation mode, matching values used by the edition source catalogs.

Each file contains a two-participant active frame followed by `waiting`,
`inactive`, and `stopped` zero-participant frames. These are protocol
fixtures; the poses and clock values come from the mock and do not prove
behavior in the game.

Regenerate from the MotionBridge workspace:

```powershell
python -m pip install --target .tmp/protocol-lua-deps lupa
python D:\zhifu\Desktop\code\MotionBridge-GameMod\fallen-doll-demo\tools\test_skeleton_frame_runtime.py --lupa-dir .tmp/protocol-lua-deps --output-dir tests/fixtures/motion-protocol
```

The script executes each edition's Lua module, checks frame fields and failure
paths, then writes the original Lua NDJSON lines without JSON reserialization.
Its mock spool tracks bytes and checks that 64 MiB rotation logic runs only
after a complete flushed frame. The test lowers the configured limit to force
rotation, verifies a new session and frame sequence, and injects an open
failure to verify recovery.
Session IDs and wall-clock timestamps change on each run.
