"""Disc-backed first launch for OpenDemolition. Python 3.10+ with Tk 8.6.

SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
"""

import argparse
import mmap
import os
from pathlib import Path
from queue import Empty, SimpleQueue
import shutil
import subprocess
import sys
import threading

import swd_install as installer
import swd_update as updates

ROOT = Path(__file__).resolve().parents[1]
TITLE = "OpenDemolition"
BG, FIELD, EDGE = "#13142b", "#0e1024", "#424a72"
WHITE, SOFT, MUTED = "#f1f1ff", "#c6caef", "#a4aad4"
BRIGHT, GOLD, DARK = "#b4beff", "#ffc786", "#241b25"


QUALITY_SCALE = 8
QUALITY = dict(msaa=4, surface=16, picture=True, linear=True, sharpen=20, cinematics=2160)
FILTERS = (0, 2, 4, 8, 16)
SHARPENING = (0, 10, 20, 40, 60, 80, 100)


def data_dir():
    if os.name == "nt":
        base = Path(os.environ.get("LOCALAPPDATA") or Path.home() / "AppData/Local")
    elif sys.platform == "darwin":
        base = Path.home() / "Library/Application Support"
    else:
        base = Path(os.environ.get("XDG_DATA_HOME") or Path.home() / ".local/share")
    return base / TITLE


def settings(home):
    prefs = updates.preferences(home)
    folder = prefs.get("folder")
    if not isinstance(folder, str) or "\x00" in folder or not Path(folder).is_absolute():
        folder = home / "player"
    scale = prefs.get("scale")
    return Path(folder), scale if type(scale) is int and 1 <= scale <= 8 else 2, prefs.get("fullscreen") is True


def enhancements(home):
    """Only pass known options to the executable, even for hand-edited preferences."""
    saved = updates.preferences(home).get("enhancements")
    if not isinstance(saved, dict):
        return {}
    result = {name: True for name in ("recompiled", "wide", "picture", "linear", "audio", "ramp", "preload") if saved.get(name) is True}
    for key, choices in (("surface", FILTERS), ("sharpen", SHARPENING)):
        if type(saved.get(key)) is int and saved[key] in choices[1:]:
            result[key] = saved[key]
    if result.get("linear") or result.get("sharpen"):
        result["picture"] = True
    if type(saved.get("msaa")) is int and saved["msaa"] in (2, 4, 8):
        result["msaa"] = saved["msaa"]
    if type(saved.get("cinematics")) is int and saved["cinematics"] in (1080, 2160):
        result["cinematics"] = saved["cinematics"]
    path = saved.get("pack")
    if isinstance(path, str) and "\x00" not in path and Path(path).is_absolute() and Path(path).name:
        result["pack"] = path
        if saved.get("textures") is True:
            result["textures"] = True
            if saved.get("resident") is True:
                result["resident"] = True
    return result


def is_wide(options):
    """The recompiled player shows what the console drew, so it is never wider."""
    return bool(options.get("wide") and not options.get("recompiled"))


def enhancement_args(options):
    args = ["--aspect", "window"] if is_wide(options) else []
    pack = options.get("pack")
    if options.get("textures") and pack and Path(pack).is_dir():
        args.extend(["--textures", pack])
        if options.get("resident"):
            args.append("--preload-textures")
    if options.get("msaa"):
        args.extend(["--msaa", str(options["msaa"])])
    native = not options.get("recompiled")
    if native and options.get("surface"):
        args.extend(["--surface-filter", str(options["surface"])])
    if options.get("picture"):
        args.append("--hd-picture")
    if native and options.get("linear"):
        args.append("--linear-light")
    if native and options.get("sharpen"):
        args.extend(["--sharpen", str(options["sharpen"])])
    if options.get("cinematics") in (1080, 2160):
        args.append("--4k-cinematics" if options["cinematics"] == 2160 else "--hd-cinematics")
    if options.get("audio"):
        args.append("--hd-audio")
    if options.get("ramp"):
        args.extend(["--ramp", "2"])
    if options.get("preload"):
        args.append("--preload-chd")
    return args


def folder_label(folder):
    """Only abbreviate the actual default path. A separate profile may live on another drive."""
    if folder == data_dir() / "player":
        if os.name == "nt" and os.environ.get("LOCALAPPDATA"):
            return str(Path("%LOCALAPPDATA%") / TITLE / "player")
        if folder.is_relative_to(Path.home()):
            return "~/" + folder.relative_to(Path.home()).as_posix()
    return str(folder)


def player_note(folder, installed):
    """Identify the selected executable without running it. Older versions can share a release tag."""
    if not installed:
        return "Setup builds the native C player once. Keep the disc image in place."
    try:
        with installer.player_path(folder).open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as exe:
            if exe.find(b"quick-native.state\0") >= 0:
                return "Native C player ready. Keep the disc image in place."
            if exe.find(b"OpenDemolition Reference\0") >= 0:
                return "Recompiled reference selected. Choose an empty folder for a native build."
    except (OSError, ValueError):
        pass
    return "Using an existing player. Choose an empty folder for a new native build."


def check_player(player, options):
    """Existing players are reused by setup. Some share a version with newer builds."""
    flags = [arg.encode("ascii") + b"\0" for arg in enhancement_args(options)
             if arg in ("--aspect", "--hd-audio", "--hd-picture", "--msaa", "--textures", "--ramp", "--preload-chd",
                        "--preload-textures", "--hd-cinematics", "--4k-cinematics", "--surface-filter",
                        "--linear-light", "--sharpen")]
    if not flags:
        return
    with player.open("rb") as f:
        if not os.fstat(f.fileno()).st_size:
            raise OSError("Empty player executable. Choose an empty player folder to rebuild.")
        with mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as exe:
            if any(exe.find(flag) < 0 for flag in flags):
                raise OSError("This player predates these options. Choose an empty player folder to rebuild.")


def player_of(folder, options):
    """The port, or the player that has the game's own program"""
    return installer.recompiled_path(folder) if options and options.get("recompiled") else installer.player_path(folder)


def launch(folder, scale, fullscreen, options=None):
    args = [player_of(folder, options), "--scale", str(scale)]
    if fullscreen:
        args.append("--fullscreen")
    if options:
        check_player(args[0], options)
        args.extend(enhancement_args(options))
    # Player mode reads the verified image path and controls beside the executable.
    subprocess.Popen(args, cwd=folder, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))


def short_name(text, measure, width):
    """Keep the filename extension and as much of the beginning as fits."""
    if measure(text) <= width:
        return text
    for n in range(min(96, len(text) - 1), 0, -1):
        tail = max(1, n // 3)
        candidate = text[:n - tail] + "\u2026" + text[-tail:]
        if measure(candidate) <= width:
            return candidate
    return "\u2026"


def sdk_hint():
    for folder in (ROOT.parent / "sdl3", ROOT / "sdl3"):
        if any((folder / sub / "include/SDL3/SDL.h").is_file()
               for sub in ("", "x86_64-w64-mingw32")):
            return folder
    return None


class Setup:
    def __init__(self, root, home):
        import tkinter as tk
        from tkinter import font

        self.root, self.home = root, home
        self.folder, self.scale, self.full = settings(home)
        self.options = enhancements(home)
        self.quality_once = False
        self.pack_available = bool(self.options.get("pack") and Path(self.options["pack"]).is_dir())
        self.enhancing = False
        self.image = self.cc = None
        prefs = updates.preferences(home)
        saved = prefs.get("sdl")
        self.sdl = Path(saved) if isinstance(saved, str) and Path(saved).is_dir() else sdk_hint()
        if isinstance(prefs.get("cc"), str) and Path(prefs["cc"]).is_file():
            self.cc = prefs["cc"]
        self.auto, self.notice = updates.enabled(home), ""
        self.release, self.on_open = None, False
        self.installed = installer.is_installed(self.folder)
        self.player_note = player_note(self.folder, self.installed)
        if self.installed:
            self.image = Path((self.folder / "disc.txt").read_text(encoding="utf-8").strip())
        self.busy = self.advanced = False
        self.error = self.hover = ""
        self.focus = None
        self.events = SimpleQueue()
        root.title("OpenDemolition  |  Setup")
        root.configure(bg=BG)
        root.resizable(False, False)
        self.width = min(864, max(640, root.winfo_screenwidth() - 40))
        self.height = min(702, max(528, root.winfo_screenheight() - 90))
        self.pad = 40 if self.width >= 780 else 24
        self.right = self.width - self.pad
        self.compact = self.height < 619
        self.canvas = tk.Canvas(root, width=self.width, height=self.height,
                                bg=BG, bd=0, highlightthickness=0, takefocus=True)
        self.canvas.pack()
        self.banner = tk.PhotoImage(file=str(ROOT / "play/setup-header.png"))
        families = set(font.families(root))
        self.face = next((f for f in ("Segoe UI", "Helvetica Neue", "DejaVu Sans", "Arial")
                          if f in families), "TkDefaultFont")
        self.fonts = {}
        self.targets = {}
        self.canvas.bind("<Motion>", self.motion)
        self.canvas.bind("<Leave>", lambda e: self.point(""))
        self.canvas.bind("<Button-1>", self.click)
        root.bind("<KeyPress>", self.key)
        root.protocol("WM_DELETE_WINDOW", self.close)
        self.draw()
        self.canvas.focus_set()

    def text(self, x, y, text, size=16, color=WHITE, bold=False, anchor="w", limit=None):
        key = size, bold
        if key not in self.fonts:
            from tkinter import font
            self.fonts[key] = font.Font(self.root, family=self.face, size=-size,
                                        weight="bold" if bold else "normal")
        face = self.fonts[key]
        if limit:
            text = short_name(text, face.measure, limit)
        self.canvas.create_text(x, y, text=text, anchor=anchor, font=face, fill=color)

    def line(self, *points, color=EDGE, width=1):
        self.canvas.create_line(*points, fill=color, width=width)

    def panel(self, x, y, w, h, fill, border, cut=7):
        self.canvas.create_polygon(x + cut, y, x + w, y, x + w, y + h - cut,
                                   x + w - cut, y + h, x, y + h, x, y + cut,
                                   fill=fill, outline=border)

    def target(self, name, x, y, w, h, action, selected=False, primary=False):
        self.targets[name] = (x, y, x + w, y + h, action)
        hot = name in (self.hover, self.focus)
        fill = "#343a63" if hot else "#232747"
        edge = BRIGHT if hot else "#545d8b"
        if selected:
            fill, edge = "#414b80", "#98a4e5"
        if primary:
            fill, edge = ("#ffdc9e" if hot else GOLD), "#ffe1a4"
        self.panel(x, y, w, h, fill, edge)
        if self.focus == name:
            self.line(x + 8, y + h + 3, x + w - 8, y + h + 3, color=GOLD, width=2)

    def picker(self, name, y, label, hint, value, empty, action, disc=False):
        x, edge = self.pad, self.right
        h = 40 if self.compact else 46
        self.text(x, y, label, 17, WHITE, True)
        self.text(edge, y, hint, 14, MUTED, anchor="e")
        y += 15 if self.compact else 19
        mid = y + h // 2
        self.target(name, x, y, edge-x, h, action)
        self.canvas.create_rectangle(x+1, y+8, edge-118, y+h-1, fill=FIELD, outline="")
        self.canvas.create_rectangle(x+8, y+1, edge-118, y+h-1, fill=FIELD, outline="")
        self.line(edge-118, y, edge-118, y+h)
        self.text(edge - 59, mid, "Browse...", 16, WHITE, True, "center")
        c = self.canvas
        if disc:
            for r in (10, 3):
                c.create_oval(x+24-r, mid-r, x+24+r, mid+r, outline=BRIGHT, width=2)
            self.line(x+28, mid-4, x+30, mid-6, color=BRIGHT, width=2)
        else:
            self.line(x+14, mid-7, x+21, mid-7, x+24, mid-4, x+34, mid-4,
                      x+34, mid+7, x+14, mid+7, x+14, mid-7, color=BRIGHT, width=2)
            self.line(x+14, mid-1, x+34, mid-1, color=BRIGHT)
        self.text(x + 46, mid, str(value) if value else empty, 15,
                  WHITE if value else MUTED, limit=edge - x - 184)

    def display(self, y):
        x, right = self.pad, self.right
        gap = 20
        w = (right - x - 2*gap) // 3
        h = 40 if self.compact else 46
        self.text(x, y, "Render scale", 17, WHITE, True)
        self.text(x+w+gap, y, "Picture", 17, WHITE, True)
        self.text(right-w, y, "Display mode", 17, WHITE, True)
        y += 15 if self.compact else 19
        mid = y + h // 2
        self.panel(x, y, w, h, FIELD, EDGE)
        for name, dx, step in [("smaller", x, -1), ("larger", x+w-h, 1)]:
            self.target(name, dx, y, h, h, lambda d=step: self.adjust(d))
            a = dx + h//2
            self.line(a-3*step, mid-6, a+3*step, mid, a-3*step, mid+6, color=WHITE, width=2)
        n, wide = self.render_scale(), is_wide(self.options)
        size = 12 if self.compact else 14
        self.text(x+w//2, mid, f"{n}\u00d7  {480*n} lines" if wide else f"{n}\u00d7  {640*n} \u00d7 {480*n}",
                  size, WHITE, True, "center")
        self.either(x+w+gap, y, w, h, ("4:3", "Widescreen"), wide, self.shape)
        self.either(right-w, y, w, h, ("Windowed", "Fullscreen"), self.full, self.mode)

    def either(self, x, y, w, h, names, now, choose):
        """One of two, and which it is"""
        half, mid = (w - 6)//2, y + h//2
        for i, name in enumerate(names):
            dx = x + i*(half+6)
            selected = now == bool(i)
            self.target(name, dx, y, half, h, lambda k=i: choose(k), selected=selected)
            marked = selected and not self.compact
            if marked:
                self.line(dx+9, mid, dx+13, mid+4, dx+20, mid-5, color=GOLD, width=2)
            self.text(dx+half//2+(9 if marked else 0), mid, name, 12 if self.compact else 14, WHITE if selected else SOFT,
                      selected, "center")

    def enhancement_screen(self, first):
        x, right = self.pad, self.right
        pack = self.options.get("pack")
        self.picker("pack", first, "HD texture pack", "Folder of replacement PNGs",
                    pack, "Choose a pack folder", self.pick_pack)
        y = first + (82 if self.compact else 96)
        base = self.height - (59 if self.compact else 74)
        rows = (("textures", "Use texture pack", "Off, stream during play or preload"),
                ("msaa", "Anti-aliasing", "Smooth polygon edges"),
                ("surface", "Surface filter", "Keep distant ground textures clear at an angle"),
                ("picture", "Final picture", "Smooth edges and fit the window"),
                ("linear", "Linear light", "Preserve brightness when shrinking the picture"),
                ("sharpen", "Sharpening", "Bring out fine detail in the final picture"),
                ("cinematics", "HD cinematics", "Movie filter at 1080p or 2160p"),
                ("audio", "HD audio", "48 kHz stereo with peak protection"),
                ("ramp", "Pan and level", "Soften jumps over 2 ms"),
                ("preload", "Preload CHD", "Fewer disc reads, uses up to 1 GiB RAM"))
        active = self.launch_options()
        if active.get("recompiled"):
            rows = tuple(row for row in rows if row[0] not in ("surface", "linear", "sharpen"))
        step = (base - y - 26) // (len(rows) - 1)
        half = min(14, step // 2 - 2)
        for i, (key, label, note) in enumerate(rows):
            mid = y + step*i
            value = active.get(key)
            if key == "textures" and self.options.get("resident"):
                note = "Load first, up to 2 GiB video memory"
            if key == "textures" and pack and not self.pack_available:
                note = "Folder missing. Using originals."
            self.text(x, mid, label, 16, WHITE, True)
            self.text(x+183, mid, note, 14, MUTED, limit=right-x-294)
            self.target(key, right-94, mid-half, 94, 2*half, lambda k=key: self.change(k), selected=bool(value))
            text = f"{value}×" if value and key in ("msaa", "surface") else "On" if value else "Off"
            if key == "sharpen" and value:
                text = f"{value}%"
            if key == "cinematics" and value:
                text = f"{value}p"
            if key == "textures" and value:
                text = "Preload" if self.options.get("resident") else "Stream"
            self.text(right-47, mid, text, 15, GOLD if value else SOFT, True, "center")
        h = 43 if self.compact else 50
        self.target("defaults", x, base, 167, h, self.defaults)
        self.text(x+84, base+h//2, "Turn all off", 16, SOFT, True, "center")
        if not active.get("recompiled"):
            mid, span = (x+right-10)//2, min(276, right-x-362)
            self.target("quality", mid-span//2, base, span, h, self.quality, selected=self.quality_once)
            label = "Restore my settings" if self.quality_once else "Use 4K for one launch"
            self.text(mid, base+h//2, label, 15, GOLD if self.quality_once else WHITE, True, "center")
        self.target("start", right-177, base, 177, h, self.show_enhancements, primary=True)
        self.text(right-89, base+h//2, "Done", 18, DARK, True, "center")

    def quality(self):
        self.quality_once = not self.quality_once and not self.options.get("recompiled")
        self.draw()

    def render_scale(self):
        return QUALITY_SCALE if self.quality_once else self.scale

    def launch_options(self):
        # Apply the preset to this launch only. Save manual selections, never the overlay.
        return {**self.options, **QUALITY} if self.quality_once else self.options

    def change(self, key):
        if key in QUALITY:
            self.quality_once = False
        if key == "textures" and not self.options.get("textures") and not self.options.get("pack"):
            self.pick_pack()
            return
        if key == "textures" and self.options.get("textures"):
            if self.options.get("resident"):
                self.options.pop("resident")
            else:
                key = "resident"
        if key == "msaa":
            value = {0: 2, 2: 4, 4: 8, 8: 0}[self.options.get(key, 0)]
        elif key in ("surface", "sharpen"):
            steps = FILTERS if key == "surface" else SHARPENING
            value = steps[(steps.index(self.options.get(key, 0)) + 1) % len(steps)]
        elif key == "cinematics":
            value = {0: 1080, 1080: 2160, 2160: 0}[self.options.get(key, 0)]
        else:
            value = not self.options.get(key)
        if value:
            self.options[key] = value
            if key in ("linear", "sharpen"):
                self.options["picture"] = True
        else:
            self.options.pop(key, None)
            if key == "picture":
                self.options.pop("linear", None)
                self.options.pop("sharpen", None)
        self.draw()

    def defaults(self):
        self.quality_once = False
        self.options = {k: v for k, v in self.options.items() if k in ("pack", "wide", "recompiled")}
        self.draw()

    def show_enhancements(self):
        self.enhancing = not self.enhancing
        if self.enhancing and self.options.get("pack"):
            self.pack_available = Path(self.options["pack"]).is_dir()
        self.focus, self.hover, self.error = None, "", ""
        self.draw()

    def pick_pack(self):
        from tkinter import filedialog
        path = filedialog.askdirectory(parent=self.root, title="Choose the HD texture pack folder", mustexist=True)
        if path and Path(path).name:
            self.options.update(pack=str(Path(path)), textures=True)
            self.pack_available = True
            self.draw()

    def draw(self):
        c, x, right, bottom = self.canvas, self.pad, self.right, self.height
        c.delete("all")
        self.targets.clear()
        top = 0 if not self.compact else -16
        c.create_image(x-40, top, image=self.banner, anchor="nw")
        if self.release and not self.busy:
            self.update_screen(top, x, right, 154 if self.compact else 183)
            return
        self.text(x+2, top+(125 if self.compact else 133), "E N H A N C E M E N T S" if self.enhancing else
                  "B U I L D   S E T T I N G S" if self.advanced else
                  "P L A Y E R   S E T U P" if self.installed else "O N E - T I M E   S E T U P",
                  14, "#e2e3ff", True)
        first = 154 if self.compact else 183
        spacing = (bottom - first - (182 if self.compact else 224)) // 3
        self.line(x, first-24, right, first-24)
        self.line(x, first-24, x+68, first-24, width=2, color=GOLD)
        if self.enhancing:
            self.enhancement_screen(first)
            return
        if self.advanced:
            self.picker("sdl", first, "SDL3 development folder", "For the first build",
                        self.sdl, "Choose the unpacked SDL3 folder" if os.name == "nt"
                        else "Use system SDL3 (pkg-config)", self.pick_sdk)
            self.picker("compiler", first+spacing, "C compiler", "Optional override",
                        self.cc, "Detect GCC or Clang automatically", self.pick_compiler)
            y = first + 2*spacing
            self.text(x, y, "Windows x64" if os.name == "nt" else "Using system tools", 17, WHITE, True)
            lines = (("Choose the SDL3 VC folder for Clang with Visual Studio build tools.",
                      "For x64 MinGW-w64 GCC, choose the SDL3 MinGW folder.")
                     if os.name == "nt" else
                     ("Install a C compiler and SDL3 development files.",
                      "Choose an SDL3 folder above if pkg-config cannot find them."))
            for i, hint in enumerate(lines):
                self.text(x, y+27+i*21, hint, 15, SOFT)
        else:
            self.picker("image", first, "Disc image", "Dreamcast    /    US V1.001",
                        self.image.name if self.image else None, "Choose your .chd or .gdi file",
                        self.pick_image, disc=True)
            self.picker("folder", first+spacing, "Player folder", "Game, controls and saves",
                        folder_label(self.folder), "", self.pick_folder)
            self.display(first+2*spacing)
        rule = bottom - (102 if self.compact else 125)
        self.line(x, rule, right, rule)
        self.line(x, rule, x+44, rule, color=BRIGHT, width=2)
        h = 43 if self.compact else 50
        y = bottom - h - (16 if self.compact else 24)
        if self.busy:
            self.targets.clear()
            self.text(x, y-13, self.status, 15, SOFT, limit=right-x)
            self.panel(x, y+14, right-x, 10, FIELD, EDGE, 3)
            self.canvas.create_rectangle(x+1, y+15, x+int((right-x-2)*self.fraction), y+23,
                                         fill=GOLD, outline="")
            self.text(x, y+40, "Please keep this window open.", 14, MUTED)
            return
        note = "These tools are only needed to build a new player." if self.advanced else self.player_note
        if not self.advanced and self.quality_once:
            note = "4K quality for this launch only. Your usual graphics settings will be there next time."
        if not self.advanced and self.options.get("recompiled"):
            note = ("This is the program from your disc, translated for this computer each time it starts. Its picture is 4:3."
                    if self.ready() else "The program from your disc. Setup builds a player for it once.")
        if not self.advanced and self.needs_sdk():
            note = "Choose the SDL3 development folder in Build settings before first launch."
        self.text(x, (rule+y)//2, self.error or (self.notice if not self.advanced else "") or note, 14, "#ffb18e" if self.error else MUTED,
                  limit=right-x)
        if not self.advanced:
            row = rule - (41 if self.compact else 54)
            self.update_row(x, right, row)
            row -= 38 if self.compact else 44
            self.text(x, row+16, "Game", 17, WHITE, True)
            self.either(x+84, row, 290, 32, ("Native port", "Recompiled"), bool(self.options.get("recompiled")), self.program)
        secondary = "Reset paths" if self.advanced else "Build settings"
        width = min(183, (right-x-269)//2)
        self.target("settings", x, y, width, h, self.reset if self.advanced else self.toggle)
        self.text(x+width//2, y+h//2, secondary, 16, SOFT, True, "center")
        if not self.advanced:
            self.target("enhancements", x+width+12, y, width, h, self.show_enhancements,
                        selected=self.quality_once or any(k not in ("pack", "wide", "recompiled") for k in self.options))
            self.text(x+width+12+width//2, y+h//2, "Enhancements", 16, SOFT, True, "center")
        primary = "Done" if self.advanced else "Play 4K" if self.quality_once else "Play" if self.ready() else "Set up & play"
        self.target("start", right-245, y, 245, h, self.toggle if self.advanced else self.start, primary=True)
        self.text(right-133, y+h//2, primary, 19, DARK, True, "center")
        self.line(right-32, y+h//2-6, right-25, y+h//2, right-32, y+h//2+6, color=DARK, width=3)

    def offer(self, release):
        self.release = release
        self.advanced = False
        self.focus = "later"
        self.hover = self.error = ""
        self.draw()

    def update_screen(self, top, x, right, y):
        self.text(x+2, top+(125 if self.compact else 133), "G A M E   U P D A T E", 14, WHITE, True)
        self.line(x, y-24, right, y-24)
        self.line(x, y-24, x+68, y-24, color=GOLD, width=2)
        tag = self.release.tag
        self.text(x, y+14, f"OpenDemolition {tag} is available", 24, WHITE, True)
        self.text(x, y+55, f"GitHub release   /   Source ZIP   /   {self.release.size / 1048576:.1f} MB",
                  16, GOLD)
        for i, line in enumerate(("Download and build this release using your disc image?",
                                  "We keep the current player and copy your controls,",
                                  "settings and VMU saves. Quick states stay with the old",
                                  "player. Save in-game and close it before updating.")):
            self.text(x, y+104+i*27, line, 16, SOFT)
        base = self.height-78
        self.line(x, base-24, right, base-24)
        self.target("later", x, base, 196, 48, self.defer)
        self.text(x+98, base+24, "Play current" if self.on_open else "Back to setup",
                  16, WHITE, True, "center")
        self.target("install", right-245, base, 245, 48, self.start, primary=True)
        self.text(right-123, base+24, "Install & play", 18, DARK, True, "center")

    def defer(self):
        self.release = None
        if self.on_open:
            try:
                launch(self.folder, self.render_scale(), self.full, self.launch_options())
            except OSError as exc:
                self.error = f"Could not start the player. {exc}"
            else:
                self.root.destroy()
                return
        self.focus = None
        self.draw()

    def update_row(self, x, right, y):
        self.target("auto", x, y, 69, 32, self.toggle_updates, selected=self.auto)
        self.text(x+35, y+16, "ON" if self.auto else "OFF", 14, GOLD if self.auto else SOFT, True, "center")
        self.text(x+84, y+16, "Automatic update checks", 16, WHITE, True)
        self.target("check", right-142, y, 142, 32, self.check_now)
        self.text(right-71, y+16, "Check now", 15, SOFT, True, "center")

    def toggle_updates(self):
        try:
            updates.enable(self.home, not self.auto)
        except OSError:
            self.error = "Could not save the update preference. Check folder permissions."
        else:
            self.auto = not self.auto
            self.error = ""
            self.notice = ("Checks once a day at launch. You approve every download."
                           if self.auto else "Automatic checks are off. You can still use Check now.")
        self.draw()

    def check_now(self):
        self.on_open = False
        self.working("Checking GitHub for a stable release...", self.check)

    def check(self):
        try:
            result = updates.check(self.home, self.folder, force=True)
        except Exception as exc:
            self.events.put(("error", f"Could not check for updates. {exc}"))
        else:
            self.events.put(("checked", result))

    def hit(self, event):
        for name, (x, y, x2, y2, _) in self.targets.items():
            if x <= event.x <= x2 and y <= event.y <= y2:
                return name
        return ""

    def point(self, name):
        if name != self.hover:
            self.hover = name
            self.canvas.configure(cursor="hand2" if name else "")
            self.draw()

    def motion(self, event):
        self.point(self.hit(event))

    def click(self, event):
        name = self.hit(event)
        if name:
            self.focus = name
            self.draw()
            self.targets[name][-1]()

    def key(self, event):
        if self.busy:
            return "break"
        key = event.keysym
        names = list(self.targets)
        if key == "Escape":
            self.defer() if self.release else self.close()
        elif key in ("Return", "KP_Enter", "space"):
            name = self.focus if self.focus in names else ("later" if self.release else "start")
            self.targets[name][-1]()
        elif key in ("Left", "Right") and self.focus in ("smaller", "larger"):
            self.adjust(-1 if key == "Left" else 1)
        elif key in ("Left", "Right") and self.focus in ("4:3", "Widescreen"):
            self.shape(key == "Right")
        elif key in ("Left", "Right") and self.focus in ("Windowed", "Fullscreen"):
            self.mode(key == "Right")
        elif key in ("Left", "Right") and self.focus in ("Native port", "Recompiled"):
            self.program(key == "Right")
        elif key in ("Tab", "ISO_Left_Tab", "Up", "Down", "Left", "Right"):
            back = key in ("Up", "Left", "ISO_Left_Tab") or (key == "Tab" and event.state & 1)
            i = names.index(self.focus) if self.focus in names else (0 if back else -1)
            self.focus = names[(i + (-1 if back else 1)) % len(names)]
            self.draw()
        return "break"

    def close(self):
        if self.busy:
            self.root.bell()
        elif self.enhancing:
            self.show_enhancements()
        elif self.advanced:
            self.toggle()
        else:
            self.root.destroy()

    def toggle(self):
        self.advanced = not self.advanced
        self.error, self.focus, self.hover = "", None, ""
        self.draw()

    def ready(self):
        """Whether the chosen player is there already"""
        return self.installed and player_of(self.folder, self.options).is_file()

    def needs_sdk(self):
        return (os.name == "nt" and not self.ready() and not self.sdl
                and not shutil.which("pkg-config"))

    def reset(self):
        self.sdl, self.cc = sdk_hint(), None
        self.error = ""
        self.draw()

    def adjust(self, step):
        self.quality_once = False
        self.scale = (self.scale - 1 + step) % 8 + 1
        self.draw()

    def program(self, index):
        self.options.pop("recompiled", None)
        self.error, self.notice = "", ""
        if index:
            self.quality_once = False
            self.options["recompiled"] = True
        self.focus = "Recompiled" if index else "Native port"
        self.draw()

    def shape(self, index):
        self.error = "Only the native port has widescreen." if index and self.options.get("recompiled") else ""
        if self.error:
            self.draw()
            return
        self.options.pop("wide", None)
        if index:
            self.options["wide"] = True
        self.focus = "Widescreen" if index else "4:3"
        self.draw()

    def mode(self, index):
        self.full = bool(index)
        self.focus = "Fullscreen" if self.full else "Windowed"
        self.draw()

    def pick_image(self):
        from tkinter import filedialog
        path = filedialog.askopenfilename(parent=self.root, title="Choose Star Wars: Demolition (US V1.001)",
                                          filetypes=[("Dreamcast disc", "*.chd *.gdi *.CHD *.GDI"),
                                                     ("All files", "*")])
        if path:
            self.image, self.error, self.focus = Path(path), "", "start"
            self.draw()

    def pick_compiler(self):
        from tkinter import filedialog
        path = filedialog.askopenfilename(parent=self.root, title="Choose the GCC or Clang executable")
        if path:
            self.cc, self.error = path, ""
            self.draw()

    def pick_sdk(self):
        from tkinter import filedialog
        path = filedialog.askdirectory(parent=self.root, title="Choose the unpacked SDL3 development folder",
                                       mustexist=True)
        if path:
            self.sdl, self.error = Path(path), ""
            self.draw()

    def pick_folder(self):
        from tkinter import filedialog
        path = filedialog.askdirectory(parent=self.root, title="Choose a new or empty player folder")
        if path:
            self.folder, self.error = Path(path), ""
            self.installed = installer.is_installed(self.folder)
            self.player_note = player_note(self.folder, self.installed)
            if self.installed:
                self.image = Path((self.folder / "disc.txt").read_text(encoding="utf-8").rstrip("\r\n"))
            self.notice = ""
            self.draw()

    def start(self):
        if self.busy:
            return
        if not self.image:
            self.pick_image()
            return
        if not self.image.is_file():
            self.release = None
            self.error, self.focus = "Disc image not found. Choose its new location.", "image"
            self.draw()
            return
        if self.installed and not self.release:
            try:
                if self.ready():
                    check_player(player_of(self.folder, self.options), self.launch_options())
            except OSError as exc:
                self.error = str(exc)
                self.draw()
                return
        if self.needs_sdk():
            self.toggle()
            self.focus = "sdl"
            self.error = "Select the SDL3 folder, then choose Done."
            self.draw()
            return
        self.working("Preparing update..." if self.release else "Checking your disc image...", self.build)

    def working(self, status, job):
        self.busy, self.status, self.fraction = True, status, .03
        self.error, self.hover, self.notice = "", "", ""
        self.canvas.configure(cursor="watch")
        self.draw()
        threading.Thread(target=job).start()
        self.root.after(60, self.poll)

    def build(self):
        def progress(message):
            self.events.put(("progress", message))

        try:
            folder = self.folder
            if self.release:
                folder = updates.upgrade(self.home, folder, self.release, self.sdl, self.cc, progress,
                                         both=bool(self.options.get("recompiled")))
            else:
                installer.install(self.image, folder, self.sdl, self.cc, progress, both=bool(self.options.get("recompiled")))
                updates.activate(self.home, folder, self.scale, self.full, self.sdl, self.cc, self.options)
        # Every worker exit must release the busy state on the Tk thread.
        except Exception as exc:
            self.events.put(("error", str(exc)))
        else:
            self.events.put(("ready", folder))

    def poll(self):
        try:
            event, message = self.events.get_nowait()
        except Empty:
            self.root.after(100, self.poll)
            return
        if event == "progress":
            self.status = message
            self.fraction = min(1., self.fraction + .20)
            self.draw()
            self.root.after(80, self.poll)
            return
        self.busy = False
        self.canvas.configure(cursor="")
        if event == "checked":
            if message and self.installed:
                self.offer(message)
                return
            self.notice = (f"{message.tag} is available. Complete first-time setup to install updates."
                           if message else "No newer stable release is available.")
            self.draw()
            return
        upgrading = self.release is not None
        self.release = None
        if event == "ready":
            folder = message
            try:
                launch(folder, self.render_scale(), self.full, self.launch_options())
                if upgrading:
                    # Keep the old selection if the OS cannot open the new executable.
                    updates.activate(self.home, folder, self.scale, self.full, self.sdl, self.cc, self.options)
            except OSError as exc:
                message = f"Could not launch or select {folder}. {exc}"
            else:
                self.root.destroy()
                return
        from tkinter import messagebox
        self.error = "Check the message and try again."
        self.draw()
        messagebox.showerror("OpenDemolition setup", message, parent=self.root)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--setup", action="store_true", help="open settings even if the player is ready")
    parser.add_argument("--data-dir", type=Path, help="use a separate launcher profile outside Git")
    parser.add_argument("--check-updates", action="store_true", help="check for a stable release once")
    client = parser.add_mutually_exclusive_group()
    client.add_argument("--native", action="store_true", help="select the native player")
    client.add_argument("--recomp", action="store_true", help="select the recompiled player")
    parser.add_argument("--quality-4k", action="store_true", help="use the native 4K preset for one launch")
    args = parser.parse_args(argv)
    if args.quality_4k and args.recomp:
        parser.error("--quality-4k needs the native player")
    home = args.data_dir.resolve() if args.data_dir else data_dir()
    if args.data_dir and any(p.name.casefold() == ".git" or os.path.lexists(p / ".git") for p in (home, *home.parents)):
        parser.error("Keep the launcher profile outside Git checkouts.")
    folder, scale, full = settings(home)
    options = enhancements(home)
    if args.native or args.quality_4k:
        options.pop("recompiled", None)
    elif args.recomp:
        options["recompiled"] = True
    error, release = "", None
    if not args.setup and not args.check_updates and installer.is_installed(folder):
        try:
            release = updates.check(home, folder)
        except Exception:
            # A failed optional check must not prevent offline play.
            pass
        if not release:
            try:
                if args.quality_4k:
                    launch(folder, QUALITY_SCALE, full, {**options, **QUALITY})
                else:
                    launch(folder, scale, full, options)
                return
            except OSError as exc:
                error = f"Could not start the player. {exc}"
    try:
        import tkinter as tk
    except ImportError:
        raise SystemExit("OpenDemolition setup requires Python with Tk. On Ubuntu, install python3-tk.")
    root = tk.Tk()
    view = Setup(root, home)
    view.options, view.quality_once = options, args.quality_4k
    view.draw()
    if release:
        view.on_open = True
        view.offer(release)
    elif args.check_updates:
        root.after(80, view.check_now)
    elif error:
        view.error = error
        view.draw()
    root.mainloop()
