# Adapter packages

Motion Bridge does not load game-specific DLLs. Game-side code exports geometry and contact semantics; Motion Bridge resolves the contact, calculates axes, and applies the user's device settings.

`fallen-doll/adapter.json` describes the bundled Fallen Doll adapter. It is descriptive metadata, not an executable plugin or a dynamically loaded settings file. Native bone mappings for other games are supplied in each public frame's `contactMapping`; changing the manifest alone does not change the runtime.

New games should send one complete `motion-frame/v1` JSON object per NDJSON line. The desktop runtime discovers motion streams beneath `%USERPROFILE%/.f8/studio/games/<game-id>/runtime/`. A manually selected file is available as an override for simultaneous sources. A source must contain a supported motion record; updating an unrelated diagnostic NDJSON file does not make it a motion source.

`motion-frame-v1.example.ndjson` is a complete single-frame fixture. Producers must use metres for positions and `[w, x, y, z]` for normalized quaternions. A producer sends only functional bones needed by the chosen contact profile; it must not repeatedly enumerate a complete game skeleton merely to satisfy Motion Bridge.

`motion-frame-v1.extended.example.ndjson` demonstrates native bone mappings, an explicit participant pair, a target contact surface, calibrated L0, an axis restriction, and an inactive update. The deliberately closer decoy participant must not override the explicit pair. With default linear mapping, the active example's axial position is 0.12 m in a 0–0.20 m range (L0 = 0.6 before user output processing).

See [the wire contract](PROTOCOL.md) for field semantics, capability negotiation, lifecycle, clock precision, and compatibility with older Fallen Doll producers. The [JSON Schema](motion-frame-v1.schema.json) describes structural validation; runtime checks additionally enforce cross-field relationships and unique participant/bone identities.

Game-specific code remains outside the Motion Bridge process: UE4SS Lua for Unreal, BepInEx for Unity, or an official game API when available. This keeps a bad adapter from crashing the device output process.
