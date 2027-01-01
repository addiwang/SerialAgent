#!/usr/bin/env python3
# SerialAgent Modbus RTU pseudo-terminal integration test (GPL-3.0-or-later).
# Creates a PTY pair, runs a Modbus RTU slave simulator on the master side,
# and runs sa_m2_tests --probe-pty against the slave device path using QSerialPort
# and the clean-room Rust Modbus engine.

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
DEFAULT_BIN = ROOT / "build/app/sa_m2_tests"


def crc16(data: bytes) -> int:
    crc = 0xFFFF
    for b in data:
        crc ^= b
        for _ in range(8):
            if crc & 1:
                crc = (crc >> 1) ^ 0xA001
            else:
                crc >>= 1
    return crc


def build_rtu_response(unit: int, func: int, start: int, qty: int) -> bytes:
    data = bytearray()
    for w in range(qty):
        addr = start + w
        val = 256 if addr == 0 else 482  # 25.6 deg C, 48.2 % at scale 0.1
        data.append((val >> 8) & 0xFF)
        data.append(val & 0xFF)
    pdu = bytes([unit, func, len(data)]) + bytes(data)
    c = crc16(pdu)
    return pdu + bytes([c & 0xFF, (c >> 8) & 0xFF])


def main() -> int:
    bin_path = Path(sys.argv[1]) if len(sys.argv) > 1 else DEFAULT_BIN
    if not bin_path.exists():
        print(f"Test binary not found: {bin_path}", file=sys.stderr)
        return 2

    master_fd, slave_fd = pty.openpty()
    tty.setraw(slave_fd)
    slave_path = os.ttyname(slave_fd)
    stop = threading.Event()
    rx_count = 0

    def simulator():
        nonlocal rx_count
        buf = bytearray()
        while not stop.is_set():
            r, _, _ = select.select([master_fd], [], [], 0.2)
            if not r:
                continue
            try:
                chunk = os.read(master_fd, 256)
            except OSError:
                break
            if not chunk:
                continue
            buf.extend(chunk)
            # Modbus read request RTU is 8 bytes
            while len(buf) >= 8:
                frame = bytes(buf[:8])
                del buf[:8]
                calc = crc16(frame[:-2])
                wire = frame[-2] | (frame[-1] << 8)
                if calc != wire or frame[1] not in (1, 2, 3, 4):
                    continue
                start = (frame[2] << 8) | frame[3]
                qty = (frame[4] << 8) | frame[5]
                time.sleep(0.01)  # simulate device turnaround
                os.write(master_fd, build_rtu_response(frame[0], frame[1], start, max(1, qty)))
                rx_count += 1

    t = threading.Thread(target=simulator, daemon=True)
    t.start()

    try:
        with tempfile.TemporaryDirectory() as tmp:
            env = dict(os.environ)
            env["SA_PROFILE_DIR"] = tmp
            env["SA_AGENT_TEST_KEY"] = "1"
            proc = subprocess.run(
                [str(bin_path), "--probe-pty", slave_path, "9600"],
                capture_output=True, text=True, timeout=30, env=env,
            )
        print(proc.stdout.strip())
        if proc.stderr.strip():
            print(proc.stderr.strip(), file=sys.stderr)
        print(f"PTY simulator served {rx_count} RTU requests")
        if proc.returncode == 0 and rx_count >= 4:  # M3 batching merges adjacent registers into fewer requests
            print("[PASS] Modbus RTU over QSerialPort + Rust engine via PTY passed")
            return 0
        print("[FAIL] Modbus RTU PTY test failed", file=sys.stderr)
        return 1
    finally:
        stop.set()
        t.join(timeout=1.0)
        os.close(master_fd)
        os.close(slave_fd)


if __name__ == "__main__":
    sys.exit(main())
