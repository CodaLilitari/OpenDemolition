"""Battles in which what hardly ever happens is made to happen, for comparing the port with the original (tools/port_runs.py).

The dice, the computer's vehicles and a minute or two leave out a good part of what a match can come to. In these the
game's own routines are also called from outside, at chosen frames and as the game itself would call them (PORT_CHECK_CALL,
docs/port.md of katana-recomp): a special weapon is fired whatever its power, an object is told that it touches something, a
vehicle is put in front of another. Frames are the checker's: what the menus' script presses at 4,700 is at 4,030 here."""

import struct

EVERYTHING, TOLD, MOVING = 0x8C20C160, 0x8C20C20C, 0x8C214448       # lists of objects (port/objects.h)
FIND, FIND_IN_TREE, MAKE, MARK_ON, FIND_MARK, HANG_LAST, SEEN_FROM = (
    0x8C077900, 0x8C0784A0, 0x8C073060, 0x8C073500, 0x8C073E40, 0x8C073C80, 0x8C0BF380)
TICK, BEGIN, TIME_IS_UP, TOUCHES, END, REACHED, HOW_LARGE, MAKES, HURT, WRECKED, SPECIAL, TAKEN = range(12)          # messages
FIRE, WOULD_HIT, DESTROYED, HAS_CAMERA = 14, 15, 17, 19
HAND_BOX = "8c0deee0"                                                # bounds that are always there (port/rancor.c)
EDGE = "[8c1f824c]"                                                  # where the arena begins
FOR_MONEY = "8c0e540c = [8c0e540c] + 100"                            # turns any match into one for money
GROUND = 100.0                                                       # a height below any ground
NOBODY = "0"

LANDSPEEDER, BOBA_FETT, AT_ST, SNOWSPEEDER, SWOOP, AAT, SKIFF, PODRACER, STAP, RANCOR, CLOUD_CAR, SPEEDER_BIKE, SITH_SPEEDER = range(13)
METHODS = (0x8C0AC6A0, 0x8C0B72C0, 0x8C0B0D40, 0x8C0B2E00, 0x8C0B58E0, 0x8C0AE820, 0x8C0B1400, 0x8C0ADC20, 0x8C0AFA20,
           0x8C0B4E40, 0x8C0B3AE0, 0x8C0B7DA0, 0x8C0B8580)


def real(number):
    """a float as the word that it is kept as"""
    return "%08x" % struct.unpack("<I", struct.pack("<f", number))[0]


class Battle:
    """one of them. Everything it names is a text in the language of the calls: [8c00c000] is what is kept there."""

    def __init__(self, arena, seed, *vehicles, start=4990):
        self.arena, self.seed, self.numbers, self.start = arena, seed, vehicles, start
        self.calls, self.places, self.free, self.only_if = [], {}, 0x8C00C000, ""
        self.frames = 9800                                          # how long it is played
        self.vehicles = [self.find(start, METHODS[number]) for number in vehicles]

    def do(self, frame, *texts):
        self.calls += [f"{frame} {self.only_if and self.only_if + ' ? '}{text};" for text in texts]

    def if_there(self, thing):
        """what follows is only done if there is such a thing, until this is called with nothing"""
        self.only_if = thing

    def room(self, words=1):
        """memory below the program, where only what started it has ever been"""
        at = self.free
        self.free += 4 * words
        assert self.free <= 0x8C010000
        return at

    def keep(self, frame, text):
        """what that is then, for all later frames"""
        at = self.room()
        self.do(frame, f"{at:x} = {text}")
        return f"[{at:x}]"

    def find(self, frame, method, among=EVERYTHING):
        """the first object with this method"""
        return self.keep(frame, f"{FIND:x}({among:x},{method:x})")

    def find_in_tree(self, frame, method):
        return self.keep(frame, f"{FIND_IN_TREE:x}([8c20c1d0],{method:x})")

    def tell(self, frame, who, message, argument="0"):
        self.do(frame, f"[{who}]({who},{message:02x},{argument})")

    def aim(self, frame, who, at):
        self.do(frame, f"{who}+124 = {at}")

    def put(self, frame, who, beside, x, y, z, frames=1):
        """puts a vehicle where another sees (x, y, z), for so many frames, and stops it"""
        if (x, y, z) not in self.places:
            at = self.places[x, y, z] = self.room(3)
            self.calls += [f"{self.start} {at + 4 * i:x} = {real(part)};" for i, part in enumerate((x, y, z))]
        for now in range(frame, frame + frames):
            self.do(now, *(f"{SEEN_FROM:x}({beside}+20,{self.places[x, y, z]:x},{who}+{place})" for place in ("50", "74")))
            self.do(now, *(f"{who}+{speed:x} = 0" for speed in (0xA8, 0xAC, 0xB0, 0xB8, 0xBC, 0xC0)))

    def drive(self, frame, who, x, z):
        """gives it a speed"""
        self.do(frame, f"{who}+a8 = {real(x)}", f"{who}+b0 = {real(z)}")

    def touch(self, frame, who, other, bounds=None, other_bounds=None, part=None):
        """tells one that it touches another. There is room for what the game writes over a contact."""
        at = self.room(20)
        words = who, other, bounds or f"[{who}+88]", other_bounds or f"[{other}+88]", part or who, other
        self.do(frame, *(f"{at + 4 * i:x} = {word}" for i, word in enumerate(words)))
        self.tell(frame, who, TOUCHES, f"{at:x}")

    def zone(self, frame):
        """bounds that hold everything, of the kind that nobody bumps into"""
        at = self.room(2)
        self.do(frame, f"{at:x} = 00010001", f"{at + 4:x} = 0")
        return f"{at:x}"

    def shot(self, frame, strength=5):
        """something that others take for a shot"""
        at = self.room(48)
        self.do(frame, f"{at + 8:x} = 8", f"{at + 0x1C:x} = {strength << 16 | strength:08x}")
        return f"{at:x}"

    def special(self, frame, who, at=None):
        """fires its special weapon, whatever it is charged with, at what it aims at already or at this one"""
        if at:
            self.aim(frame, who, at)
        self.tell(frame, who, SPECIAL)

    def keep_alive(self):
        # The budget counts video refreshes. Loading uses some before the game
        # starts counting calls to its frame routine, especially on the frame clock.
        self.frames = 10100
        for frame in range(4090, 9200, 60):
            self.do(frame, *(f"{vehicle}+1c = 7fff7fff" for vehicle in self.vehicles))


def landspeeder_to_swoop():
    b = Battle(1, 501, LANDSPEEDER, BOBA_FETT, AT_ST, SNOWSPEEDER, SWOOP)
    landspeeder, boba, at_st, snowspeeder, swoop = b.vehicles
    for vehicle in b.vehicles:
        b.tell(5000, vehicle, TICK)                                 # a second one in a frame

    # The Landspeeder's rings: one meets Boba Fett, one goes into the ground, and one meets who sent it.
    RING = 0x8C0AC420
    # A ring can already hit the ground on its first tick. Use it in the same
    # call to the frame routine that makes it, before the world moves again.
    b.special(5010, landspeeder, boba)
    b.touch(5010, b.find(5010, RING), boba)
    b.special(5030, landspeeder)
    b.do(5030, f"{b.find(5030, RING)}+54 = {real(GROUND)}")
    b.special(5060, landspeeder)
    b.touch(5060, b.find(5060, RING), landspeeder)
    b.tell(5100, landspeeder, WOULD_HIT, landspeeder)
    b.tell(5100, landspeeder, WOULD_HIT, snowspeeder)
    b.tell(5100, landspeeder, HAS_CAMERA)

    # Boba Fett's rocket: one that hangs on him still, and is let go; one that comes down among three; one into the ground.
    ROCKET = 0x8C0B68E0
    mine = b.keep(5205, f"{MAKE:x}([{boba}+84],1,c0,8)")
    b.do(5205, f"{HANG_LAST:x}({boba},{mine})")
    for place, word in ((0, f"{ROCKET:x}"), (4, "20000000"), (0xA8, boba), (0xAC, at_st), (0xBC, "f0"), (0xB0, 0), (0xB4, 0), (0xB8, 0)):
        b.do(5205, f"{mine}+{place:x} = {word}")
    b.tell(5205, mine, TICK, "1")
    b.tell(5206, mine, TIME_IS_UP)
    b.special(5210, boba, at_st)
    rocket = b.find(5211, ROCKET)
    b.do(5215, f"{b.keep(5215, f'{MARK_ON:x}({landspeeder},8001)')} = ffffb001")       # something comes off the Landspeeder
    b.put(5215, at_st, rocket, 1, 0, 1)
    b.put(5215, snowspeeder, rocket, -1, 0, 2)
    b.put(5215, landspeeder, rocket, 1, 0, 2)
    b.tell(5216, rocket, TOUCHES)
    b.special(5500, boba)
    b.do(5501, f"{b.find(5501, ROCKET)}+54 = {real(GROUND)}")

    # The AT-ST's shells
    SHELL = 0x8C0AFD60
    b.special(5560, at_st, landspeeder)
    b.touch(5562, b.find(5561, SHELL), landspeeder)
    b.touch(5575, b.find(5575, SHELL), swoop)
    shell = b.find(5590, SHELL)
    b.do(5590, f"{shell}+8 = 3")
    b.touch(5591, shell, snowspeeder)
    b.tell(5602, b.find(5602, SHELL), TIME_IS_UP)

    # The Snowspeeder catches the one behind it, twice: until its time is up, with another one ahead, and until that one is
    # too far away. Then it fires without a target.
    gun = f"[{snowspeeder}+15c]"
    b.put(5700, landspeeder, snowspeeder, 0, -.3, -4, frames=40)
    b.special(5700, snowspeeder, landspeeder)
    b.special(5702, snowspeeder)
    b.put(5760, boba, snowspeeder, 2, 0, 6)
    b.tell(5760, gun, TIME_IS_UP)
    b.put(6060, swoop, snowspeeder, 0, -.3, -5, frames=40)
    b.special(6060, snowspeeder, swoop)
    b.put(6110, swoop, snowspeeder, 0, 0, -20, frames=4)
    b.special(6370, snowspeeder, NOBODY)
    b.aim(6371, snowspeeder, swoop)
    b.tell(6373, gun, WRECKED)

    # The Swoop's ball: against one after the other, its last one, into the ground, and against a shot. Then its gunner has
    # no target any more.
    BALL = 0x8C0B5540
    for i, target in enumerate((at_st, landspeeder, boba, snowspeeder) * 2):
        frame = 6201 + 20 * i
        b.special(frame - 1, swoop, target)
        ball = b.find(frame, BALL)
        if i == 1:
            b.do(frame, f"{ball}+8 = 01000008")
        if i == 2:
            b.do(frame, f"{ball}+54 = {real(GROUND)}")
        elif i == 3:
            b.touch(frame, ball, b.shot(frame), other_bounds="0")
        else:
            b.touch(frame, ball, target)
    for frame in range(6380, 6460):
        for walker, target in ((swoop, boba), (at_st, landspeeder)):
            b.do(frame, f"{walker}+e8 = 0800c800")
            b.aim(frame, walker, target if frame < 6420 else NOBODY)
    b.aim(6460, swoop, boba)
    b.aim(6460, at_st, landspeeder)

    b.tell(6500, at_st, DESTROYED)
    b.tell(6520, at_st, REACHED)
    b.tell(6521, at_st, HOW_LARGE)
    return b


def podracer_to_rancor():
    b = Battle(1, 501, PODRACER, AAT, SKIFF, STAP, RANCOR)
    podracer, aat, skiff, stap, rancor = b.vehicles
    for vehicle in b.vehicles:
        b.tell(5000, vehicle, TICK)

    # The Podracer's field: against the Skiff and against a shot, at the edge of the arena, in all of its phases. Its cockpit
    # against something that it can break and something too strong.
    FIELD = 0x8C0ACAC0
    b.special(5010, podracer, skiff)
    field = b.find(5013, FIELD, TOLD)
    b.touch(5013, field, skiff)
    b.touch(5015, field, b.shot(5015), other_bounds="0")
    b.do(5016, f"{field}+8 = 00000a00")
    b.tell(5016, field, REACHED)
    b.tell(5016, field, REACHED)
    b.do(5017, f"{field}+8 = 0000f000")
    b.tell(5017, field, REACHED)
    b.do(5018, f"{field}+8 = 0")
    b.do(5020, f"{podracer}+50 = {EDGE}")
    b.tell(5060, podracer, HAS_CAMERA, f"[{podracer}+13c]")
    b.tell(5060, podracer, DESTROYED)
    cockpit = f"[{podracer}+160]"
    for frame, other in ((6340, skiff), (6350, rancor)):
        b.put(frame, other, podracer, 0, 0, -3)
        b.drive(frame, cockpit, .2, -.3)
        b.touch(frame + 1, cockpit, other)
    b.special(6360, podracer)
    b.do(6365, f"{podracer}+50 = {EDGE}")

    # The AAT's ball: its time is up, against one that is frozen, against the same one twice, against a shot and against nothing.
    BALL = 0x8C0AE120
    b.special(5100, aat, stap)
    ball = b.find(5101, BALL)
    b.do(5101, f"{stap}+4 = [{stap}+4]+4000000")
    b.touch(5102, ball, stap)
    b.do(5103, f"{stap}+4 = [{stap}+4]+fc000000")
    b.tell(5103, ball, BEGIN)
    b.do(5105, f"{ball}+8 = 01000003")
    b.special(5150, aat)
    ball = b.find(5151, BALL)
    b.touch(5151, ball, podracer)
    b.touch(5152, ball, podracer)
    b.touch(5153, ball, b.shot(5153), other_bounds="0")
    b.touch(5155, ball, f"{b.room(48):x}", other_bounds="0")

    # The STAP's beam to one behind it, until its time is up, and to one in front
    BEAM = 0x8C0AEFA0
    b.special(5200, stap, podracer)
    b.put(5200, podracer, stap, 1, 0, -3, frames=40)
    b.tell(5245, b.find(5241, BEAM, TOLD), TIME_IS_UP)
    b.special(5440, stap, aat)
    b.put(5440, aat, stap, 0, 0, 2, frames=30)

    # The Skiff's fireball: into the ground, until its time is up, and against the Rancor
    FIRE_BALL = 0x8C0B1240
    b.special(5500, skiff, rancor)
    b.do(5501, f"{b.find(5501, FIRE_BALL)}+54 = {real(GROUND)}")
    b.special(5520, skiff)
    b.do(5521, f"{b.find(5521, FIRE_BALL)}+bc = 1")
    b.special(5540, skiff)
    b.touch(5541, b.find(5541, FIRE_BALL), rancor)

    # The Rancor gets hold of the Podracer; then of nobody, with two near it; and it dies.
    def hand(frame):
        arm = b.room(2)
        b.do(frame, f"{arm:x} = {FIND_MARK:x}({rancor},801f,{arm + 4:x})")
        return f"[{arm:x}]", b.keep(frame, f"[[{arm:x}]+9c]")
    b.special(5600, rancor)
    arm, claw = hand(5601)
    b.touch(5648, claw, b.shot(5648), HAND_BOX, "0")
    b.touch(5650, claw, podracer, HAND_BOX)
    b.touch(5652, claw, podracer, HAND_BOX)
    b.tell(5653, claw, FIRE)
    b.special(5900, rancor)
    b.put(6000, skiff, rancor, 2, 0, 3, frames=12)
    b.put(6000, podracer, rancor, -2, 0, 4, frames=12)
    b.special(6300, rancor)
    arm, claw = hand(6310)
    b.tell(6312, claw, REACHED)
    b.touch(6320, rancor, skiff, part=arm)
    b.tell(6400, rancor, DESTROYED)
    b.tell(6430, rancor, REACHED)
    b.special(6431, rancor)
    b.do(6440, f"{rancor}+fc = 0000021c")                           # Its body is taken away later.
    b.do(6470, f"{rancor}+fc = 00000258")
    for vehicle in b.vehicles:
        b.aim(6330, vehicle, skiff)
        b.tell(6330, vehicle, WOULD_HIT, vehicle)
    return b


def those_to_win():
    b = Battle(1, 501, SPEEDER_BIKE, CLOUD_CAR, SITH_SPEEDER, RANCOR, SNOWSPEEDER)
    bike, cloud_car, sith, rancor, snowspeeder = b.vehicles
    for vehicle in b.vehicles:
        b.tell(5000, vehicle, TICK)

    # The Speeder Bike's grenade: on the Cloud Car, its bang on two vehicles and on something else, and without a target
    b.special(5010, bike, cloud_car)
    b.special(5080, bike)
    b.touch(5110, b.find(5110, 0x8C0B7A80), cloud_car)
    bang = b.find(5111, 0x8C0B7880)
    b.touch(5111, bang, cloud_car, HAND_BOX)
    b.touch(5111, bang, bike, HAND_BOX)
    thing = b.keep(5111, f"{MAKE:x}([{cloud_car}+84],0,1b0,8)")
    b.put(5111, thing, bang, .2, 0, .2)
    b.touch(5111, bang, thing, HAND_BOX)
    b.tell(5112, bang, MAKES)
    b.tell(5112, bang, BEGIN)
    b.special(5200, bike, NOBODY)

    # The Cloud Car's bomb: two on the Rancor, one into the ground, one until its time is up, one without a target
    BOMB = 0x8C0B3860
    b.put(5300, rancor, cloud_car, .2, 0, 5)
    b.special(5300, cloud_car, rancor)
    b.touch(5303, b.find(5301, BOMB), rancor)
    b.special(5304, cloud_car)
    b.touch(5305, b.find(5305, BOMB), rancor)
    b.special(5340, cloud_car)
    b.do(5341, f"{b.find(5341, BOMB)}+54 = {real(GROUND)}")
    b.special(5360, cloud_car)
    b.do(5361, f"{b.find(5361, BOMB)}+bc = 1")
    b.special(5380, cloud_car, NOBODY)
    b.aim(5381, cloud_car, rancor)
    b.tell(5385, cloud_car, HAS_CAMERA, f"[{bike}+13c]")

    # The lightsaber: against four vehicles, a gun's shot, and once more with bounds that hold everything
    SABER = 0x8C0B8240
    b.special(5400, sith, bike)
    for i, other in enumerate((bike, cloud_car, rancor, snowspeeder)):
        saber = b.find(5403 + 4 * i, SABER, MOVING)
        b.put(5403 + 4 * i, other, sith, 0, 0, 1)
        b.do(5403 + 4 * i, f"{saber}+8 = 00000508")
        b.touch(5403 + 4 * i, saber, other, HAND_BOX)
    zone, shot = b.zone(5420), b.shot(5420)
    b.do(5420, f"{shot} = 8c085040", f"{shot}+b0 = {real(.5)}")
    b.touch(5420, saber, shot, zone, "0")
    b.touch(5421, saber, bike, zone)
    for vehicle in b.vehicles:
        b.aim(5450, vehicle, cloud_car)
        b.tell(5450, vehicle, WOULD_HIT, vehicle)
    return b


# The methods of what an arena has for itself when a match begins: first what is in the tree, then the others
DESERT, HOTH, NABOO, DEATH_STAR, DAGOBAH, MOS_EISLEY, YAVIN, CLOUD_CITY = range(8)
THINGS = (
    ((0x8C0A6BE0, 0x8C0A7EA0, 0x8C0A8360, 0x8C0A8820, 0x8C0A91E0), (0x8C0A60A0, 0x8C0A7300, 0x8C0A8F80)),
    ((0x8C093800, 0x8C094C20, 0x8C093CE0, 0x8C095200, 0x8C095A40), (0x8C093380, 0x8C094300, 0x8C095E20)),
    ((0x8C0A9D60, 0x8C0AA420, 0x8C0AB0A0, 0x8C0ABEC0, 0x8C0AC020), (0x8C0A93A0, 0x8C0A9940, 0x8C0AB540)),
    ((0x8C09B500, 0x8C09C380, 0x8C09CDC0, 0x8C09D700, 0x8C09DFE0, 0x8C09DA00), (0x8C09A3C0,)),
    ((0x8C09EFE0, 0x8C09EB20, 0x8C09F940, 0x8C09FD40, 0x8C0A08E0, 0x8C0A0A20), (0x8C0A05A0, 0x8C09FEE0)),
    ((0x8C0968C0, 0x8C0971A0, 0x8C096DA0, 0x8C0982C0, 0x8C0988A0, 0x8C098540, 0x8C0995E0, 0x8C099760), (0x8C097900,)),
    ((0x8C0A4100, 0x8C0A3C40, 0x8C0A5280, 0x8C0A5D20), (0x8C0A38C0, 0x8C0A4800, 0x8C0A59A0)),
    ((0x8C0A2A60, 0x8C0A1C40, 0x8C0A2160, 0x8C0A2940, 0x8C0A2380, 0x8C0A2D40, 0x8C0A3220, 0x8C0A34E0), (0x8C0A3460,)))


WITH_ENGINES = 0x8C0995E0


def arena(number):
    """what an arena has for itself, one after the other: somebody drives into it, shoots at it, and destroys it"""
    b = Battle(number, 500 + number, BOBA_FETT, SNOWSPEEDER, SWOOP, STAP, RANCOR, start=4090)
    b.keep_alive()
    in_tree, others = THINGS[number]
    zone = b.zone(4100)
    for i, method in enumerate(in_tree + others):
        frame, vehicle = 4200 + 500 * i, b.vehicles[i % 5]

        def step(later):                                            # It may be gone.
            b.if_there("")
            thing = b.find_in_tree(frame + later, method) if method in in_tree else b.find(frame + later, method)
            b.if_there(thing)
            return frame + later, thing
        now, thing = step(0)
        b.put(now, vehicle, thing, .5, -.3, .5)
        b.touch(now, thing, vehicle, zone)
        now, thing = step(10)
        b.touch(now, thing, vehicle)
        for later in (20, 35, 65):                                  # A machine in the Desert begins after three.
            now, thing = step(later)
            b.touch(now, thing, b.shot(now), other_bounds="0")
        for later, strength in ((30, "14"), (40, "14"), (50, "14"), (200, "2000")):
            now, thing = step(later)
            b.tell(now, thing, HURT, strength)
        if method != WITH_ENGINES:                                  # That has nothing left by now.
            for later, what in ((260, "0"), (262, "1")):            # for what is not hurt by that
                now, thing = step(later)
                b.tell(now, thing, WRECKED, what)
    b.if_there("")
    if number % 2:                                                  # Stations want money.
        b.do(4100, FOR_MONEY)
    if number == CLOUD_CITY:                                        # Two fall off, and two take the lift.
        b.do(4180, f"{b.vehicles[0]}+54 = {real(80)}")
        b.do(6000, f"{b.vehicles[1]}+54 = {real(80)}")
        for frame, tower, vehicle in ((4900, 33, b.vehicles[2]), (7000, 34, b.vehicles[0])):
            b.touch(frame, b.keep(frame, f"8c078a20({tower:x})"), vehicle, zone)
    if number == DESERT:                                            # The Sandcrawler has been hurt enough to stop.
        crawler = b.find(4150, 0x8C0A7300)
        b.do(4150, f"{crawler}+1c = 01000100")
        b.tell(4151, crawler, HURT, "64")
    if number == DEATH_STAR:                                        # An exhaust vent, which smokes when somebody hits it
        vent = b.keep(4150, "8c078d80(8c09d5a0,[8c2143c0],3c,8)")
        b.do(4150, *(f"{vent}+{place + axis:x} = [{b.vehicles[0]}+{place + axis:x}]" for place in (0x50, 0x74) for axis in (0, 4, 8)))
        b.do(4150, f"8c077b00({vent})")
        for later in (10, 20, 140):
            b.touch(4150 + later, vent, b.shot(4150 + later), other_bounds="0")
        b.tell(4400, vent, HURT, "2000")
        # A generator is shot at twice within a second. Its field turns round, and for three seconds it throws whoever comes.
        generator, box = b.find_in_tree(4120, 0x8C09DA00), b.room()
        b.do(4120, f"{box:x} = 00020001")
        for frame in (4200, 4230):
            b.touch(frame, generator, b.shot(frame), bounds=f"{box:x}", other_bounds="0")
        for frame in (4260, 4270):
            b.touch(frame, generator, b.vehicles[1], zone)
    return b


def pawns():
    """the game with pawns on Naboo: numbers 70 to 77 against 87 to 94"""
    b = Battle(NABOO, 502, BOBA_FETT, SNOWSPEEDER, SWOOP, STAP, RANCOR, start=4090)
    player = b.vehicles[0]
    IS_CROWN = 0x8C0AB220
    pawn = {number: b.keep(4100, f"8c0778e0({EVERYTHING:x},{number:x},0)") for number in (*range(70, 78), *range(87, 95))}

    def push(frame, number, x, z, right, down):
        """the player's vehicle drives into it from the other side"""
        sign = [(way > 0) - (way < 0) for way in (right, down)]
        b.do(frame, f"{player}+50 = {real(x - 1.2 * sign[0])}", f"{player}+58 = {real(z - 1.2 * sign[1])}")
        b.do(frame, f"{player}+54 = [{pawn[number]}+54]")
        b.drive(frame, player, right, down)
        b.touch(frame, pawn[number], player)

    push(5400, 77, 1014, 982, 0, .25)
    b.touch(5405, pawn[77], player)                                 # while it moves
    push(5400, 70, 1038, 982, 0, .15)
    push(5500, 73, 1026, 978, .15, 0)
    push(5570, 73, 1034, 978, -.25, 0)
    push(5500, 71, 1034, 994, 0, .1)
    b.touch(5505, pawn[71], pawn[87])                               # Slowly: a crown comes, and somebody takes it.
    push(5600, 72, 1030, 974, 0, .25)
    b.touch(5605, pawn[72], pawn[88])                               # Fast: a weapon comes.
    push(5610, 94, 1010, 1030, 0, -.25)
    b.touch(5700, b.find(5700, IS_CROWN), player)
    b.touch(5700, pawn[74], b.shot(5700), other_bounds="0")
    push(6000, 75, 1018, 974, 0, .1)
    b.touch(6005, pawn[75], pawn[89])                               # A crown that nobody takes
    b.touch(6010, pawn[76], pawn[74])                               # Two that stand, and two of one side that move
    push(6020, 76, 1010, 998, 0, .1)
    b.touch(6025, pawn[76], pawn[74])
    b.tell(6030, pawn[90], HURT, "2000")
    b.tell(6040, pawn[91], END)
    return b


CONCUSSION, PROTON, TRACTOR, THERMAL = range(1, 5)                  # weapons (port/weapons.h); helpers have the numbers 6 to 8


def weapons(arena, others_too):
    """each weapon with each charge at somebody ahead"""
    b = Battle(arena, 510 + arena, SKIFF, AAT, AT_ST, SNOWSPEEDER, STAP, start=4090)
    b.keep_alive()
    if not others_too:
        b.do(4100, FOR_MONEY)
    for i in range(16):
        weapon, charge, frame = CONCUSSION + i // 4, i % 4, 4200 + 290 * i
        vehicle, target = b.vehicles[i // 4 if others_too else 0], b.vehicles[1 + i % 4]
        if vehicle == target:
            target = b.vehicles[0]
        if not charge:
            b.tell(frame - 10, b.keep(frame - 10, f"8c08b4c0({weapon},{vehicle}+50)"), TAKEN, vehicle)
        b.put(frame, target, vehicle, .3 * (charge - 1), -.3, 4 + charge)
        b.aim(frame, vehicle, target)
        b.do(frame, f"[{vehicle}+148]+1c = 00200020", f"{vehicle}+e8 = 08{64 * charge:02x}0000")
        b.tell(frame, f"[{vehicle}+148]", FIRE, vehicle)
    return b


def by_hand():
    """small routines that the game has for what hardly ever happens, or that nothing calls any more"""
    b = Battle(HOTH, 509, LANDSPEEDER, AAT, STAP, SWOOP, SKIFF, start=4090)
    mine, other, third, fourth, fifth = b.vehicles
    kit, tree, at = "[8c2143c0]", "[8c20c1d0]", b.room(16)
    in_tree, nobody_there = b.find_in_tree(4090, THINGS[HOTH][0][0]), f"{b.room(4):x}"

    def call(frame, address, *arguments):
        b.do(frame, f"{address:x}({','.join(arguments)})")

    def made(frame, piece):
        return b.keep(frame, f"{MAKE:x}({kit},{piece:x},a8,8)")

    # Looking for things, in lists and in the tree
    ALL, its_parent, topmost = f"{EVERYTHING:x}", "8c073d60", "8c073d80"         # None of them has a parent.
    call(4200, 0x8C077880, ALL, f"{METHODS[STAP]:x}")
    call(4200, 0x8C0783C0, tree, in_tree)
    call(4200, 0x8C0783C0, tree, mine)
    for listed, everybody in ((0x8C0779C0, ALL), (0x8C078580, tree)):
        call(4201, listed, everybody, its_parent, "0")
        call(4201, listed, everybody, topmost, "0")
    call(4202, 0x8C078500, tree, "63", "0")                        # a message that nobody knows
    b.do(4203, f"{at:x} = 0", f"{at + 4:x} = 800", f"{at + 8:x} = 0", f"{at + 12:x} = 800")
    b.do(4203, f"{nobody_there} = 1", f"{nobody_there}+4 = 2", f"{nobody_there}+8 = 1", f"{nobody_there}+c = 2")
    for box in (f"{at:x}", nobody_there):
        call(4203, 0x8C078B80, ALL, "1", "7f", box)
        call(4203, 0x8C078C00, tree, "1", "7f", box)
    call(4204, 0x8C079BA0, "8c079b60()")
    call(4204, 0x8C073540, f"[{kit}+4]", "0", "1")
    call(4204, 0x8C073540, f"[{kit}+4]", "0", "7777")

    # Things: how they move, what they are, and that they are gone
    for i, smoothly in enumerate((0x8C072F40, 0x8C072FA0, 0x8C072FE0)):
        thing = made(4210, 59 + i)
        call(4210, smoothly, thing)
        call(4210, 0x8C072EC0, thing)
    call(4211, 0x8C0732A0, thing, kit, "3b", "8")
    call(4211, 0x8C0732A0, thing, kit, "3c", "0")
    call(4211, 0x8C083440, thing, "40")
    call(4211, 0x8C08D4E0, thing)
    call(4212, 0x8C077AA0, thing)
    call(4213, 0x8C077C60, thing)
    call(4214, 0x8C0742C0, mine, f"{mine}+50", f"{at:x}")
    call(4214, 0x8C08E980, f"{mine}+50", "7c", "f2")
    call(4215, 0x8C08EDE0, "20404040")
    call(4215, 0x8C08F560, f"{mine}+50", f"{mine}+30", "3c")
    shakes = b.keep(4216, "8c078d80(8c07ad20,0,0ffff,0)")
    b.tell(4216, shakes, HOW_LARGE)
    b.tell(4216, shakes, BEGIN, mine)

    # What nobody looks at any more: the glare of a light, and a rectangle without a texture
    kind, glare, picture = b.room(16), b.room(10), b.room(10)
    b.do(4217, f"{kind + 4:x} = 00604020", f"{kind + 32:x} = 00020000", f"{kind + 36:x} = 08000000", f"{kind + 40:x} = 00200020",
         f"{kind + 44:x} = 04000001", f"{kind + 48:x} = 00100010")
    b.do(4217, f"{glare:x} = {real(330)}", f"{glare + 4:x} = {real(250)}", f"{glare + 32:x} = {kit}", f"{glare + 36:x} = {kind:x}")
    b.do(4217, *(f"{picture + 4 * i:x} = {real(part)}" for i, part in enumerate((10, 10, 50, 20, 0, 0, 5000))), f"{picture + 36:x} = 80ffffff")
    for x, y in ((10, 10), (-5, 10), (10, 700)):
        call(4217, 0x8C05B040, f"f{x}", f"f{y}")
    call(4217, 0x8C05ADE0, f"{glare:x}")
    call(4217, 0x8C0BE180, f"{picture:x}")

    # Roads on ground that has changed, memory, vectors, and what does nothing any more
    call(4220, 0x8C091600, "[8c21c5e4]")
    call(4220, 0x8C091700, "f1024", "f1024", "f900")
    call(4220, 0x8C08F6E0, "f1024", "f1024", "f10")
    call(4221, 0x8C0907E0, "8c0bdbe0(40)")
    call(4221, 0x8C0BDC40, b.keep(4221, "8c0bdce0(8c0bdbe0(20),40)"))
    call(4221, 0x8C0BDC40, b.keep(4221, "8c0bdce0(0,40)"))
    call(4222, 0x8C070880, f"{mine}+20", f"{other}+20")
    call(4222, 0x8C0BED60, f"{mine}+40", f"{at:x}")
    call(4222, 0x8C055B40)
    call(4222, 0x8C058840)
    for message in (BEGIN, TIME_IS_UP, DESTROYED):
        call(4223, 0x8C079080, "[8c21439c]", str(message))

    # The method that a vehicle would have without a module of its own, and its simpler way to drive
    IS_USUAL = 0x8C0832E0
    usual = b.keep(4300, f"{IS_USUAL:x}([{fifth}+84],7,0)")
    b.do(4300, f"{usual} = {IS_USUAL:x}")
    b.put(4300, usual, mine, 3, 0, 3)
    b.tell(4301, usual, BEGIN)
    for frame in range(4302, 4330):
        b.tell(frame, usual, TICK, "1")
    b.touch(4330, usual, mine)
    b.touch(4331, usual, b.shot(4331), other_bounds="0")
    b.tell(4340, usual, END)

    # A droid that walks: two of them, of which somebody catches one
    for frame in (4400, 4410):
        droid = b.keep(frame, f"8c078d80(8c07c4e0,{kit},3c,8)")
        b.do(frame, *(f"{droid}+{place + axis:x} = [{other}+{place + axis:x}]" for place in (0x50, 0x74) for axis in (0, 4, 8)))
        b.tell(frame, droid, HOW_LARGE)
        call(frame, 0x8C077B00, droid)
        b.tell(frame + 1, droid, REACHED, droid)
    b.touch(4700, droid, b.shot(4700), other_bounds="0")
    b.touch(4710, droid, third)
    b.tell(4420, f"[{mine}+13c]", TIME_IS_UP)                       # the camera

    # Money: what a station takes for its energy, and what hits are worth
    FILL_UP, COUNT_HIT = 0x8C081220, 0x8C081360
    b.do(4800, FOR_MONEY, "8c214368 = 0")
    call(4800, FILL_UP, mine, "1", "10")
    b.do(4801, "8c214368 = 3e8")
    for i, much in enumerate(("0", "10", "7", "200", "0fff")):
        call(4801 + i, FILL_UP, mine, str(i & 1), much)
    for by, how in (("0", 0), ("5", 0), ("5", 0), ("5", 1), ("5", 2)):
        call(4810, COUNT_HIT, other, mine, by, str(how))
    call(4811, COUNT_HIT, mine, other, "5", "1")

    # One bursts in ten seconds, unless somebody ends it with both kinds of weapons. One is taken away.
    call(5000, 0x8C080780, fourth)
    for frame, whose, how in ((5010, mine, 0), (5011, mine, 2), (5012, mine, 1)):
        call(frame, COUNT_HIT, fourth, whose, "5", str(how))
    call(5000, 0x8C080780, mine)
    b.do(8000, f"{third}+1c = 0")
    call(8900, 0x8C0802E0, third)
    call(8901, 0x8C0802E0, mine)                                    # not the last player's
    return b


def odds():
    """what nothing on the disc leads to, and what only comes with a fault: called as the game would"""
    b = Battle(DESERT, 520, BOBA_FETT, SNOWSPEEDER, SWOOP, STAP, RANCOR, start=4090)
    player, kit = b.vehicles[0], f"[{b.vehicles[0]}+84]"

    def call(frame, address, *arguments):
        b.do(frame, f"{address:x}({','.join(arguments)})")

    def words(frame, *given):
        at = b.room(len(given))
        b.do(frame, *(f"{at + 4 * i:x} = {word:x}" for i, word in enumerate(given)))
        return f"{at:x}"

    call(700, 0x8C061800, "8c0dbbec", "0")                          # a text over the title's picture, while the menus are open
    call(4100, 0x8C05E580)                                          # A memory unit has been put in or pulled out, somewhere.
    call(4100, 0x8C0B89E0)
    call(4100, 0x8C0B9360, "0")
    call(4100, 0x8C060640, words(4100, *range(1, 9)))
    call(4100, 0x8C0C0B80, "0", "5")                                # an error of the drive that is none
    call(4101, 0x8C04EA40)                                          # Kamui's and the films' errors
    call(4101, 0x8C0BE480)
    for droids in (0, 10, 20, 30):
        call(4102, 0x8C051A80, f"0{droids:x}")

    # Where roads meet there could be a model.
    model = b.keep(4110, f"8c073a20({kit},1)")
    b.do(4110, *(f"[[8c21c5dc]+{4 * i:x}]+1c = {model}" for i in range(0x5D)))

    # Kinds of chunks that no arena's file has: a picture for what shines, how much things can take, and lamps
    call(4120, 0x8C06B5C0, words(4120, 0x5A534D49, 12, 1, 128, 128), "14")
    strengths = words(4120, 0x64000000, 0xC8000000)
    call(4120, 0x8C06BDC0, b.vehicles[1], strengths, "4")
    call(4121, 0x8C06BDC0, b.vehicles[4], strengths, "8")
    call(4122, 0x8C06BE80, f"{b.room(47):x}", words(4120, *range(0x01020304, 0x01020309)))

    # Three objects that turn, and one that does not say in which leaf of the tree it stands
    for frame, method in ((4130, 0x8C0BC1E0), (4131, 0x8C0BC240), (4132, 0x8C0BC2A0)):
        thing = b.keep(frame, f"{MAKE:x}({kit},1,c0,8)")
        b.do(frame, f"{thing} = {method:x}", *(f"{thing}+{place + axis:x} = [{player}+{place + axis:x}]" for place in (0x50, 0x74)
                                              for axis in (0, 4, 8)))
        b.do(frame, f"8c077b00({thing})")
    node = b.room(8)
    b.do(4300, f"{node + 8:x} = {thing}")
    call(4300, 0x8C06B360, "[8c20c1d0]", f"{node:x}")

    call(4400, 0x8C06F9E0, "8c0d0000")                              # Where each kind of ground is in the picture: nonsense
    call(4401, 0x8C04DC60)                                          # The libraries end, and the console has it again.
    call(4401, 0x8C02C268)
    b.frames = 5400
    return b


BATTLES = {"odds": odds, "by_hand": by_hand, "pawns": pawns, "weapons0": lambda: weapons(DESERT, False), "weapons3": lambda: weapons(DEATH_STAR, True)}
BATTLES |= {"specials1": landspeeder_to_swoop, "specials2": podracer_to_rancor, "specials3": those_to_win}
BATTLES |= {f"arena{number}": lambda number=number: arena(number) for number in range(len(THINGS))}
