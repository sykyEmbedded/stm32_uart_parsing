#!/usr/bin/env python3
"""
STM32 UART parser test.

Frame:  $%<LEN in hex, no padding>,<payload>      e.g. $%A,abcdefg89q
The MCU must echo back the payload only, in one shot, after the full payload
has been received.

For each test we measure:
  - correctness of the echo
  - round-trip time (last byte sent -> first echo byte, and -> last echo byte)
  - whether the echo arrived in one burst (no gaps > GAP_LIMIT between bytes)

Usage:
    pip install pyserial
    python3 uart_test.py                      # default test suite
    python3 uart_test.py --stress 30          # hammer the link for 30 s
    python3 uart_test.py --port COM4 --baud 115200
    python3 uart_test.py --byte-delay 0.001   # slow sender (tests partial frames)


Generated using Claude Sonnet 5.5 (Medium Effort)
"""
import argparse
import random
import string
import sys
import time

import serial

MAX_LEN = 0xFFF  # 4095
GAP_LIMIT = 0.010  # s; echo gap larger than this => not "one shot"
CHARSET = string.ascii_letters + string.digits + string.punctuation


def make_frame(payload: bytes) -> bytes:
    if len(payload) > MAX_LEN:
        raise ValueError(f"payload too long ({len(payload)} > {MAX_LEN})")
    return b"$%" + format(len(payload), "X").encode() + b"," + payload


def send(ser, frame: bytes, byte_delay: float):
    if byte_delay <= 0:
        ser.write(frame)
        ser.flush()
    else:
        for b in frame:
            ser.write(bytes([b]))
            ser.flush()
            time.sleep(byte_delay)


def read_echo(ser, n: int, timeout: float):
    """Read n bytes. Returns (data, t_first, t_last, max_gap)."""
    data = bytearray()
    t_first = t_last = None
    max_gap = 0.0
    deadline = time.perf_counter() + timeout
    while len(data) < n and time.perf_counter() < deadline:
        chunk = ser.read(n - len(data))
        if chunk:
            now = time.perf_counter()
            if t_first is None:
                t_first = now
            else:
                max_gap = max(max_gap, now - t_last)
            t_last = now
            data += chunk
    return bytes(data), t_first, t_last, max_gap


def run_case(ser, payload: bytes, byte_delay: float = 0.0, label: str = ""):
    ser.reset_input_buffer()
    frame = make_frame(payload)
    # Generous timeout: frame time on the wire (10 bits/byte) x2 for tx+echo + margin
    wire = len(frame) * 10 / ser.baudrate
    timeout = 2 * wire + len(frame) * byte_delay + 1.0

    send(ser, frame, byte_delay)
    t_sent = time.perf_counter()
    data, t_first, t_last, max_gap = read_echo(ser, len(payload), timeout)

    # Anything extra after the echo? (e.g. stray newline / garbage)
    time.sleep(0.02)
    extra = ser.read(ser.in_waiting or 0)

    ok = data == payload and not extra
    one_shot = max_gap <= GAP_LIMIT
    lat_first = (t_first - t_sent) * 1e3 if t_first else float("nan")
    lat_last = (t_last - t_sent) * 1e3 if t_last else float("nan")

    status = "PASS" if ok else "FAIL"
    note = "" if one_shot else f"  [echo gap {max_gap*1e3:.1f} ms: not one shot]"
    print(f"{status} {label:<28} len={len(payload):>4}  "
          f"first={lat_first:8.2f} ms  last={lat_last:8.2f} ms{note}")
    if not ok:
        print(f"     expected {len(payload)} B, got {len(data)} B, extra {len(extra)} B")
        if data != payload[:len(data)] or len(data) == len(payload):
            print(f"     got:      {data[:60]!r}")
            print(f"     expected: {payload[:60]!r}")
        if extra:
            print(f"     extra:    {extra[:60]!r}")
    return ok, one_shot


def rand_payload(n: int) -> bytes:
    return "".join(random.choices(CHARSET, k=n)).encode()


def suite(ser, byte_delay):
    results = []
    # the example from the spec
    results.append(run_case(ser, b"abcdefg89q", byte_delay, "spec example"))
    # boundaries of the hex length field
    for n in (0, 1, 15, 16, 255, 256, 1024, 4094, 4095):
        results.append(run_case(ser, rand_payload(n), byte_delay, f"random {n}B"))
    # payload containing header-like bytes and commas
    results.append(run_case(ser, b"$%5,hello,$%A,,,", byte_delay, "embedded header/commas"))
    results.append(run_case(ser, bytes(range(256)), byte_delay, "all byte values"))
    # many back-to-back frames
    for i in range(20):
        results.append(run_case(ser, rand_payload(random.randint(1, MAX_LEN)),
                                byte_delay, f"random frame #{i}"))
    return results


def stress(ser, seconds, byte_delay):
    print(f"Stress test for {seconds} s: watch the LED / scope now.")
    end = time.time() + seconds
    n = bad = 0
    total_bytes = 0
    t0 = time.time()
    while time.time() < end:
        p = rand_payload(random.randint(1, MAX_LEN))
        ser.reset_input_buffer()
        send(ser, make_frame(p), byte_delay)
        data, *_ = read_echo(ser, len(p), 2 * len(p) * 10 / ser.baudrate + 1.0)
        n += 1
        total_bytes += len(p)
        if data != p:
            bad += 1
            print(f"mismatch on frame {n} (len {len(p)}, got {len(data)})")
            time.sleep(0.2)
            ser.reset_input_buffer()
    dt = time.time() - t0
    print(f"{n} frames, {bad} errors, {total_bytes/dt/1024:.1f} KiB/s payload throughput")
    return bad == 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", default="COM4")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--byte-delay", type=float, default=0.0,
                    help="seconds between transmitted bytes (simulate slow sender)")
    ap.add_argument("--stress", type=float, default=0.0, metavar="SECONDS")
    args = ap.parse_args()

    with serial.Serial(args.port, args.baud, timeout=0.05) as ser:
        time.sleep(0.1)
        ser.reset_input_buffer()
        print(f"Opened {args.port} @ {args.baud}")
        if args.stress:
            ok = stress(ser, args.stress, args.byte_delay)
        else:
            res = suite(ser, args.byte_delay)
            passed = sum(r[0] for r in res)
            one_shot = sum(r[1] for r in res)
            print(f"\n{passed}/{len(res)} passed, {one_shot}/{len(res)} echoed in one shot")
            ok = passed == len(res)
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()