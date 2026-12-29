#!/usr/bin/env python3
"""The port's tools, set up for Demolition: python3 -B tools/swd_port.py (docs/port.md)."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "katana-recomp" / "tools")]
import port  # noqa: E402  (Katana's)


def cases():
    """the reference runs of tools/check_startup.py, and whole matches"""
    import check_startup
    import port_runs
    return {name: (cycles, {"KR_MAPLE_SCRIPT": script} if script else {})
            for name, (cycles, script) in check_startup.CASES.items()} | port_runs.cases()


GAME = port.Game(
    name="OpenDemolition", root=ROOT, script="tools/swd_port.py",
    boot_sha256="5a2e46e7b4c0937837923552592319b00f06cf49e433a7da97e24327efbace0f",
    code=(0x8C04D740, 0x8C0C13D0),
    table="native/port-us-v1.001.csv",
    revision=("port/swd_port_revision.h", "SWD_PORT_REVISION"),
    routines="symbols/swd_us_v1.001-routines.csv",
    names=("symbols/swd_us_v1.001.csv",),
    library="symbols/swd_us_v1.001-library.csv",
    # What they have in memory: their tables and what they note, and three pieces that the game has given them. Then a word that
    # one of them gives to the game, and what the clock said at the last two vertical blanks and in between: it only matters that
    # this is not much too short. And how many frames each second had and how long they
    # took, for somebody who looked into that.
    library_memory=((0x8C02EB40, 0x8C02EB48), (0x8C040840, 0x8C04D740), (0x8C1B0860, 0x8C1B60C0), (0x8C30DE80, 0x8C332300),
                    (0x8C332320, 0x8C392F60), (0x8C1B8780, 0x8C1E8780), (0x8C0E4CAC, 0x8C0E4CB0), (0x8C0E4B0C, 0x8C0E4B1C), (0x8C1B6114, 0x8C1B6118),
                    (0x8C1B6238, 0x8C1B6240), (0x8C1B6AE8, 0x8C1B6AEC), (0x8C1B70B8, 0x8C1B70BC), (0x8C1B8768, 0x8C1B876C),
                    (0x8C00F400, 0x8C00FA60),               # what the system copies to where interrupts end
                    (0x8C00007E, 0x8C00007F),               # whether the console has one speaker, which the game asks once, as it starts
                    (0x8C0EBC08, 0x8C0EBD20), (0x8C0EBD28, 0x8C0EBDEC),         # the libraries for pictures and sound, and what the
                                                            # latter keeps in the streams' places (port/streams.c)
                    *((0x8C0E5698 + 1028 * i, 0x8C0E5A98 + 1028 * i) for i in range(8)),
                    # The library for films had a task of its own: where an interrupt ends if there are any, and which one runs
                    *((at, at + 4) for at in (0x8C02E7A8, 0x8C02E804)), (0x8C02C82C, 0x8C02C840),
                    (0x8C0EC05C, 0x8C0EC06C),               # what the compiler does at the end, a list with one entry
                    # and in Kamui's buffer what the store queue held when it wrote the three words before
                    *((at, at + 20) for at in (0x8CC022CC, 0x8CC162CC, 0x8CEC82CC, 0x8CEDC2CC))),
    library_memory_while=((0x8C0EB304, 0x8C392F60, 0x8CFF0000),),       # all that can be given out, as long as a film is played in some of it
    textures=(0x00400000, 0x00800000),
    checker="tools/swd_check.c",
    replaced=tuple(f"native/{name}-us-v1.001.csv" for name in ("pad", "seed", "online")),
    behind=(0x8C069020, 0x8C0576A0),        # the main menu, and how its lines are written: native/swd_online.c adds one
    not_reached=(0x8C0974E0,                # the end of 8c0971a0
                 0x8C0515B4, 0x8C057194, 0x8C074EB4,                    # Each of these begins with the last words of the one before it,
                 0x8C05B340, 0x8C090100),   # and only what nobody calls knows any of the five.
    cases=cases,
    frame=0x8C04D8C0,                       # it asks for a controller reading
    # What an interrupt leaves behind that says what it interrupted: the stack pointer, and all registers on the stack
    # that interrupts have for themselves. The disc library's task keeps the float registers of what it interrupts too,
    # and the multiplier's result, and nine more tasks of it begin with the registers that the game had when it made them,
    # and with what lay on the stack. So does what a library keeps about the flash memory: it asks where the settings are in
    # it, and as there is none (docs of Katana, kr_bios.c), nobody answers.
    leftovers=((0x8C02EB3C, 0x8C02EB40), (0x8C335528, 0x8C336528), (0x8C3869B4, 0x8C3869BC), (0x8C3869C0, 0x8C386A00),
               (0x8C38512C, 0x8C385134), (0x8C38513C, 0x8C385144),
               (0x8C37CDFC, 0x8C37EDFC),                            # stacks for the eight memory units that there can be
               *((task + low, task + high) for task in range(0x8C386A70, 0x8C386A70 + 9 * 0x124, 0x124)
                 for low, high in ((0x18, 0x30), (0x44, 0x4C), (0x50, 0x94), (0x9C, 0x100)))),
    waiting_loops="native/waits-us-v1.001.txt",
    # The game itself: from the start to the end, and from the menus to a match and back; the menus, as a whole and as long as one
    # goes from page to page
    waits=(0x8C04EA60, 0x8C050B80, 0x8C06A7C0, 0x8C06A340),
    # A flash is not told how large what is to be seen is (port/effects.c), and a beam does not know where it touches what has
    # no box (port/torpedoes.c). The sky's polygons keep a field that nobody sets (port/sky.c), and how far a road reaches begins
    # with what happens to be on the stack (port/crossings.c). Two colours of a slogan have a last byte that nobody sets (port/title.c).
    stack_matters=(0x8C039FC0,),                                # the libraries' copy
    unset=(0x8C08EE40, 0x8C086800, 0x8C070240, 0x8C06D940, 0x8C0614A0),
    # Where something faces: the original copies four words, but there are only three.
    spare={0x8C0741A0: (6, 12), 0x8C075FA0: (7, 12), 0x8C0762A0: (7, 12), 0x8C0763A0: (6, 12)},
    unread={0x8C092C20: (0, 2),             # objects that are told of a tick, or that their time is up
            0x8C05E6C0: (), 0x8C05E700: ()},                    # draw what is behind a window (DRAWS_BEHIND in port/windows.h)
    idle=((0x8C05A360, "x3 x7 x11 x12 x13 x14 x15"),),      # the sky turns directions: no w comes in and none is used
)

if __name__ == "__main__":
    sys.exit(port.main(GAME))
