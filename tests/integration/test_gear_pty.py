#!/usr/bin/env python3
# SerialAgent Gear serial integration test over PTY (GPL-3.0-or-later).
# Simulates a serial device emitting AA 55 <T> <H> <CRC> frames and verifies the
# workbench Gear pipeline (QSerialPort -> sa-gear WasmEdge sandbox -> point rows &
# curves -> Gear ACK bytes written back over QSerialPort).

import os
import pty
import select
import subprocess
import sys
import tempfile
import threading
import time
import tty
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
DEFAULT_BIN = ROOT / "build/app/sa_m3_tests"
DEFAULT_GEAR = ROOT / "tests/fixtures/gears/bin/serial_frame_v1.wasm"


def main() -> int:
    bin_path = Path(sys.argv[1]) if len(sys.argv) > 1 else DEFAULT_BIN
    gear_wasm = Path(sys.argv[2]) if len(sys.argv) > 2 else DEFAULT_GEAR
    if not bin_path.exists():
        print(f"Test binary not found: {bin_path}", file=sys.stderr)
        return 2

    master_fd, slave_fd = pty.openpty()
    tty.setraw(slave_fd)
    slave_path = os.ttyname(slave_fd)
    stop = threading.Event()
    rx_buf = bytearray()
    ack_count = [0]
    frames_sent = [0]

    t_byte, h_byte = 25, 60
    crc = t_byte ^ h_byte ^ 0x5A
    frame = bytes([0xAA, 0x55, t_byte, h_byte, crc])
    expected_ack = bytes([0x55, 0xAA, crc ^ 0xFF])

    def device_clean():
        last_tx = time.monotonic()
        pending = bytearray()
        while not stop.is_set():
            r, _, _ = select.select([master_fd], [], [], 0.02)
            if r:
                try:
                    data = os.read(master_fd, 1024)
                    if data:
                        pending.extend(data)
                except OSError:
                    break
            while True:
                idx = pending.find(expected_ack)
                if idx < 0:
                    if len(pending) > 128:
                        del pending[: len(pending) - 64]
                    break
                ack_count[0] += 1
                del pending[: idx + len(expected_ack)]
            now = time.monotonic()
            if now - last_tx >= 0.1:
                last_tx = now
                try:
                    os.write(master_fd, frame)
                    frames_sent[0] += 1
                except OSError:
                    break

    t = threading.Thread(target=device_clean, daemon=True)
    t.start()

    try:
        with tempfile.TemporaryDirectory() as tmp:
            env = dict(os.environ)
            env["SA_GEAR_DIR"] = os.path.join(tmp, "gears")
            env["SA_PROFILE_DIR"] = os.path.join(tmp, "profiles")
            env["SA_AGENT_TEST_KEY"] = "1"
            proc = subprocess.run(
                [str(bin_path), "--gear-pty", slave_path, "9600", str(gear_wasm)],
                capture_output=True, text=True, timeout=30, env=env,
            )
        print(proc.stdout.strip())
        print(f"PTY frames sent={frames_sent[0]}, Gear ACKs received={ack_count[0]}")
        if proc.returncode == 0 and ack_count[0] >= 2:
            print("[PASS] Gear serial PTY end-to-end (frame RX -> Wasm JSON -> curve & serial ACK TX) passed")
            return 0
        print(proc.stderr.strip(), file=sys.stderr)
        print("[FAIL] Gear PTY test failed", file=sys.stderr)
        return 1
    finally:
        stop.set()
        t.join(timeout=1.0)
        os.close(master_fd)
        os.close(slave_fd)


if __name__ == "__main__":
    sys.exit(main())
