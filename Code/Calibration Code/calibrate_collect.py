#!/usr/bin/env python3
"""
ESP32 Motor Calibration Collector
- Connects to the ESP32 running ESP32_Code/calibrate.ino
- Sweeps PWM values and reads "PWM: X, V/S: Y, RPM: Z" lines from Serial
- Records 120 calibration points per direction (forward and/or reverse)
- Saves results to CSV and JSON; optionally plots data

Usage examples:
  python3 ESP32_Code/calibrate_collect.py --both
  python3 ESP32_Code/calibrate_collect.py --direction forward --port /dev/cu.SLAB_USBtoUART

Notes on reverse:
  The provided Arduino sketch sets IN1/IN2 for ONE direction only.
  To collect reverse data, reflash or modify the sketch to swap IN1/IN2 states,
  or physically flip wiring, then run this tool with --direction reverse, or use --both
  and follow the prompt between passes.
"""
import argparse
import csv
import json
import os
import re
import sys
import time
from dataclasses import dataclass
from statistics import mean, pstdev

try:
    import serial  # pyserial
    from serial.tools import list_ports
except ImportError as e:
    print("pyserial is required. Install with: pip install pyserial", file=sys.stderr)
    raise

LINE_RE = re.compile(r"PWM:\s*(?P<pwm>-?\d+)\s*,\s*V/S:\s*(?P<vs>-?\d+(?:\.\d+)?)\s*,\s*RPM:\s*(?P<rpm>-?\d+(?:\.\d+)?)")

@dataclass
class SampleStats:
    pwm: int
    volts: float
    rpm_avg: float
    rpm_std: float
    samples: int


def detect_port() -> str | None:
    candidates = []
    for p in list_ports.comports():
        name = p.device
        lname = name.lower()
        if any(key in lname for key in ["usbserial", "usbmodem", "slab", "wchusbserial", "cp210", "ch340"]):
            candidates.append(name)
    return candidates[0] if candidates else None


def spaced_pwm_values(steps: int, min_pwm: int = 0, max_pwm: int = 255) -> list[int]:
    if steps < 2:
        return [min_pwm]
    vals = []
    for i in range(steps):
        v = round(min_pwm + i * (max_pwm - min_pwm) / (steps - 1))
        v = max(min_pwm, min(max_pwm, int(v)))
        if len(vals) == 0 or v != vals[-1]:
            vals.append(v)
    # Ensure unique and sorted
    vals = sorted(set(vals))
    # If dedup reduced count, add missing numbers spaced around
    while len(vals) < steps and len(vals) < (max_pwm - min_pwm + 1):
        # Insert midpoints between existing entries
        expanded = []
        for a, b in zip(vals, vals[1:]):
            expanded.append(a)
            mid = (a + b) // 2
            if mid != a and mid != b:
                expanded.append(mid)
        expanded.append(vals[-1])
        vals = sorted(set(expanded))
    return vals[:steps]


def open_serial(port: str | None, baud: int, timeout: float) -> serial.Serial:
    if not port:
        port = detect_port()
        if not port:
            raise RuntimeError("No serial port detected. Use --port to specify explicitly.")
    ser = serial.Serial(port, baudrate=baud, timeout=timeout)
    # Give the board a moment after opening
    time.sleep(1.0)
    # Flush any stale bytes
    ser.reset_input_buffer()
    ser.reset_output_buffer()
    return ser


def write_pwm(ser: serial.Serial, pwm: int):
    # The Arduino sketch reads an integer (parseInt) up to newline
    msg = f"{pwm}\n".encode("ascii")
    ser.write(msg)
    ser.flush()


def read_lines_for(ser: serial.Serial, duration_s: float) -> list[str]:
    lines: list[str] = []
    t_end = time.time() + duration_s
    while time.time() < t_end:
        try:
            line = ser.readline().decode(errors="ignore").strip()
        except Exception:
            continue
        if line:
            lines.append(line)
    return lines


def parse_measurements(lines: list[str]) -> list[tuple[int, float, float]]:
    out = []
    for ln in lines:
        m = LINE_RE.search(ln)
        if m:
            pwm = int(m.group("pwm"))
            vs = float(m.group("vs"))
            rpm = float(m.group("rpm"))
            out.append((pwm, vs, rpm))
    return out


def collect_point(ser: serial.Serial, pwm: int, settle_s: float, collect_s: float) -> SampleStats:
    write_pwm(ser, pwm)
    # Let the speed stabilize
    time.sleep(settle_s)
    # Collect samples
    lines = read_lines_for(ser, collect_s)
    samples = parse_measurements(lines)
    rpms = [rpm for _, _, rpm in samples if rpm is not None]
    volts = [v for _, v, _ in samples]
    if len(rpms) == 0:
        return SampleStats(pwm=pwm, volts=mean(volts) if volts else 0.0, rpm_avg=0.0, rpm_std=0.0, samples=0)
    return SampleStats(
        pwm=pwm,
        volts=mean(volts) if volts else 0.0,
        rpm_avg=mean(rpms),
        rpm_std=pstdev(rpms) if len(rpms) > 1 else 0.0,
        samples=len(rpms),
    )


def run_direction(ser: serial.Serial, direction: str, steps: int, settle_s: float, collect_s: float,
                  min_pwm: int, max_pwm: int, out_prefix: str) -> list[SampleStats]:
    print(f"\n=== Collecting {steps} points ({direction}) ===")
    values = spaced_pwm_values(steps, min_pwm=min_pwm, max_pwm=max_pwm)
    results: list[SampleStats] = []
    start = time.time()
    for i, pwm in enumerate(values, 1):
        print(f"[{i:3d}/{len(values):3d}] PWM={pwm} ...", end=" ")
        stats = collect_point(ser, pwm, settle_s=settle_s, collect_s=collect_s)
        print(f"RPM={stats.rpm_avg:.1f}±{stats.rpm_std:.1f} ({stats.samples} samples)")
        results.append(stats)
    write_pwm(ser, 0)  # stop
    elapsed = time.time() - start
    print(f"Done {direction} in {elapsed:.1f}s. Saving...")

    # Save CSV
    csv_path = f"{out_prefix}_{direction}.csv"
    with open(csv_path, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["pwm", "volts", "rpm_avg", "rpm_std", "samples"])
        for r in results:
            w.writerow([r.pwm, f"{r.volts:.3f}", f"{r.rpm_avg:.3f}", f"{r.rpm_std:.3f}", r.samples])
    print(f"Saved: {csv_path}")

    # Save JSON arrays for direct code use
    json_path = f"{out_prefix}_{direction}.json"
    data = {
        "pwm": [r.pwm for r in results],
        "rpm": [round(r.rpm_avg, 3) for r in results],
        "volts": [round(r.volts, 3) for r in results],
        "meta": {
            "direction": direction,
            "steps": steps,
            "settle_s": settle_s,
            "collect_s": collect_s,
            "min_pwm": min_pwm,
            "max_pwm": max_pwm,
        },
    }
    with open(json_path, "w") as f:
        json.dump(data, f, indent=2)
    print(f"Saved: {json_path}")

    return results


def main():
    ap = argparse.ArgumentParser(description="ESP32 calibration collector")
    ap.add_argument("--port", help="Serial port (auto-detect if omitted)")
    ap.add_argument("--baud", type=int, default=115200, help="Baud rate (default: 115200)")
    ap.add_argument("--timeout", type=float, default=0.2, help="Serial read timeout seconds")
    ap.add_argument("--steps", type=int, default=120, help="Number of PWM steps")
    ap.add_argument("--min", dest="min_pwm", type=int, default=0, help="Min PWM (default 0)")
    ap.add_argument("--max", dest="max_pwm", type=int, default=255, help="Max PWM (default 255)")
    ap.add_argument("--settle", type=float, default=1.2, help="Settle time per step (s)")
    ap.add_argument("--collect", type=float, default=1.2, help="Collect time per step (s)")
    ap.add_argument("--direction", choices=["forward", "reverse"], help="Single pass direction")
    ap.add_argument("--both", action="store_true", help="Collect forward then reverse with a manual prompt between")
    ap.add_argument("--out", default="calibration", help="Output filename prefix (default: calibration)")
    args = ap.parse_args()

    try:
        ser = open_serial(args.port, args.baud, args.timeout)
    except Exception as e:
        print(f"Failed to open serial: {e}")
        sys.exit(1)

    # Print any greeting from the board
    greeting = read_lines_for(ser, 1.0)
    if greeting:
        print("Serial greeting:")
        for ln in greeting:
            print("  ", ln)

    if args.both:
        run_direction(
            ser, "forward", steps=args.steps, settle_s=args.settle, collect_s=args.collect,
            min_pwm=args.min_pwm, max_pwm=args.max_pwm, out_prefix=args.out,
        )
        print("\n---")
        print("Prepare reverse direction: swap IN1/IN2 logic per sketch, then press ENTER...")
        try:
            input()
        except KeyboardInterrupt:
            pass
        # Clear serial buffer after reset
        ser.reset_input_buffer()
        time.sleep(1.0)
        run_direction(
            ser, "reverse", steps=args.steps, settle_s=args.settle, collect_s=args.collect,
            min_pwm=args.min_pwm, max_pwm=args.max_pwm, out_prefix=args.out,
        )
    else:
        if not args.direction:
            print("Specify --direction forward|reverse or use --both")
            sys.exit(2)
        run_direction(
            ser, args.direction, steps=args.steps, settle_s=args.settle, collect_s=args.collect,
            min_pwm=args.min_pwm, max_pwm=args.max_pwm, out_prefix=args.out,
        )

    write_pwm(ser, 0)
    ser.close()
    print("Done.")


if __name__ == "__main__":
    main()
