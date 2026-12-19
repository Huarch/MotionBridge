#!/usr/bin/env python3
"""Replay a recorded motion.ndjson into MotionBridge's live spool for visual inspection.

Keep hardware output disarmed in MotionBridge while replaying to inspect the
3D preview, axis targets, contact routing, and signal monitor without launching
the game.
"""

from __future__ import annotations

import argparse
import json
import os
import sys
import time
from pathlib import Path


def default_spool_path() -> Path:
    exact = os.environ.get("FD_TCODE_RUNTIME_DIR", "").strip()
    if exact:
        return Path(exact) / "fd-skeleton.ndjson"
    games_dir = os.environ.get("F8STUDIO_GAMES_DIR", "").strip()
    if not games_dir:
        profile = os.environ.get("USERPROFILE", "").strip() or "."
        games_dir = str(Path(profile) / ".f8" / "studio" / "games")
    return Path(games_dir) / "fallen-doll" / "runtime" / "fd-skeleton.ndjson"


def resolve_input_path(raw: str) -> Path:
    path = Path(raw)
    if path.is_dir():
        candidate = path / "motion.ndjson"
        if candidate.is_file():
            return candidate
    if not path.is_file():
        raise FileNotFoundError(f"Capture file not found: {path}")
    return path


def load_frames(path: Path) -> list[list[dict]]:
    frames: list[list[dict]] = []
    current: list[dict] = []
    with path.open("r", encoding="utf-8") as handle:
        for line in handle:
            text = line.strip()
            if not text:
                continue
            packet = json.loads(text)
            current.append(packet)
            if packet.get("type") == "skeleton_frame_end":
                frames.append(current)
                current = []
    if current:
        frames.append(current)
    return frames


def frame_interval_seconds(frame: list[dict], prev_us: int | None, forced_fps: float | None, speed: float) -> tuple[float, int | None]:
    end = frame[-1]
    cur_us = end.get("captureMonotonicUs")
    if not isinstance(cur_us, (int, float)):
        for pkt in frame:
            if isinstance(pkt.get("captureMonotonicUs"), (int, float)):
                cur_us = pkt["captureMonotonicUs"]
                break
    cur_us_int = int(cur_us) if isinstance(cur_us, (int, float)) else None
    if forced_fps and forced_fps > 0:
        return 1.0 / forced_fps, cur_us_int
    if prev_us is not None and cur_us_int is not None and cur_us_int > prev_us:
        dt = min(0.25, (cur_us_int - prev_us) / 1_000_000.0)
    else:
        nominal_us = end.get("nominalIntervalUs") or 20_000
        dt = max(0.005, min(0.25, float(nominal_us) / 1_000_000.0))
    return dt / max(0.05, speed), cur_us_int


def write_inactive_frame(out, session_id: str, seq: int) -> None:
    now_ms = int(time.time() * 1000)
    packet = {
        "type": "skeleton_frame_end",
        "sessionId": session_id,
        "frameSequence": seq,
        "timestampMs": now_ms,
        "sampleUnixMs": now_ms,
        "clockKind": "wall_seconds",
        "participantCount": 0,
        "state": "inactive",
        "reason": "replay_finished",
        "contactSelection": "all",
    }
    out.write(json.dumps(packet, separators=(",", ":")) + "\n")
    out.flush()


def main() -> int:
    parser = argparse.ArgumentParser(description="Replay a recorded motion.ndjson into MotionBridge.")
    parser.add_argument("capture", help="Path to motion.ndjson or a capture folder containing motion.ndjson")
    parser.add_argument("--target", type=Path, default=None, help="Target fd-skeleton.ndjson path")
    parser.add_argument("--speed", type=float, default=1.0, help="Playback speed multiplier (default: 1.0)")
    parser.add_argument("--fps", type=float, default=None, help="Override frame rate in Hz")
    parser.add_argument("--loop", action="store_true", help="Loop playback until Ctrl+C")
    parser.add_argument("--max-frames", type=int, default=0, help="Stop after N frames (0 = all)")
    args = parser.parse_args()

    source = resolve_input_path(args.capture)
    target = args.target or default_spool_path()
    frames = load_frames(source)
    if not frames:
        print(f"No frames found in {source}", file=sys.stderr)
        return 1

    target.parent.mkdir(parents=True, exist_ok=True)
    session_id = f"replay-{int(time.time() * 1000)}"
    print(f"Replaying {len(frames)} frames from {source} -> {target} (speed={args.speed}x, loop={args.loop})")
    print("Keep device output DISARMED in MotionBridge for visual-only inspection. Press Ctrl+C to stop.")

    seq = 1
    written = 0
    base_mono_us = time.monotonic_ns() // 1000
    with target.open("w", encoding="utf-8", buffering=1) as out:
        try:
            while True:
                prev_us: int | None = None
                for frame in frames:
                    dt, prev_us = frame_interval_seconds(frame, prev_us, args.fps, args.speed)
                    now_ms = int(time.time() * 1000)
                    mono_us = (time.monotonic_ns() // 1000) - base_mono_us + 1_000_000
                    for pkt in frame:
                        copy = dict(pkt)
                        copy["sessionId"] = session_id
                        copy["frameSequence"] = seq
                        copy["timestampMs"] = now_ms
                        copy["sampleUnixMs"] = now_ms
                        if "captureMonotonicUs" in copy:
                            copy["captureMonotonicUs"] = mono_us
                        out.write(json.dumps(copy, separators=(",", ":")) + "\n")
                    out.flush()
                    seq += 1
                    written += 1
                    if args.max_frames > 0 and written >= args.max_frames:
                        print(f"Completed {written} frames.")
                        return 0
                    time.sleep(dt)
                if not args.loop:
                    break
        except KeyboardInterrupt:
            print("\nReplay interrupted.")
        finally:
            write_inactive_frame(out, session_id, seq)
    print(f"Finished replaying {written} frames.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
