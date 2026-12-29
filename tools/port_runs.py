"""More runs for comparing the port with the original (tools/swd_port.py check and runs): whole matches of every kind.

The reference runs of check_startup.py end soon after an arena has been loaded. In these somebody drives, turns, fires and
aims for a minute or two, by dice that always fall the same way, and the computer's vehicles do what they do then. In a few
of them more happens than that (port_calls.py)."""

import check_saves
import port_calls
import port_menus

FRAME_CYCLES = 200_000_000 // 60
MENU = "90:0008,96:0000,300:0008,306:0000,420:0040,426:0000,480:0004,486:0000"     # to the main menu
START, UP, DOWN, LEFT, RIGHT, A, B, X, Y = 0x0008, 0x0010, 0x0020, 0x0040, 0x0080, 0x0004, 0x0002, 0x0400, 0x0200


def presses(*changes):
    """(frame, button)...: each held for six frames"""
    return [text for frame, button in changes for text in (f"{frame}:{button:04x}", f"{frame + 6}:0000")]


def dice(seed):
    """numbers from 0 to 32,767, always the same ones"""
    while True:
        seed = (seed * 0x41C64E6D + 0x3039) & 0xFFFFFFFF
        yield seed >> 16 & 0x7FFF


def drive(seed, first, last):
    """drives from one frame to another: mostly forwards, with a hand on every button"""
    throw, frame, changes = dice(seed), first, []
    while frame < last:
        what, aside, fire = next(throw) % 100, next(throw) % 9, next(throw) % 8
        held = UP if what < 70 else DOWN if what < 80 else B if what < 86 else UP | Y if what < 90 else 0
        stick = (0, 48, 80, 128, 128, 128, 176, 208, 255)[aside]
        left, right = 255 * (fire in (0, 1, 2)), 255 * (fire in (2, 3, 4, 5))
        changes.append(f"{frame}:{held:04x}:{stick:02x}80{left:02x}{right:02x}")
        frame += 6 + next(throw) % (90 if fire else 20)
    return [*changes, f"{last}:0000:80800000"]


def one_player(mode, arena=0, craft=0, seed=1, first=4800, last=9800, screens=True):
    """the mode so many lines down in the list for one player, the arena and the craft so many to the right"""
    menu = [(1000, A), *((1060 + 40 * i, DOWN) for i in range(mode)), (1240, A), (1600, A)]
    if screens:
        menu += [(1965 + 30 * i, RIGHT) for i in range(arena)] + [(2200, A)]
    menu += [(2560 + 40 * i, RIGHT) for i in range(craft)]
    menu += [(frame, A) for frame in (3040, 3400, 4300, 4700)]
    return ",".join([MENU, *presses(*menu), *(drive(seed, first, last) if last > first else ())])


def together(players, mode=0, arena=0, seed=1, first=4800, last=9800):
    """two players in the mode so many lines down in their list, or more, who only have one. The others' changes have a
    port's letter in front."""
    menu = [(1000 + 40 * i, DOWN) for i in range(1 if players == 2 else 2)] + [(1100, A)]
    menu += [(1340 + 40 * i, DOWN) for i in range(mode)] + [(1560, A)]
    if players == 2:                                # They choose the kind of match first, so their arenas come later.
        menu += [(1900, A)] + [(2100 + 30 * i, RIGHT) for i in range(arena)] + [(2300, A)]
    else:
        menu += [(1780 + 30 * i, RIGHT) for i in range(arena)] + [(2100, A)]
    menu += [(frame, A) for frame in (2700, 3200, 3600, 4300, 4700)]
    script = [MENU, *presses(*menu), *drive(seed, first, last)]
    for i, port in enumerate("BCD"[:players - 1], 1):
        bets = ((3300, RIGHT), (3400, A)) if mode == 3 else ()       # High Stakes
        others = ["5:0000", *presses((2700 + 100 * i, A), *bets), *drive(seed + i, first, last)]
        script += [port + change for change in others]
    return ",".join(script)


def and_then(script, *others):
    return ",".join([script, *(change for changes in others for change in changes)])


def of_port_b(changes):
    return ["B" + change for change in changes]


def until_they_end():
    """What comes after a match, and while it is paused"""
    return {
        # Nobody seems to have pressed anything for four minutes, so the screen goes dark.
        # The music and the effects are set; he does not want to end the match, and then he does. From the title he goes on to the menus,
        # where he is not asked about memory units again.
        "quits": (8000, and_then(one_player(0, arena=1, craft=3, last=0), presses(
            (5000, START), (5060, UP), (5100, RIGHT), (5300, LEFT), (5500, DOWN), (5540, LEFT), (5580, A), (5620, A), (5660, A), (5700, LEFT),
            (5740, A), (7300, START))), "4400 8c0e5544 = 3840;"),
        # Two of them, one after the other
        "splits": (6600, and_then(together(2, 0, arena=4, seed=660, last=4800), presses(
            (5000, START), (5060, UP), (5100, RIGHT), (5140, RIGHT), (5180, LEFT), (5220, START)),
            of_port_b(presses((5400, START), (5460, UP), (5500, UP), (5540, LEFT), (5760, START))), ["5900:0010:808000ff", "6200:0000:80800000"])),
        # High Stakes to the end, with a stake for the next match, and without another one
        "stakes2": (9800, and_then(one_player(2, arena=1, craft=1, last=0), presses((6400, A), (6500, LEFT), (6540, LEFT)),
                                   ["6600:0080", "6700:0000"], presses((6740, A)))),
        # On the frame clock the CPU has picked the AT-ST (2). Picking it too leaves both
        # at the selection screen. Never pass a missing player to the wreck routine.
        "stakes3": (7500, and_then(one_player(2, arena=0, craft=0, last=0), presses((6400, Y))),
                    "4700 [8c20c150]; 4700 [8c20c150] ? 8c080720([8c20c150]);"),
        # Two of them bet on it before and after: the second one's vehicle is wrecked. A line is put into the text of the results.
        "stakes4": (8400, and_then(together(2, 3, arena=1, seed=720, last=5000), presses(
            (6400, A), (6500, RIGHT), (6540, LEFT), (6580, RIGHT), (6700, A), (7400, A)),
            of_port_b(presses((6520, RIGHT), (6720, A)))),
            "4700 [8c20c154]; 4700 [8c20c154] ? 8c080720([8c20c154]); 5400 8c1e8810 = 20200214;"),
        # His vehicle is wrecked, he does not want another try, and then the main menu has the last match once more, with X.
        "replays": (9000, and_then(one_player(0, arena=1, craft=3, last=0), presses((6400, Y), (7100, X))),
                    "4700 [8c20c150]; 4700 [8c20c150] ? 8c080720([8c20c150]);"),
    }


def with_vehicles(arena, seed, vehicles, more=()):
    """a battle in which these five drive, by their numbers (port/vehicles.h), the player's first: also those that a player
    has to win before the menus offer them. It is chosen like any other, and then what the menus leave for the match is
    written over, just before it is loaded."""
    mine, *others = (f"{number:02x}" for number in vehicles)
    calls = f"3355 8cb5a7f4 = {mine}00{arena:02x}01; 3355 8cb5a7f8 = {others[2]}{others[1]}{others[0]}ff; "
    calls += f"3355 8cb5a7fc = 01ffff{others[3]};"
    return 9800, one_player(0, arena=arena, craft=3, seed=seed), " ".join([calls, *more])


def with_calls(battle):
    return battle.frames, *with_vehicles(battle.arena, battle.seed, battle.numbers, battle.calls)[1:]


def runs():
    """{name: (frames, script), and what else is to be called}. Out of many these were chosen for how much of the game they
    get to that no other does. In those that wait nobody plays, so that the match comes to its end."""
    return {
        "battle1": (9800, one_player(0, arena=1, craft=3, seed=401)),
        "battle4": (9800, one_player(0, arena=4, craft=5, seed=412)),
        "battle4b": (9800, one_player(0, arena=4, craft=4, seed=404)),
        "battle6": (9800, one_player(0, arena=6, craft=2, seed=406)),
        "battle7": (9800, one_player(0, arena=7, craft=10, seed=415)),
        "battle2": (9800, one_player(0, arena=2, craft=3, seed=502)),
        "battle3": (9800, one_player(0, arena=3, craft=3, seed=503)),
        "battle5": (9800, one_player(0, arena=5, craft=4, seed=505)),
        "tournament": (9800, one_player(1, seed=1)),
        "stakes1": (9800, one_player(2, arena=1, craft=1, seed=500)),
        "versus4": (9800, together(2, 0, arena=4, seed=660)),
        "cooperative7": (9800, together(2, 1, arena=7, seed=650)),
        "hunt6": (9800, together(2, 4, arena=6, seed=620)),
        **{f"hunt{k}": (9800, together(2, 4, arena=k, seed=620+k)) for k in (0,1,2,3,4,5,7)},
        "three3": (9800, together(3, arena=3, seed=630)),
        **{f"four{k}": (9800, together(4, arena=k, seed=640 + k)) for k in (0, 5, 7)},
        "tournament2": (9800, together(2, 2, arena=1, seed=730)),
        # Hunts last three minutes. After them it says how good one was, and with A begins the next one.
        "droids": (17600, and_then(one_player(3, arena=1, craft=2, seed=700, last=15400), presses((16000, A), (16400, A)))),
        "droids2": (17600, and_then(together(2, 4, arena=2, seed=710, last=15400), presses((16000, A), (16400, A)))),
        "wait0": (18000, one_player(0, arena=0, craft=2, last=0)),
        "wait4": (18000, one_player(0, arena=4, craft=3, last=0)),
        "vehicles1": with_vehicles(1, 501, (0, 1, 2, 3, 4)),
        "vehicles2": with_vehicles(2, 504, (1, 12, 11, 10, 7)),
        "vehicles3": with_vehicles(3, 502, (5, 6, 7, 8, 9)),
        "vehicles5": with_vehicles(5, 505, (11, 9, 3, 0, 8)),
        "vehicles6": with_vehicles(6, 503, (10, 11, 12, 5, 6)),
        "vehicles7": with_vehicles(7, 506, (12, 2, 4, 7, 10)),
    } | until_they_end() | {name: with_calls(battle()) for name, battle in port_calls.BATTLES.items()}


def cases():
    return {name: (frames * FRAME_CYCLES, {"KR_MAPLE_SCRIPT": script} | ({"PORT_CHECK_CALL": calls[0]} if calls else {}))
            for name, (frames, script, *calls) in runs().items()} | {
        # The game makes its save on a new memory unit, and finds that at its next start.
        "saves1": (check_saves.CREATE_RUN, {"KR_MAPLE_SCRIPT": check_saves.CREATE_SCRIPT, "KR_MAPLE_MEMORY": ""}),
        # In the end that is deleted, and all there is for the unit's own screen is shown there.
        "saves2": (check_saves.LOAD_RUN, {"KR_MAPLE_SCRIPT": check_saves.check.START, "KR_MAPLE_MEMORY": "saves1", "PORT_CHECK_CALL":
                                          " ".join(f"{240 + 5 * i} 8c0b93a0({i},1);" for i in range(5)) + " 265 8c0b8b20(0,8c0db718);"}),
        # Every controller has a motor (tools/swd_check.c). In this match with four of them some calls run them in more ways than it
        # does by itself. Two runs in the menus follow.
        "motors1": (7200 * FRAME_CYCLES, {"KR_MAPLE_SCRIPT": together(4, arena=7, seed=647, last=7200)} | port_menus.WITH_MOTORS(
            "5000 8c054460(0,14); 5005 8c054480(0,ff,3,40); 5040 8c054480(1,c8,0,3); 5120 8c054480(2,5f,2,7); 5140 8c054460(3,5);"
            "5142 8c054460(3,2); 5160 8c054460(0,ff)")),
    } | port_menus.cases()
