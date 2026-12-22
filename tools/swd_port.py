#!/usr/bin/env python3
"""The port's tools, set up for Demolition: python3 -B tools/swd_port.py (docs/port.md)."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "katana-recomp" / "tools")]
import port  # noqa: E402  (Katana's)


def cases():
    """the reference runs of tools/check_startup.py"""
    import check_startup
    return {name: (cycles, {"KR_MAPLE_SCRIPT": script} if script else {})
            for name, (cycles, script) in check_startup.CASES.items()}


GAME = port.Game(
    name="OpenDemolition", root=ROOT, script="tools/swd_port.py",
    boot_sha256="5a2e46e7b4c0937837923552592319b00f06cf49e433a7da97e24327efbace0f",
    code=(0x8C04D740, 0x8C0C13D0),
    table="native/port-us-v1.001.csv",
    revision=("port/swd_port_revision.h", "SWD_PORT_REVISION"),
    routines="symbols/swd_us_v1.001-routines.csv",
    names=("symbols/swd_us_v1.001.csv",),
    replaced=tuple(f"native/{name}-us-v1.001.csv" for name in ("pad", "seed", "files", "backup", "online")),
    cases=cases,
    frame=0x8C04D8C0,                       # it asks for a controller reading
    # What an interrupt leaves behind that says what it interrupted: the stack pointer, and all registers on the stack
    # that interrupts have for themselves. The disc library's task keeps the float registers of what it interrupts too,
    # and nine more tasks of it begin with those that the game had when it made them.
    leftovers=((0x8C02EB3C, 0x8C02EB40), (0x8C335528, 0x8C336528), (0x8C3869C0, 0x8C386A00),
               *((task + 0x50, task + 0x94) for task in range(0x8C386A70, 0x8C386A70 + 9 * 0x124, 0x124))),
    idle=((0x8C05A360, "x3 x7 x11 x12 x13 x14 x15"),),      # the sky turns directions: no w comes in and none is used
)

if __name__ == "__main__":
    sys.exit(port.main(GAME))
