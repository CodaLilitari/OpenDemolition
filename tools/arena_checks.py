"""Level selection scripts and checks against the US V1.001 EXP layout."""

import re

if __package__:
    from . import inspect_exp
else:
    import inspect_exp


# Key, level stem, observed CD track, horizontal button edges (negative = left).
ARENAS = {
    "frames": ("DESERT", 5, 0),
    "hoth": ("HOTH", 6, 1),
    "naboo": ("NABOO", 7, 2),
    "deathstar": ("DETHSTAR", 8, 3),
    "dagobah": ("DAGOBAH", 9, 4),
    "moseisley": ("MOSEISLY", 10, 5),
    "yavin4": ("YAVIN4", 11, -2),
    "cloudcity": ("CLOUDCTY", 12, -1),
}
# Filename pointers in the US boot image's table at 0x8C0E54E8.
LEVEL_PATHS = {
    "DESERT": 0x8C0DA9A8, "HOTH": 0x8C0DA998, "NABOO": 0x8C0DA984, "DETHSTAR": 0x8C0DA970,
    "DAGOBAH": 0x8C0DA95C, "MOSEISLY": 0x8C0DA948, "YAVIN4": 0x8C0DA934, "CLOUDCTY": 0x8C0DA920,
}
VARIANTS = ("frames1", "right2450", "right2700")
WATCH = "8c079720,8c06c620,8c06bf00,8c0795c0,8c05d580"
SHELL = "/SHELL/SHELL.EXP"
COMMON = "/SHARED/COMMON.EXP"


def level(case):
    return ARENAS.get(case, ARENAS["frames"])


def script(base, frames, mask="0080"):
    events = base.split(",")
    for frame in frames:
        events.extend((f"{frame}:{mask}", f"{frame + 10}:0000"))
    return ",".join(sorted(events, key=lambda e: int(e.split(":")[0])))


def arena_scripts(base):
    for case, (_, _, steps) in ARENAS.items():
        frames = [1965 + 30 * i for i in range(abs(steps))]
        yield case, script(base, frames, "0080" if steps >= 0 else "0040")


def layout(track):
    files = {f["path"]: f for f in inspect_exp.survey(track)}
    expected = {SHELL, COMMON} | {f"/LEVELS/{stem}.EXP" for stem, _, _ in ARENAS.values()}
    if files.keys() != expected:
        raise ValueError("unexpected EXP file set")
    return files


def arguments(log):
    pattern = (r"args ([0-9a-f]{8}) hit=(\d+) cycle=(\d+) pr=([0-9a-f]{8}) "
               r"r4=([0-9a-f]{8}) r5=([0-9a-f]{8}) r6=([0-9a-f]{8}) r7=[0-9a-f]{8}")
    calls = {}
    for address, hit, cycle, pr, r4, r5, r6 in re.findall(pattern, log):
        if address != "8c061c80" and address not in WATCH.split(","):
            continue
        entries = calls.setdefault(address, [])
        if int(hit) != len(entries) + 1:
            raise ValueError(f"out-of-order sample at {address}")
        entries.append((int(cycle), pr, int(r4, 16), int(r5, 16), int(r6, 16)))
    return calls


def coverage(file, reads):
    """Count unique sectors within the file, including any partial final sector."""
    base = file["lba"] + 150
    stop = base + (file["size"] + 2047) // 2048
    sectors = set()
    for fad, count in reads:
        sectors.update(range(max(fad, base), min(fad + count, stop)))
    return sectors


def check(case, log, hits, files, reads, follow=False):
    """Check the two masked loads, all selected bundle sizes and one full level.

    The mask of the common file's bundles depends on what the game drew at random (the
    other vehicles in the arena), so a run on another timing may ask for another. With
    `follow` the mask is the one the game asked for, held to the same number of bundles,
    and everything below is checked against that."""
    name = f"/LEVELS/{level(case)[0]}.EXP"
    terrain = files[name]
    common = files[COMMON]
    for path, file in files.items():
        if not path.startswith("/LEVELS/"):
            continue
        required = (file["size"] + 2047) // 2048 if path == name else 0
        if len(coverage(file, reads)) != required:
            raise ValueError(f"incomplete or unexpected level reads for {path}")

    mask = {"right2450": 0x8000015D, "right2700": 0x80000257}.get(case, 0x80000157)
    calls = arguments(log)
    if follow:
        asked = [r6 for _, pr, _, _, r6 in calls.get("8c079720", ()) if pr == "8c050798"]
        known = (1 << len(common["bundles"])) - 1 | 0x80000000
        if len(asked) != 1 or asked[0] & ~known or bin(asked[0]).count("1") != bin(mask).count("1"):
            raise ValueError("unexpected mask of common bundles")
        mask = asked[0]
    selected = [i for i in range(len(common["bundles"])) if mask & (1 << i)]
    expected = []
    for file, indices, flag, caller in (
            (files[SHELL], range(len(files[SHELL]["bundles"])), 0, "8c0797d4"),
            (common, selected, 1, "8c0797d4"), (terrain, [0], 1, "8c06b506")):
        sectors = coverage(file, reads)
        for i in indices:
            bundle = file["bundles"][i]
            # R4 excludes the 8-byte header and 4-byte form type.
            expected.append((caller, bundle["size"] - 12, flag))
            first = file["lba"] + 150 + bundle["offset"] // 2048
            end = file["lba"] + 150 + (bundle["offset"] + bundle["size"] + 2047) // 2048
            if any(s not in sectors for s in range(first, end)):
                raise ValueError(f"missing sectors for {file['path']} bundle {i + 1}")

    screens = [(pr, r5, r6) for _, pr, _, r5, r6 in calls.get("8c061c80", ())]
    if screens != [("8c069f92", i, pc) for i, pc in enumerate((0x8C069020, 0x8C068820, 0x8C0668A0))]:
        raise ValueError("unexpected screen ID or handler")
    for address, count in zip(WATCH.split(","), (2, 1, terrain["objects"], len(expected), len(expected))):
        if hits[address] != count or len(calls.get(address, [])) != min(count, 16):
            raise ValueError(f"unexpected loader count at {address}")
    loaders = calls["8c079720"]
    if [(pr, r4, r6) for _, pr, r4, _, r6 in loaders] != [
            ("8c06a370", 0x8C0DCA14, 0x7FFFFFFF), ("8c050798", 0x8C0DA6EC, mask)]:
        raise ValueError("wrong shell or common file mask")
    level_call, = calls["8c06c620"]
    objects = calls["8c06bf00"]
    bundles, bins = calls["8c0795c0"], calls["8c05d580"]
    if level_call[2] != LEVEL_PATHS[level(case)[0]]:
        raise ValueError("level filename pointer differs from the expected arena")
    if level_call[1] != "8c079b48" or any(c[1] != "8c06c9e6" for c in objects):
        raise ValueError("unexpected level or object caller")
    if [(pr, size, flag) for _, pr, size, flag, _ in bundles] != expected:
        raise ValueError("XOBF order or size differs from selected file records")
    if any(c[1] != "8c079674" for c in bins):
        raise ValueError("unexpected BIN caller")
    times = [loaders[0][0]]
    for i, (outer, inner) in enumerate(zip(bundles, bins)):
        if i == len(files[SHELL]["bundles"]):
            times.append(loaders[1][0])
        if i == len(bundles) - 1:
            times.append(level_call[0])
        times.extend((outer[0], inner[0]))
    times.append(objects[0][0])
    if any(a >= b for a, b in zip(times, times[1:])):
        raise ValueError("unexpected order of EXP loader calls")
    return dict(level=name, path_address=f"{level_call[2]:08x}", objects=terrain["objects"], common_mask=f"{mask:08x}",
                common_bundles=[i + 1 for i in selected], common_sectors=len(coverage(common, reads)))
