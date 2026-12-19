"""Disc-backed first launch for OpenDemolition. Python 3.10+ with Tk 8.6.

SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
"""

import argparse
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
    if not isinstance(folder, str) or not Path(folder).is_absolute():
        folder = home / "player"
    scale = prefs.get("scale")
    return Path(folder), scale if type(scale) is int and 1 <= scale <= 4 else 2, prefs.get("fullscreen") is True


def launch(folder, scale, fullscreen):
    args = [installer.player_path(folder), "--scale", str(scale)]
    if fullscreen:
        args.append("--fullscreen")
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
        self.image = self.cc = None
        prefs = updates.preferences(home)
        saved = prefs.get("sdl")
        self.sdl = Path(saved) if isinstance(saved, str) and Path(saved).is_dir() else sdk_hint()
        if isinstance(prefs.get("cc"), str) and Path(prefs["cc"]).is_file():
            self.cc = prefs["cc"]
        self.auto, self.notice = updates.enabled(home), ""
        self.release, self.on_open = None, False
        self.installed = installer.is_installed(self.folder)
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
        self.height = min(658, max(490, root.winfo_screenheight() - 90))
        self.pad = 40 if self.width >= 780 else 24
        self.right = self.width - self.pad
        self.compact = self.height < 575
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
        gap = 28
        w = (right - x - gap) // 2
        h = 40 if self.compact else 46
        self.text(x, y, "Render scale", 17, WHITE, True)
        self.text(right-w, y, "Display mode", 17, WHITE, True)
        y += 15 if self.compact else 19
        mid = y + h // 2
        self.panel(x, y, w, h, FIELD, EDGE)
        for name, dx, step in [("smaller", x, -1), ("larger", x+w-h, 1)]:
            self.target(name, dx, y, h, h, lambda d=step: self.adjust(d))
            a = dx + h//2
            self.line(a-3*step, mid-6, a+3*step, mid, a-3*step, mid+6, color=WHITE, width=2)
        n = self.scale
        self.text(x+w//2, mid, f"{n}\u00d7    {640*n} \u00d7 {480*n}", 16, WHITE, True, "center")
        half = (w - 6)//2
        for i, name in enumerate(("Windowed", "Fullscreen")):
            dx = right - w + i*(half+6)
            selected = self.full == bool(i)
            self.target(name, dx, y, half, h, lambda k=i: self.mode(k), selected=selected)
            if selected:
                self.line(dx+14, mid, dx+18, mid+4, dx+25, mid-5, color=GOLD, width=2)
            self.text(dx+half//2+(6 if selected else 0), mid, name, 15, WHITE if selected else SOFT,
                      selected, "center")

    def draw(self):
        c, x, right, bottom = self.canvas, self.pad, self.right, self.height
        c.delete("all")
        self.targets.clear()
        top = 0 if not self.compact else -16
        c.create_image(x-40, top, image=self.banner, anchor="nw")
        if self.release and not self.busy:
            self.update_screen(top, x, right, 154 if self.compact else 183)
            return
        self.text(x+2, top+(125 if self.compact else 133), "B U I L D   S E T T I N G S" if self.advanced else
                  "P L A Y E R   S E T U P" if self.installed else "O N E - T I M E   S E T U P",
                  14, "#e2e3ff", True)
        first = 154 if self.compact else 183
        spacing = (bottom - first - (144 if self.compact else 180)) // 3
        self.line(x, first-24, right, first-24)
        self.line(x, first-24, x+68, first-24, width=2, color=GOLD)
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
            path = str(self.folder)
            if self.folder == self.home / "player":
                if os.name == "nt" and os.environ.get("LOCALAPPDATA"):
                    path = str(Path("%LOCALAPPDATA%") / TITLE / "player")
                elif self.folder.is_relative_to(Path.home()):
                    path = "~/" + self.folder.relative_to(Path.home()).as_posix()
            self.picker("folder", first+spacing, "Player folder", "Game, controls and saves",
                        path, "", self.pick_folder)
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
        note = ("These tools are only needed to build a new player." if self.advanced else
                "Your player is ready. Keep the disc image in place." if self.installed else
                "Setup builds the game once on this computer. Keep your disc image in place.")
        if not self.advanced and self.needs_sdk():
            note = "Choose the SDL3 development folder in Build settings before first launch."
        self.text(x, (rule+y)//2, self.error or (self.notice if not self.advanced else "") or note, 14, "#ffb18e" if self.error else MUTED,
                  limit=right-x)
        if not self.advanced:
            self.update_row(x, right, rule)
        secondary = "Reset paths" if self.advanced else "Build settings"
        self.target("settings", x, y, 183, h, self.reset if self.advanced else self.toggle)
        self.text(x+92, y+h//2, secondary, 16, SOFT, True, "center")
        primary = "Done" if self.advanced else "Play" if self.installed else "Set up & play"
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
                launch(self.folder, self.scale, self.full)
            except OSError as exc:
                self.error = f"Could not start the player. {exc}"
            else:
                self.root.destroy()
                return
        self.focus = None
        self.draw()

    def update_row(self, x, right, rule):
        y = rule - (41 if self.compact else 54)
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
        elif key in ("Left", "Right") and self.focus in ("Windowed", "Fullscreen"):
            self.mode(key == "Right")
        elif key in ("Tab", "ISO_Left_Tab", "Up", "Down", "Left", "Right"):
            back = key in ("Up", "Left", "ISO_Left_Tab") or (key == "Tab" and event.state & 1)
            i = names.index(self.focus) if self.focus in names else (0 if back else -1)
            self.focus = names[(i + (-1 if back else 1)) % len(names)]
            self.draw()
        return "break"

    def close(self):
        if self.busy:
            self.root.bell()
        elif self.advanced:
            self.toggle()
        else:
            self.root.destroy()

    def toggle(self):
        self.advanced = not self.advanced
        self.error, self.focus, self.hover = "", None, ""
        self.draw()

    def needs_sdk(self):
        return (os.name == "nt" and not self.installed and not self.sdl
                and not shutil.which("pkg-config"))

    def reset(self):
        self.sdl, self.cc = sdk_hint(), None
        self.error = ""
        self.draw()

    def adjust(self, step):
        self.scale = (self.scale - 1 + step) % 4 + 1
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
                folder = updates.upgrade(self.home, folder, self.release, self.sdl, self.cc, progress)
            else:
                installer.install(self.image, folder, self.sdl, self.cc, progress)
                updates.activate(self.home, folder, self.scale, self.full, self.sdl, self.cc)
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
                launch(folder, self.scale, self.full)
                if upgrading:
                    # Keep the old selection if the OS cannot open the new executable.
                    updates.activate(self.home, folder, self.scale, self.full, self.sdl, self.cc)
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
    parser.add_argument("--check-updates", action="store_true", help="check for a stable release once")
    args = parser.parse_args(argv)
    home = data_dir()
    folder, scale, full = settings(home)
    error, release = "", None
    if not args.setup and not args.check_updates and installer.is_installed(folder):
        try:
            release = updates.check(home, folder)
        except Exception:
            # A failed optional check must not prevent offline play.
            pass
        if not release:
            try:
                launch(folder, scale, full)
                return
            except OSError as exc:
                error = f"Could not start the player. {exc}"
    try:
        import tkinter as tk
    except ImportError:
        raise SystemExit("OpenDemolition setup requires Python with Tk. On Ubuntu, install python3-tk.")
    root = tk.Tk()
    view = Setup(root, home)
    if release:
        view.on_open = True
        view.offer(release)
    elif args.check_updates:
        root.after(80, view.check_now)
    elif error:
        view.error = error
        view.draw()
    root.mainloop()
