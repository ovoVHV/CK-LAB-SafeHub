#!/usr/bin/env python3
"""
CK-LAB SafeHub UART Telemetry Monitor & CSV Logger.

Connect a USB-UART adapter (or WCH-LinkE RX) to header J3:
  J3.Pin2 -> GND  (WARNING: keep galvanic isolation when probing high voltage!)
  J3.Pin4 -> RX   (115200 bps, 8N1)

Examples:
  python tools/safehub_monitor.py --port COM5
  python tools/safehub_monitor.py --port /dev/ttyUSB0 --csv log.csv
  python tools/safehub_monitor.py --demo

NOTE: Hardware and firmware have NOT been tested on physical boards yet.
SPDX-License-Identifier: MIT
"""

from __future__ import annotations

import argparse
import csv
import datetime as dt
import math
import os
import sys
import time
from typing import Dict, Optional, Tuple


ANSI = {
    "RST": "\033[0m",
    "BOLD": "\033[1m",
    "DIM": "\033[2m",
    "RED": "\033[91m",
    "GRN": "\033[92m",
    "YEL": "\033[93m",
    "BLU": "\033[94m",
    "CYN": "\033[96m",
}


def enable_windows_ansi() -> None:
    if os.name == "nt":
        try:
            import ctypes
            k32 = ctypes.windll.kernel32
            h = k32.GetStdHandle(-11)  # STD_OUTPUT_HANDLE
            mode = ctypes.c_ulong()
            if k32.GetConsoleMode(h, ctypes.byref(mode)):
                k32.SetConsoleMode(h, mode.value | 0x0004)
        except Exception:
            pass


def parse_telemetry_line(line: str) -> Optional[Dict[str, object]]:
    """Parse `$SH,ms=...,board=...,mode=...,vmain=...,imain=...,vext=...,p1=ST:mV:mA:FLT,...`."""
    line = line.strip()
    if not line.startswith("$SH,"):
        return None
    fields: Dict[str, str] = {}
    for tok in line[4:].split(","):
        if "=" in tok:
            k, v = tok.split("=", 1)
            fields[k.strip()] = v.strip()

    try:
        rec: Dict[str, object] = {
            "ms": int(fields.get("ms", "0")),
            "board": fields.get("board", "Unknown"),
            "mode": fields.get("mode", "?"),
            "vmain_mv": int(fields.get("vmain", "-1")),
            "imain_ma": int(fields.get("imain", "0")),
            "aux_key": "vext" if "vext" in fields else "v3v3",
            "vaux_mv": int(fields.get("vext", fields.get("v3v3", "-1"))),
            "ports": [],
        }
        ports = []
        for idx in range(1, 5):
            raw = fields.get(f"p{idx}", "UNK:-1:0:H")
            parts = raw.split(":")
            st = parts[0] if len(parts) > 0 else "UNK"
            mv = int(parts[1]) if len(parts) > 1 else -1
            ma = int(parts[2]) if len(parts) > 2 else 0
            flt = parts[3] if len(parts) > 3 else "?"
            ports.append((st, mv, ma, flt))
        rec["ports"] = ports
        return rec
    except ValueError:
        return None


def state_color(st: str) -> str:
    return {
        "ON": ANSI["GRN"],
        "SS": ANSI["CYN"],
        "DATA": ANSI["BLU"],
        "WARN": ANSI["YEL"],
        "FLT": ANSI["RED"],
    }.get(st, ANSI["DIM"])


def fmt_v(mv: int) -> str:
    return "  N/A " if mv < 0 else f"{mv / 1000.0:5.3f}V"


def fmt_i(mv: int, ma: int) -> str:
    return "   N/A " if mv < 0 else f"{ma:+6d}mA"


def render_dashboard(rec: Dict[str, object], events: list[str], use_color: bool = True) -> str:
    c = ANSI if use_color else {k: "" for k in ANSI}
    mode = str(rec["mode"])
    mcol = c["CYN"] if mode == "AUX2W" else c["GRN"]
    vmain = int(rec["vmain_mv"])
    imain = int(rec["imain_ma"])
    vaux = int(rec["vaux_mv"])
    aux_lbl = "Ext DC Input" if rec["aux_key"] == "vext" else "+3.3V Rail  "
    pwr_w = (vmain * imain) / 1_000_000.0 if vmain >= 0 else 0.0

    lines = [
        f"{c['BOLD']}CK-LAB SafeHub Live Telemetry Monitor{c['RST']}  "
        f"{c['DIM']}(Ctrl+C to exit){c['RST']}",
        "=" * 64,
        f"Board : {c['BOLD']}{rec['board']}{c['RST']}    "
        f"Power Mode : {mcol}{c['BOLD']}{mode}{c['RST']}    "
        f"Uptime : {int(rec['ms']) / 1000.0:8.2f} s",
        f"Main +5V Rail : {fmt_v(vmain)}   {fmt_i(vmain, imain)}   ({pwr_w:5.2f} W)    "
        f"{aux_lbl}: {fmt_v(vaux)}",
        "-" * 64,
        f"{'Port':<8} {'State':<8} {'VBUS':>8} {'Current':>10} {'Power':>8} {'FLT_N':>7}",
        "-" * 64,
    ]
    ports: list[Tuple[str, int, int, str]] = rec["ports"]  # type: ignore[assignment]
    for i, (st, mv, ma, flt) in enumerate(ports, 1):
        sc = state_color(st) if use_color else ""
        pw = f"{(mv * ma) / 1_000_000.0:6.2f}W" if mv >= 0 else "   N/A "
        flt_txt = f"{c['RED']}LOW{c['RST']}" if flt == "L" else "HIGH"
        lines.append(
            f"PORT {i:<3} {sc}{st:<8}{c['RST']} {fmt_v(mv):>8} "
            f"{fmt_i(mv, ma):>10} {pw:>8}   {flt_txt}"
        )
    lines.append("-" * 64)
    lines.append("Legend: ON=Green  DATA=Blue(VBUS off)  WARN=Yellow(Backfeed)  FLT=Red(Latched)")
    if events:
        lines.append("")
        lines.append(f"{c['BOLD']}Recent Events:{c['RST']}")
        for ev in events[-5:]:
            lines.append(f"  {c['DIM']}{ev}{c['RST']}")
    return "\n".join(lines)


def demo_stream(frames: int = 0):
    """Generate simulated `$SH` frames for previewing without hardware."""
    t = 0
    while frames == 0 or t < frames:
        ms = t * 500
        i1 = int(220 + 35 * math.sin(t * 0.4))
        i4 = 0
        p3 = "WARN:4968:-2:L" if (t % 12) < 6 else "DATA:0:0:L"
        p4 = "FLT:0:0:L" if (t % 20) >= 14 else "ON:5004:85:H"
        imain = 75 + i1 + (85 if p4.startswith("ON") else 0)
        yield (
            f"$SH,ms={ms},board=SafeHub-Iso480-CN,mode=LAB5V,"
            f"vmain=5016,imain={imain},vext=5080,"
            f"p1=ON:5008:{i1}:H,p2=DATA:0:0:L,p3={p3},p4={p4}"
        )
        t += 1
        if frames == 0:
            time.sleep(0.5)


def open_csv(path: str):
    f = open(path, "w", newline="", encoding="utf-8")
    w = csv.writer(f)
    w.writerow([
        "timestamp", "ms", "board", "mode", "vmain_mv", "imain_ma", "vaux_mv",
        "p1_state", "p1_mv", "p1_ma", "p1_flt",
        "p2_state", "p2_mv", "p2_ma", "p2_flt",
        "p3_state", "p3_mv", "p3_ma", "p3_flt",
        "p4_state", "p4_mv", "p4_ma", "p4_flt",
    ])
    return f, w


def main() -> int:
    ap = argparse.ArgumentParser(description="CK-LAB SafeHub serial telemetry monitor")
    ap.add_argument("--port", help="Serial port (e.g. COM5 or /dev/ttyUSB0)")
    ap.add_argument("--baud", type=int, default=115200, help="Baud rate (default: 115200)")
    ap.add_argument("--csv", help="Optional path to save CSV telemetry log")
    ap.add_argument("--demo", action="store_true", help="Run simulated telemetry preview")
    ap.add_argument("--demo-frames", type=int, default=0, help="Stop demo after N frames (for CI/testing)")
    ap.add_argument("--no-clear", action="store_true", help="Do not clear screen between updates")
    args = ap.parse_args()

    if not args.demo and not args.port:
        ap.error("Specify --port <PORT> or pass --demo to preview without hardware.")

    enable_windows_ansi()
    csv_file = None
    csv_writer = None
    if args.csv:
        csv_file, csv_writer = open_csv(args.csv)

    events: list[str] = []

    try:
        if args.demo:
            line_iter = demo_stream(args.demo_frames)
        else:
            try:
                import serial  # type: ignore
            except ImportError:
                print("ERROR: pyserial is required. Install via: pip install pyserial", file=sys.stderr)
                return 2
            ser = serial.Serial(args.port, args.baud, timeout=1.0)
            def _gen():
                with ser:
                    while True:
                        raw = ser.readline()
                        if raw:
                            yield raw.decode("utf-8", errors="replace")
            line_iter = _gen()

        for line in line_iter:
            s = line.strip()
            if not s:
                continue
            if s.startswith("#EVT"):
                ts = dt.datetime.now().strftime("%H:%M:%S")
                events.append(f"[{ts}] {s}")
                continue
            rec = parse_telemetry_line(s)
            if rec is None:
                # Forward boot banner or plain messages to event tail
                if not s.startswith("==="):
                    events.append(s)
                continue

            if csv_writer is not None:
                row = [
                    dt.datetime.now().isoformat(timespec="milliseconds"),
                    rec["ms"], rec["board"], rec["mode"],
                    rec["vmain_mv"], rec["imain_ma"], rec["vaux_mv"],
                ]
                for st, mv, ma, flt in rec["ports"]:  # type: ignore[misc]
                    row.extend([st, mv, ma, flt])
                csv_writer.writerow(row)
                csv_file.flush()

            if not args.no_clear:
                sys.stdout.write("\033[2J\033[H")
            print(render_dashboard(rec, events, use_color=sys.stdout.isatty()))
    except KeyboardInterrupt:
        print("\nStopped.")
    finally:
        if csv_file is not None:
            csv_file.close()

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
