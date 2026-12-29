"""Walks through the menus, for comparing the port with the original (tools/swd_port.py check, runs and rewind): every page, what one
can do there, and what is refused. The matches of port_runs.py only pass through.

Frames are the script's here. The game's own, which the checker counts, are 208 less, or 305 with a memory unit: loading takes some."""

import struct

FRAME_CYCLES = 200_000_000 // 60
START, UP, DOWN, LEFT, RIGHT, A, B, X, Y = 0x0008, 0x0010, 0x0020, 0x0040, 0x0080, 0x0004, 0x0002, 0x0400, 0x0200
ALL_FIVE = START | A | B | X | Y
TITLE = "90:0008,96:0000,300:0008,306:0000"                         # past the films and the title
MENU = TITLE + ",420:0040,426:0000,480:0004,486:0000"               # to the main menu, which is there at 1,000


def walk(first, *steps):
    """(so many frames later, button)..., from a frame on; each is held for four frames, or for so many"""
    frame, changes = first, []
    for wait, button, *held in steps:
        frame += wait
        changes += [f"{frame}:{button:04x}", f"{frame + (held[0] if held else 4)}:0000"]
    return changes


def times(count, wait, button):
    return [(wait, button)] * count


def triggers(frame):
    """both of them, for a moment"""
    return [f"{frame}:0000:8080ffff", f"{frame + 6}:0000:80800000"]


def secret(name):
    """letter by letter what stands in every list of this game's cheat codes, on the page for that, and A"""
    steps = []
    for letter in name:
        down = 0 if letter == "_" else ord(letter) - 64             # A is one down from the blank, and Z one up
        steps += times(down, 6, (DOWN, 3)) if down < 14 else times(27 - down, 6, (UP, 3))
        steps.append((6, RIGHT, 3))
    return [step if len(step) == 3 else (step[0], *step[1]) for step in steps] + [(10, A)]


def of_port(letter, changes):
    """what somebody does with another controller, B to D"""
    return [f"{letter}5:0000", *(letter + change for change in changes)]


def script(*parts):
    """`parts`: lists of changes, in any order"""
    return ",".join([MENU, *(change for part in parts for change in part)])


def with_unit(*parts):
    """There is a memory unit with a save, so the title waits for Start. The main menu is there at 1,200."""
    return script(walk(800, (0, START)), *parts)


def UNIT_OF(run, change=None):
    """the memory unit as another run leaves it, or what `change` makes of that"""
    return {"KR_MAPLE_MEMORY": (run, change) if change else run}


# On a unit (docs/saves.md): blocks of 512 bytes, a table of what each belongs to, and the directory. The save has six, from 199 down.
BLOCK, TABLE, DIRECTORY, SAVE, FREE, LAST_OF_FILE = 512, 254, 253, 199, 0xFFFC, 0xFFFA


def with_another(units):
    """two units, both with the save"""
    return units | {"A2.bin": units["A1.bin"]}


def damaged(units):
    """its sum is no longer right"""
    image = bytearray(units["A1.bin"])
    image[(SAVE - 3) * BLOCK + 256] ^= 0xFF
    return {"A1.bin": bytes(image)}


def nearly_full(units):
    """without the save, and only five blocks are free"""
    image = bytearray(units["A1.bin"])
    image[DIRECTORY * BLOCK:DIRECTORY * BLOCK + 32] = bytes(32)
    for block in range(SAVE + 1):
        struct.pack_into("<H", image, TABLE * BLOCK + 2 * block, FREE if block < 5 else LAST_OF_FILE)
    return {"A1.bin": bytes(image)}


def unformatted(units):
    return {"A1.bin": bytes(len(units["A1.bin"]))}


def CALLS(text):
    return {"PORT_CHECK_CALL": text}


def WITH_MOTORS(calls):
    return {"SWD_MOTORS": "1"} | CALLS(calls)


def begins_with(text, frame=1650, story=0x8CBFB6A0):
    """writes over the beginning of a vehicle's story"""
    words = struct.unpack(f"<{len(text) // 4}I", text.encode())
    return " ".join(f"{frame} {story + 4 * i:x} = {word:x};" for i, word in enumerate(words)) + " "


def walks():
    """{name: (frames, script)}, and in some what else there is: the run that leaves its memory unit, or calls (port_calls.py)"""
    to_arenas = walk(1000, (0, A), (240, A), (360, A))
    return {
        # One player: arenas and back, then an arena, a vehicle, and opponents, back and forth.
        "menu1": (5600, script(to_arenas, walk(1800, (0, RIGHT), (10, RIGHT), (10, LEFT), (40, LEFT), (60, LEFT), (60, B)),
                               walk(2200, (0, A), (240, A), (360, A), (300, A)),
                               walk(3500, (0, LEFT), (20, LEFT), (60, A), (40, RIGHT), (30, RIGHT), (60, B), (300, A), (400, RIGHT),
                                    (60, A), (60, UP), (20, UP), (60, DOWN), (60, RIGHT), (20, RIGHT), (20, LEFT), (60, LEFT), (60, LEFT),
                                    (60, B), (100, LEFT), (60, A), (100, A)))),
        # Two in High Stakes, who place their bets.
        "menu2": (5600, script(walk(1000, (0, DOWN), (100, A), *times(3, 60, DOWN), (200, A), (340, A)), walk(2300, (0, A)),
                               walk(2800, (0, LEFT), (40, LEFT), (60, A), (40, RIGHT), (20, RIGHT), (40, A), (300, RIGHT), (60, A),
                                    (60, LEFT), (20, A), (60, B), (100, LEFT), (60, A), (300, A), (60, RIGHT), (60, A)),
                               walk(4600, (0, A), (200, A)),
                               of_port("B", walk(2850, (0, LEFT), (180, A), (60, RIGHT), (60, A), (200, RIGHT), (20, RIGHT), (60, A),
                                                 (60, LEFT), (60, LEFT), (120, LEFT), (30, LEFT), (40, LEFT), (30, LEFT), (60, RIGHT),
                                                 (160, A), (200, B), (300, A), (200, RIGHT), (60, A))))),
        # The first player's controller is none any more, so the second one plays alone; and then neither of them is. Two pictures that are
        # not needed any longer, one of them for three pictures yet, and the camera goes back to where it was.
        "menu3": (2200, script(walk(1300, (0, A), (200, B)), of_port("B", walk(1100, (0, A), (100, B), (40, B)))),
                  CALLS("""850 [8c1b6494] = 0; 1050 [8c1b64c8] = 0; 1080 8c00c084 = 8c077900(8c20c160,8c069c40);
                           1080 8c1e9468 = 0; 1080 8c1e9480 = 0; 1080 8c1e9504 = 40004; 1080 8c1e8c50 = 40004;
                           1080 [[[8c00c084] + 0a0]]([[8c00c084] + 0a0],0,1); 1200 [8c1b6494] = 1; 1200 [8c1b64c8] = 1;
                           1400 8c00c080 = [8c0ec9c4] + [[8c0ec9c4] + 14]; 1400 8c05edc0([8c00c080],a,14,8c00c000);
                           1400 8c05edc0([8c00c080],0,0,8c00c020); 1401 8c05edc0([8c00c080],0,0,8c00c040); 1402 8c05ebc0([8c00c014]);
                           1402 [8c00c014] + 20 = fffffffd; 1440 8c05ec80(); 1403 [[8c00c014] + 20]; 1405 [[8c00c014] + 20]; 1500 8c06a220([[8c00c084] + 9c],a,0ffffffff)""".replace("\n", " "))),
        # Four, one of whom goes back.
        "menu4": (5600, script(walk(1000, (0, DOWN), (40, DOWN), (60, A), (500, A)), walk(2300, (0, A)),
                               walk(2800, (0, LEFT), (40, LEFT), (60, A), (40, RIGHT), (20, RIGHT), (40, A), (500, B), (300, A), (500, A)),
                               of_port("B", walk(2850, (0, LEFT), (180, A), (60, RIGHT), (60, A), (700, A))),
                               of_port("C", walk(2850, (0, LEFT), (200, RIGHT), (60, A), (720, A))),
                               of_port("D", walk(2850, (0, LEFT), (300, RIGHT), (60, RIGHT), (700, LEFT), (100, RIGHT))))),
        # Four again: first one goes back, then three decide, and the fourth has six seconds and does nothing.
        "menu9": (5000, script(walk(1000, (0, DOWN), (40, DOWN), (60, A), (500, A)), walk(2300, (0, A)), walk(2850, (0, B), (400, A), (600, A)),
                               of_port("B", walk(3870, (0, RIGHT), (40, A))),
                               of_port("C", walk(3880, (0, LEFT), (60, A), (60, RIGHT), (30, RIGHT), (30, A))),
                               of_port("D", walk(4130, (0, RIGHT))))),
        # Two in a tournament on the same side.
        "menu8": (4600, script(walk(1000, (0, DOWN), (100, A), *times(2, 60, DOWN), (200, A), (340, A)), walk(2300, (0, A)),
                               walk(2800, (0, LEFT), (40, LEFT), (60, A), (40, RIGHT), (20, RIGHT), (40, A), (700, A)),
                               of_port("B", walk(2850, (0, LEFT), (180, A), (60, RIGHT), (60, A))))),
        # What each vehicle has won, with a story to its end, another one that is left, and a film; and the high scores.
        "records": (5500, script(walk(1000, *times(3, 20, DOWN), (20, A), (60, RIGHT), (20, RIGHT), (20, DOWN), (20, LEFT), (20, UP),
                                      *times(2, 20, LEFT), (20, A), (30, RIGHT), (20, RIGHT), (20, LEFT), (20, X), (20, B), (20, A), (30, A),
                                      (1000, X), (30, B), (30, A), (30, RIGHT), (20, A), (900, A), (100, RIGHT), (20, RIGHT), (20, DOWN),
                                      (20, DOWN), (20, RIGHT), (20, RIGHT), (20, A), (30, B), (100, DOWN), (20, A), *times(3, 30, RIGHT),
                                      (30, LEFT), (30, X), (30, A)))),
        # A vehicle whose story one knows to its end, here with colours and each line in the middle, with both films; and the story runs until nothing of it is left.
        "records2": (2300, script(walk(1000, *times(3, 20, DOWN), (20, A), (100, A), (30, RIGHT), (20, RIGHT), (20, RIGHT), (20, LEFT), (20, A),
                                       (300, A), (300, A), (30, A))), CALLS("700 8c214250 = 3030300; " + begins_with("\\A2\\C0F8    ") + "1800 8c75565c = 0")),
        # The players' profiles: one gets a name, letter by letter, and is deleted again; with two players, and names that there are.
        "names1": (3400, with_unit(walk(1200, (0, DOWN), (20, UP), (30, A), (60, A), (40, UP), (20, UP), (20, DOWN), (20, RIGHT),
                                        (20, DOWN), (20, DOWN), (20, LEFT), (20, LEFT), *times(5, 10, DOWN), (20, RIGHT), (20, RIGHT), (20, UP),
                                        (20, A), (40, X), (40, RIGHT), (40, LEFT), (20, UP), (40, A), (40, X), (20, LEFT), (20, B), (20, X),
                                        (20, RIGHT), (20, RIGHT), (20, LEFT), (20, A), (40, DOWN), (20, DOWN), (20, X), (20, UP), (20, UP),
                                        (20, START), (40, X), (20, A), (40, B), (200, DOWN), (20, A), (60, A))), UNIT_OF("saves1")),
        "names2": (3400, with_unit(walk(1220, (0, A), (40, DOWN, 70), (90, UP, 70), (130, DOWN), *times(7, 20, UP), (20, A), (100, DOWN),
                                        (20, A), (60, A), (60, A), (60, B), (60, DOWN), (20, A)),
                                   of_port("B", walk(1300, (0, DOWN), (20, DOWN), (20, A), (20, UP), (20, UP), (20, A), (60, UP), (20, DOWN)))),
                   UNIT_OF("names1")),
        # A name that is kept, with A, and is on the unit then.
        "names3": (2400, with_unit(walk(1260, (0, UP), (30, A), (60, A), (40, UP), (20, UP), (20, RIGHT), (20, UP), (20, START), (60, A),
                                        (400, DOWN))), UNIT_OF("saves1")),
        # Options: difficulty for two, preferences with three wrong names and then right ones, and once without keeping it.
        "options1": (6400, script(walk(1000, *times(5, 20, DOWN), (20, A), (40, A), (60, DOWN), (20, RIGHT), (20, RIGHT), (20, LEFT),
                                       (20, UP), (20, LEFT), (40, A), (60, A), (40, RIGHT), (40, B),
                                       (60, DOWN), (20, A), (60, UP), *times(6, 20, DOWN), (20, LEFT), (20, UP), (20, RIGHT)),
                                  triggers(1960), walk(2000, (0, X), (20, A), (20, A), (20, A)),
                                  triggers(2100), walk(2140, (0, DOWN, 80), (100, RIGHT, 60), (80, LEFT, 60), (80, B)),
                                  triggers(2460), walk(2500, *secret("WATTO_SHOP")),
                                  triggers(3100), walk(3140, *secret("LO_GRAV_ON")),
                                  triggers(3700), walk(3740, *secret("LO_GRAV_ON")),
                                  triggers(4300), walk(4340, *secret("EXTRABUTTS")),
                                  walk(5000, (0, A), (60, A), (60, LEFT), (60, B), (60, B)),
                                  of_port("B", walk(1190, (0, DOWN), (30, LEFT), (30, LEFT))))),
        # Controllers, row by row, one of which is taken out and comes back, and then the other player's; sound; and the credits, which
        # begin again once they are over: that is made to happen earlier.
        "options2": (5200, script(walk(1000, *times(5, 20, DOWN), (20, A), (40, DOWN), (20, DOWN), (20, A)),
                                  walk(1260, *[(10, button) for _ in range(15) for button in (DOWN, RIGHT, LEFT, LEFT)], (10, UP), (10, UP)),
                                  walk(2300, (0, B), (60, A), (40, RIGHT), (20, A)),
                                  walk(3000, (0, DOWN), (30, A), (40, LEFT, 90), (110, RIGHT, 30), (50, DOWN), (20, LEFT, 60), (80, RIGHT, 200),
                                       (220, DOWN), (20, RIGHT), (20, RIGHT), (20, DOWN), (20, LEFT), (20, UP), (20, DOWN), (20, A),
                                       (60, A), (30, UP), (20, UP), (20, RIGHT), (20, UP), (20, RIGHT, 40), (60, B),
                                       (60, DOWN), (20, A), (500, X), (200, A), (60, B)),
                                  of_port("B", walk(2700, (0, A), (60, DOWN), (20, RIGHT), (60, B)))),
                     CALLS(" ".join([f"{frame} 8c1e87d0 = 0;" for frame in range(1900, 1960)] + ["4100 8cb52b58 = 0"]))),
        # All films that come before the title, the intro that comes again there when nobody does anything, and then Start.
        "films": (3700, ",".join(walk(100, (0, A), (120, A), (980, A), (2000, A), (200, START)))),
        # What one player cannot have: two and four without the controllers, no opponent at all; and B through every page.
        "menu5": (4300, script(walk(1000, (0, DOWN), (20, A), (40, DOWN), (20, A), (40, UP), (20, UP), (20, A), (60, A), (100, B), (60, A),
                                    (300, A), (500, A), (600, A)),
                               walk(2840, *times(3, 20, RIGHT), (20, DOWN), *times(3, 20, RIGHT), (20, DOWN), *times(4, 20, RIGHT),
                                    (20, DOWN), *times(4, 20, LEFT), (30, A), (60, B), (200, B), (300, B)))),
        # The second player's A where only one plays, and B from the bets back to the main menu.
        "menu6": (4900, script(walk(1040, (0, DOWN), (100, A), *times(3, 60, DOWN), (200, A), (340, A)), walk(2340, (0, A)),
                               walk(2840, (0, LEFT), (40, LEFT), (60, A), (40, RIGHT), (20, RIGHT), (40, A), (500, B), (400, B), (400, B)),
                               of_port("B", walk(990, (0, A)) + walk(2890, (0, LEFT), (180, A), (60, RIGHT), (60, A))))),
        # Two more secret names, which show films: the first one's next film ends with Start, and so does the other's first.
        "options3": (3600, script(walk(1000, *times(5, 20, DOWN), (20, A), (60, DOWN), (20, A)),
                                  triggers(1300), walk(1340, *secret("MOVIE_SHOW")), walk(2100, (0, A), (200, START)),
                                  triggers(2500), walk(2540, *secret("SAD_MOVIES")), walk(3300, (0, START), (200, A)))),
        # Start with the other four starts all over: in a film, when he is asked about a unit, and in the menus.
        "again1": (3000, ",".join(walk(100, (0, ALL_FIVE), (200, START), (200, ALL_FIVE), (300, START), (200, LEFT), (30, A), (700, ALL_FIVE)))),
        # At the title that leads to the console's own menu, and the run is over.
        "leaves1": (600, ",".join(walk(90, (0, START), (130, ALL_FIVE)))),
        # The same with a motor that runs and has to stop first. And in the menus he does not want his to run, then he does, and then not.
        "motors3": (600, ",".join(walk(90, (0, START), (130, ALL_FIVE))), WITH_MOTORS("150 8c054460(0,c8)")),
        "motors2": (2300, script(walk(1000, *times(5, 20, DOWN), (20, A), (40, DOWN), (20, DOWN), (20, A)),
                                 walk(1260, (0, DOWN), (30, DOWN), (30, RIGHT), (30, UP), (30, DOWN), (30, LEFT), (30, LEFT), (30, A), (100, A),
                                      (60, DOWN), (30, DOWN), (30, RIGHT), (30, B), (100, A), (60, DOWN), (30, DOWN), (30, LEFT), (30, A))),
                    WITH_MOTORS("1200 8c054460(0,c8); 1450 8c054460(0,c8); 1650 8c054460(0,c8); 1800 8c054460(0,c8)")),
        # Memory units: two of them, from which he can choose, or none; a list that has to be made again; and what comes while
        # one is used: it is pulled out, and there is no room on it.
        "units1": (3100, ",".join([TITLE, *walk(460, (0, DOWN), (20, DOWN), (20, DOWN), (20, UP), (20, UP), (20, UP), (20, UP), (30, A),
                                                (60, A), (500, DOWN), (30, A), (300, A), (300, A), (260, DOWN), *times(5, 20, DOWN), (20, A), (60, B),
                                                (300, A), (300, LEFT), (30, A), (200, DOWN))]),
                   UNIT_OF("saves1", with_another) | CALLS("540 8c0e7b94 = 1; 1181 8c0e7b98 = 1; 1681 8c205d70 = 1; 1681 8c0e7b8c = 2")),
        # A save that cannot be read: not deleted, and then deleted and made again.
        "units2": (1500, ",".join([TITLE, *walk(540, (0, A), (300, LEFT), (30, A), (100, LEFT), (30, A))]), UNIT_OF("saves1", damaged)),
        # A new unit, which he does not want to be used.
        "units5": (1500, ",".join([TITLE, *walk(540, (0, A))]), UNIT_OF("")),
        # What was loaded is said for half a minute at most.
        "units6": (2700, TITLE, UNIT_OF("saves1")),
        # No room: he wants to try again, and then goes on without. The same with one that has to be formatted first.
        "units3": (1300, ",".join([TITLE, *walk(500, (0, A), (300, LEFT), (30, A))]), UNIT_OF("saves1", nearly_full)),
        "units4": (1300, ",".join([TITLE, *walk(500, (0, A), (300, LEFT), (30, A))]), UNIT_OF("saves1", unformatted)),
        # A tournament with the progress on a unit. His vehicle is wrecked in the first match, and with Y he does not want to try that again:
        # the film for that, and it is saved.
        "loses": (7500, with_unit(walk(1240, (0, DOWN), (50, A), (60, DOWN), (200, A), (360, A), (600, A), (840, A), (360, A), (900, A),
                                      (400, A), (1390, Y), (400, A))), UNIT_OF("names3") | CALLS("4700 8c080720([8c20c150])")),
    }


def cases():
    return {name: (frames * FRAME_CYCLES, {"KR_MAPLE_SCRIPT": changes} | (more[0] if more else {}))
            for name, (frames, changes, *more) in walks().items()}
