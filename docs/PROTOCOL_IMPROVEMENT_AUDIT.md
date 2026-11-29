# Protocol and Mod improvement audit

Scope: MotionBridge working tree and the Demo, Playtest, and Legacy049 Mod source trees. Preserve existing local changes. No release, installation, or hardware behavior is implied by source tests.

## Acceptance requirements

| ID | Requirement | Required evidence | Status |
| --- | --- | --- | --- |
| A1 | Public and Fallen Doll input paths preserve the supported geometry, axis restrictions, calibration, and contact-frame semantics. | Equivalent input fixtures produce equivalent resolved frames and engine results. | Verified offline: `input_protocol_tests` compares all six raw axes using identical geometry from each Lua producer and its public equivalent. |
| A2 | Explicit contact pairs select the declared target participant, including duplicate bone names and absent targets. | Positive and negative parser-to-engine regression cases. | Verified: target and reference decoys, native M_Gen decoy, absent targets, unresolved slots, and conflicting reference constraints. |
| A3 | New Mod output has an unambiguous complete-frame boundary; old supported streams remain compatible. | Execute producer serialization and test split writes, incomplete input, and legacy input. | Verified: three real Lua serializers, delayed terminator, duplicate/index/count failures, and old unframed input. |
| A4 | Session, sequence, capture time, edition, and lifecycle semantics are documented and implemented. | Restart, duplicate/out-of-order, inactive, and missing-input tests. | Verified offline: session restart/replay tests and active/waiting/inactive/stopped Lua transitions. Clock precision is explicitly limited, as described below. |
| A5 | Schema, runtime validation, required capabilities, and adapter mapping describe the same contract. | Schema validation plus runtime acceptance/rejection and mapping tests. | Verified for documented supported fields: public/native mapping fixture, invalid input tests, seven Schema tests, and validation of 18 actual Lua records. |
| A6 | Source switching and diagnostics streams cannot silently mix participants or select an incompatible source. | Discovery and source-reset regression cases. | Verified: unrelated fresh diagnostic file, source switch mid-frame, truncate/regrow restart, oversized input recovery. |
| A7 | Demo, Playtest, and Legacy049 changes preserve their edition-specific identities and runtime behavior. | Separate producer/contract tests and source review for each edition. | Verified at source/offline level: each real producer runs separately; all six edition layout/gate scripts pass. Real games remain untested. |
| A8 | Missing action recognition is audited against available authoritative edition-specific catalogs; only evidenced fixes are made. | Reproducible coverage report, explicit unknowns, and targeted tests for fixes. | Verified against available sources: Demo/Legacy catalog isolation and canonical family fixes; remaining evidence limits recorded below. |
| A9 | Reported action/output mismatch is localized before changing action geometry or tuning. | A specific edition/action and recorded or live evidence at sampling, contact, raw-axis, and final-output stages. | Deferred by user; no per-action geometry or tuning changes in this work |
| A10 | Existing software regressions remain passing; no unrelated settings, releases, or installed files are changed. | Fresh builds/tests and final diff review. | Verified: actual app build, all six CTest targets, diff review; changes remain uncommitted source work. No installation or publishing performed. |

## Verification boundaries

- Synthetic and source-contract tests prove the cases they exercise, not in-game motion fidelity.
- Recognition coverage does not establish correct skeletal binding, calibration, or physical-device execution.
- Demo, Playtest, and Legacy049 results must be reported separately.
- Unknown bone mappings, stages, or action identities remain unresolved until supported by evidence.

## Evidence log

Independent verification on 2026-09-29:

- `MotionBridge` application build succeeded with Qt 6.8.3 and MinGW 13.1.
- All six CTest targets passed: core, release version, Intiface protocol, device router, realtime routing, and input protocol.
- `input_protocol_tests` also consumed freshly generated `.tmp/protocol-acceptance-fixtures`, independently of the checked-in fixtures: 516 checks passed. Checks include setup assertions; this is not a count of distinct scenarios.
- `tests/adapter_schema_tests.py`: seven tests passed. The framed schema also accepted all 18 records freshly emitted by the three actual Lua modules.
- `test_skeleton_frame_runtime.py` runs real serializer modules with mocked UE interfaces. It covers control-character escaping, lifecycle flushes, nil-return write/flush failures, complete-frame rotation, session reset, reopen failure recovery, and disabling rotation.
- All three editions' runtime module-layout scripts and action-gate scripts passed. The structural frame-protocol test passed.
- `test_build_hanime_identity_data.py`: six tests passed. `test_hanime_lua_edition_coverage.py` executed actual Demo and Legacy catalogs/resolvers and verified the counts and isolation below.
- `git diff --check` passed for MotionBridge, Demo, and Playtest. Legacy049 is a separate directory without a Git repository.

The application binary, integration-test executable, and final CTest log are retained under ignored `out/protocol-verification/`; this is a verification output, not a portable release package. The source fixtures and reproduction instructions are tracked in `tests/fixtures/motion-protocol/`.

## Recognition audit result and limits

The reproducible script is `../MotionBridge-GameMod/fallen-doll-demo/tools/audit_hanime_edition_coverage.py`; its current report is `../MotionBridge-GameMod/fallen-doll-demo/data/hanime-edition-coverage-audit.json`.

- Demo and Legacy each retain 217 families and 1,178 direct Montage keys, plus their 717 table aliases and 118 AnimIDs. These are catalog counts, not confirmed playable-action counts.
- Nine ambiguous Montage keys still require an exact AnimID. Ten families without direct Montage entries remain conditional on exact HManager family identity; no missing mappings were invented.
- The Demo/Legacy runtime catalogs no longer merge the old Playtest sidecar. Twenty-one shared Montage keys formerly shadowed by a different family are covered by the Lua regression test.
- The generator resolves a unique normalized family match against the authoritative Demo table: nine Montage records belonging to three families no longer have orphan metadata due to `Deepone`/`DeepOne` casing. Generated Demo JSON/Lua and Legacy Lua were regenerated, not manually patched.
- Current Playtest's real Lua merge contains 699 families and 4,404 Montage keys. The older Playtest sidecar stored in the Demo tree has different counts; these must not be interchanged. Playtest's current UE5.7 TableHAnim extraction is unavailable for an independent completeness comparison, so this does not prove all playable actions are recognized.

## Compatibility and runtime boundaries

- Updated Mod frames use explicit participant counts/indexes and a terminator. Older streams still use the existing timestamp/coalescing path; they cannot retroactively gain complete-frame guarantees.
- Public `outputAxes: []` explicitly disables every axis. Historical Fallen Doll serialization used an empty list for an unspecified restriction; its compatibility path retains that default instead of disabling older profiles.
- `contactMapping` is an implemented in-band mapping. The manifest remains descriptive metadata; editing `adapter.json` alone does not reconfigure runtime bones.
- Lua `sampleUnixMs` has one-second precision and is labeled `wall_seconds`. The receiver retains capture metadata separately from its own output/safety clock. High-resolution in-game sample timing is not claimed.
- Per-action geometry/tuning changes and real-game/hardware fidelity verification were deferred by the user. No action-specific calibration was guessed.

## Reproduce software verification

From the MotionBridge root, configure a fresh ignored build directory (do not reuse an archived CMake cache):

```powershell
$env:PATH = "$PWD\.toolchain\qt-tools\Tools\mingw1310_64\bin;$PWD\.toolchain\qt\6.8.3\mingw_64\bin;$env:PATH"
cmake -S . -B out/protocol-build -G "MinGW Makefiles" -DCMAKE_CXX_COMPILER="$PWD/.toolchain/qt-tools/Tools/mingw1310_64/bin/g++.exe" -DCMAKE_PREFIX_PATH="$PWD/.toolchain/qt/6.8.3/mingw_64" -DMOTION_BRIDGE_BUILD_TESTS=ON
cmake --build out/protocol-build -j 4
ctest --test-dir out/protocol-build --output-on-failure
```

Python checks require test-only `jsonschema` and `lupa` packages; neither is a runtime application dependency. With those available, run `python tests/adapter_schema_tests.py`, then the Mod runtime fixture generator as documented beside the fixtures. Pass the generated fixture directory as the optional argument to `input_protocol_tests.exe` to test current producer output rather than stored samples.
