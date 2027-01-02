#!/usr/bin/env python3
# SerialAgent RS-232 / RS-485 serial assistant PTY end-to-end tests (GPL-3.0-or-later).
# Each scenario runs a fresh sa_serial_tests subprocess against a real PTY pair so
# serial state, buffers and background threads are fully isolated between cases.

import os
import pty
import select
import struct
import subprocess
import sys
import tempfile
import time
import tty
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
BIN = Path(sys.argv[1]) if len(sys.argv) > 1 else (ROOT / "build/app/sa_serial_tests")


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


class PtyMaster:
    def __init__(self):
        self.master_fd, self.slave_fd = pty.openpty()
        tty.setraw(self.slave_fd)
        self.slave_path = os.ttyname(self.slave_fd)

    def read_available(self, timeout: float) -> bytes:
        out = bytearray()
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            rem = max(0.0, deadline - time.monotonic())
            r, _, _ = select.select([self.master_fd], [], [], min(0.02, rem))
            if r:
                try:
                    d = os.read(self.master_fd, 65536)
                except OSError:
                    break
                if not d:
                    break
                out.extend(d)
        return bytes(out)

    def write(self, data: bytes):
        view = memoryview(data)
        while len(view) > 0:
            n = os.write(self.master_fd, view)
            view = view[n:]

    def close(self):
        for fd in (self.master_fd, self.slave_fd):
            try:
                os.close(fd)
            except OSError:
                pass


def run_case(name: str, body, baud: int = 9600):
    master = PtyMaster()
    with tempfile.TemporaryDirectory() as tmp:
        out_bin = os.path.join(tmp, "out.bin")
        env = dict(os.environ)
        env["SA_AGENT_TEST_KEY"] = "1"
        env["SA_PROFILE_DIR"] = os.path.join(tmp, "prof")
        env["SA_GEAR_DIR"] = os.path.join(tmp, "gears")
        proc = subprocess.Popen(
            [str(BIN), "--serial-case", name, master.slave_path, str(baud), out_bin],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, env=env,
        )
        extra_ok, detail = True, ""
        try:
            extra_ok, detail = body(master, out_bin)
        except Exception as exc:  # noqa: BLE001
            extra_ok, detail = False, f"exception {exc!r}"
        try:
            out, err = proc.communicate(timeout=20)
        except subprocess.TimeoutExpired:
            proc.kill()
            out, err = proc.communicate()
            extra_ok = False
            detail += " [subprocess timeout]"
        ok = (proc.returncode == 0) and extra_ok
        print(f"[{'PASS' if ok else 'FAIL'}] PTY case {name}: rc={proc.returncode}, {detail}")
        if not ok:
            print("--- child stdout ---\n" + out[-2000:])
            err_lines = [ln for ln in err.splitlines() if "QSocketNotifier" not in ln]
            if err_lines:
                print("--- child stderr ---\n" + "\n".join(err_lines[-20:]))
        master.close()
        return ok


def c_passthrough(m: PtyMaster, _out: str):
    time.sleep(0.6)
    rx = m.read_available(0.8)  # expects AA 55 01
    m.write(bytes.fromhex("DE AD BE EF"))
    return (rx == bytes.fromhex("AA5501"), f"received TX from app={rx.hex(' ').upper()}")


def c_framing(m: PtyMaster, _out: str):
    time.sleep(0.5)
    rx = m.read_available(0.8)
    expected = bytes.fromhex("AA550102030D0A")
    return (rx == expected, f"framed bytes={rx.hex(' ').upper()} expected={expected.hex(' ').upper()}")


def c_split(m: PtyMaster, out_bin: str):
    # App waits 150ms before opening, then we schedule writes relative to start.
    time.sleep(0.45)  # ensure session open
    # Segment 1: 2 bytes -> 2 frames? App sets rxFrameGapMs=60. Send seg1(2B) then 150ms gap -> seg2(5B).
    m.write(bytes.fromhex("0102"))
    time.sleep(0.15)
    m.write(bytes.fromhex("AABBCCDDEE"))  # 5 bytes
    time.sleep(0.15)
    # Burst 70000 bytes written quickly with no 60ms idle gap
    burst = bytes([0x5A]) * 70000
    m.write(burst)
    # Wait for child to finish (child waits ~1.1s from after open)
    time.sleep(0.6)
    # Binary checks rxBytes==70007 and rxFrames>=4; file written by child after close flush
    time.sleep(0.3)
    file_ok = True
    if os.path.exists(out_bin):
        with open(out_bin, "rb") as f:
            data = f.read()
        file_ok = (len(data) == 70007 and data[:7] == bytes.fromhex("0102AABBCCDDEE") and data[7:] == burst)
    else:
        file_ok = False
    return (file_ok, f"out_bin file_ok={file_ok}, size={os.path.getsize(out_bin) if os.path.exists(out_bin) else -1}")


def read_exact(m: PtyMaster, n: int, timeout: float = 2.0) -> bytes:
    buf = bytearray()
    deadline = time.monotonic() + timeout
    while len(buf) < n and time.monotonic() < deadline:
        r, _, _ = select.select([m.master_fd], [], [], max(0.0, min(0.05, deadline - time.monotonic())))
        if r:
            d = os.read(m.master_fd, n - len(buf))
            if d:
                buf.extend(d)
    return bytes(buf)


def c_485(m: PtyMaster, _out: str):
    first_tx = read_exact(m, 4, 4.0)
    # Immediately echo TX back (well within 50ms echo window) + real reply in same burst.
    m.write(bytes.fromhex("01030000") + bytes.fromhex("010302002A"))
    b1 = read_exact(m, 2, 3.0)
    t_a_end = time.monotonic()
    b2 = read_exact(m, 2, 3.0)
    dt_ms = (time.monotonic() - t_a_end) * 1000.0
    ok = (first_tx == bytes.fromhex("01030000")) and (b1 == bytes.fromhex("1122")) and (b2 == bytes.fromhex("3344")) and (28.0 <= dt_ms <= 400.0)
    return (ok, f"first_tx={first_tx.hex(' ')} b1={b1.hex(' ')} b2={b2.hex(' ')} gap_between_writes={dt_ms:.1f}ms (req 28–400ms)")


def c_timer_batch_reply(m: PtyMaster, _out: str):
    time.sleep(0.7)
    # Collect for first ~2.2s during timer + batch: expected timer AA*4 + batch AA11 BB22 CC33
    phase1 = m.read_available(1.9)
    expected_timer = b"\xaa" * 4
    timer_ok = phase1[:4] == expected_timer
    batch_ok = bytes.fromhex("AA11BB22CC33") in phase1
    # Auto-reply test: 3 requests separated by 150ms
    replies = []
    latencies = []
    for _ in range(3):
        t_send = time.monotonic()
        m.write(bytes.fromhex("AA0199"))
        # wait for reply bytes (expect AA 02 10 + 2 CRC bytes = 5 bytes)
        buf = bytearray()
        deadline = time.monotonic() + 0.45
        first_at = None
        while time.monotonic() < deadline and len(buf) < 5:
            r, _, _ = select.select([m.master_fd], [], [], 0.01)
            if r:
                d = os.read(m.master_fd, 64)
                if d:
                    if first_at is None:
                        first_at = time.monotonic()
                    buf.extend(d)
        if first_at is not None:
            latencies.append((first_at - t_send) * 1000.0)
        replies.append(bytes(buf))
        time.sleep(0.15)

    reply_ok = True
    expected_reply_crc = crc16(bytes.fromhex("AA0210"))
    expected_frame = bytes.fromhex("AA0210") + bytes([expected_reply_crc & 0xFF, (expected_reply_crc >> 8) & 0xFF])
    for r in replies:
        if r != expected_frame:
            reply_ok = False
    lat_ok = all(30 <= ms <= 400 for ms in latencies)

    # After rule disabled in child at ~2.5s mark from open, one more request should yield no reply
    time.sleep(0.8)
    m.read_available(0.1)
    m.write(bytes.fromhex("AA0199"))
    after_disable = m.read_available(0.35)

    ok = timer_ok and batch_ok and reply_ok and lat_ok and after_disable == b""
    return (ok, f"timer_ok={timer_ok} batch_ok={batch_ok} replies={[r.hex(' ') for r in replies]} expected={expected_frame.hex(' ')} lat_ms={[round(x,1) for x in latencies]} after_disable={after_disable.hex()}")


def main() -> int:
    if not BIN.exists():
        print(f"Test binary not found: {BIN}", file=sys.stderr)
        return 2
    results = [
        run_case("passthrough", c_passthrough),
        run_case("framing_echo", c_framing),
        run_case("split", c_split),
        run_case("485_echo_idle", c_485),
        run_case("timer_batch_reply", c_timer_batch_reply),
    ]
    if all(results):
        print("[PASS] All serial PTY end-to-end scenarios passed")
        return 0
    print("[FAIL] One or more serial PTY scenarios failed", file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main())
