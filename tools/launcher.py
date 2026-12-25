#!/usr/bin/env python3
"""Optional desktop launcher. Uses only Python's standard library."""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

# Section, key, label and default. Add boolean game features here.
EXTRAS = [
    ("General", "Hires", "High resolution (640 × 480)", "0"),
    ("General", "Emulate3DFX", "3dfx rendering (requires assets)", "0"),
    ("General", "PhysicsPerFrame", "Physics every frame (Classic)", "0"),
    ("Sound", "Enabled", "Game audio", "1"),
    ("Sound", "SoundOptionsScreen", "In-game sound options", "0"),
    ("Cheats", "FreezeTimer", "Freeze race timer", "0"),
]
ACTIONS = [
    ("Steer", "Steering", "LeftX"),
    ("Accelerate", "Accelerate", "RightTrigger"),
    ("Brake", "Brake / reverse", "LeftTrigger"),
    ("Handbrake", "Handbrake", "South"),
    ("Horn", "Horn", "East"),
    ("ShiftDown", "Shift down", "West"),
]
STICKS = {"LeftX": "Left stick", "RightX": "Right stick"}
BUTTONS = {
    "RightTrigger": "RT / R2", "LeftTrigger": "LT / L2",
    "South": "A / Cross", "East": "B / Circle", "West": "X / Square",
    "North": "Y / Triangle", "LeftShoulder": "LB / L1", "RightShoulder": "RB / R1",
    "LeftStick": "Left stick click", "RightStick": "Right stick click",
    "Up": "D-pad up", "Down": "D-pad down", "Left": "D-pad left", "Right": "D-pad right",
    "Back": "Back / Select", "Start": "Start", "Guide": "Guide",
}
TUNING = [("SteeringSensitivity", "Steering sensitivity"),
          ("SelfCentringSpeed", "Self-centring speed")]


def config_path():
    if sys.platform == "win32":
        base = Path(os.environ["APPDATA"])
    elif sys.platform == "darwin":
        base = Path.home() / "Library/Application Support"
    else:
        base = Path(os.environ.get("XDG_DATA_HOME", Path.home() / ".local/share"))
    return base / "dethrace/dethrace.ini"


class Preferences:
    """Patch individual INI lines, keeping unknown sections and comments intact."""
    def __init__(self, path):
        self.path = path
        self.raw = path.read_bytes() if path.exists() else b""
        self.text = self.raw.decode("utf8", "surrogateescape")
        self.values = {}
        self.spans = {}
        section = ""
        for line in re.finditer(r"[^\r\n]+", self.text):
            header = re.match(r"\ufeff?\s*\[([^]]+)\]", line[0])
            if header:
                section = header[1]
                continue
            field = re.match(r"\s*(\w+)\s*[:=]\s*(.*?)(?:\s+;.*|\s*)$", line[0])
            if field:
                key = section, field[1]
                self.values[key] = field[2]
                self.spans[key] = tuple(line.start() + i for i in field.span(2))

    def save(self, changes):
        if not changes:
            return
        text = self.text
        newline = "\r\n" if "\r\n" in text else "\n"
        edits, additions = [], {}
        for key, value in changes.items():
            if key in self.spans:
                edits.append((*self.spans[key], value))
            else:
                additions.setdefault(key[0], []).append(f"{key[1]} = {value}")
        for start, end, value in sorted(edits, reverse=True):
            text = text[:start] + value + text[end:]
        # inih accepts repeated sections. Insert new keys inside existing ones
        # so other tools can also read a file with unique section names.
        for section, lines in additions.items():
            header = re.search(r"(?m)^\ufeff?[ \t]*\[" + re.escape(section) + r"\].*$", text)
            block = newline.join(lines) + newline
            if header:
                pos = header.end()
                if pos < len(text):
                    pos += 1
                else:
                    block = newline + block
                text = text[:pos] + block + text[pos:]
            else:
                if text and not text.endswith("\n"):
                    text += newline
                text += f"[{section}]" + newline + block
        if (self.path.read_bytes() if self.path.exists() else b"") != self.raw:
            raise ValueError("Settings changed on disk. Reopen the launcher before saving.")
        self.path.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.NamedTemporaryFile(dir=self.path.parent, delete=False) as tmp:
            name = Path(tmp.name)
        try:
            name.write_bytes(text.encode("utf8", "surrogateescape"))
            os.replace(name, self.path)
        finally:
            if name.exists():
                name.unlink()


BG, PANEL, INK, SOFT, ACCENT = "#100f0f", "#242120", "#fff4df", "#c5b9ab", "#ffca22"


def draw_banner(event):
    canvas = event.widget
    canvas.delete("all")
    width = event.width
    # Sunset behind the car, with horizontal scan lines and a broken skyline.
    for y in range(0, 100, 2):
        canvas.create_line(0, y, width, y, fill=f"#{46 + 2*y:02x}{10 + y:02x}09", width=2)
    x = width - 146
    canvas.create_oval(x-64, 10, x+64, 138, fill="#ffb629", outline="")
    for y in range(0, 100, 4):
        canvas.create_line(0, y, width, y, fill="#661908")
    for i in range(0, width, 16):
        h = (i * 13 // 16) % 31
        canvas.create_rectangle(i, 78-h, i+16, 100, fill="#290e0e", outline="")
        if h > 20:
            canvas.create_line(i+5, 80-h, i+5, 63-h, fill="#290e0e", width=3)
    canvas.create_polygon(0, 0, width-226, 0, width-293, 100, 0, 100, fill=BG)
    for y in range(12, 95, 9):
        canvas.create_line(width-245, y, width-205-y//2, y, fill="#a02a10", width=2)

    # Symmetric bodywork, windscreen, wheel guards and ram.
    for side in (-1, 1):
        def panel(color, *points):
            canvas.create_polygon([(x + side*u, v) for u, v in zip(points[::2], points[1::2])], fill=color)

        panel("#100b0b", -1,22, 38,22, 62,45, 93,42, 105,57, 98,95, -1,95)
        panel("#ef3214", 0,24, 37,24, 58,47, 91,44, 99,55, 70,76, 0,70)
        panel("#210f12", 0,28, 34,28, 49,46, 0,46)
        panel("#934037", 4,30, 32,30, 35,34, 4,39)
        panel("#8d1310", 0,50, 56,48, 41,65, 0,64)
        panel("#ff7540", 41,65, 56,48, 90,46, 63,51)
        panel("#160c0c", 47,62, 67,51, 97,53, 89,70, 50,73)
        panel("#ffae18", 53,62, 68,55, 92,56, 85,64, 56,68)
        panel("#fffaca", 58,62, 70,56, 89,56, 84,61, 58,66)
        panel("#150d0c", 0,62, 42,66, 34,89, 0,92)
        for y in range(67, 87, 5):
            panel("#634f43", 0,y, 34,y+2, 33,y+4, 0,y+2)
        panel("#96877a", 39,76, 88,71, 107,27, 98,80, 31,91)
        panel("#382f2e", 39,80, 91,76, 107,27, 98,80, 31,91)
        panel("#fff4d8", 39,76, 88,71, 107,27, 89,73)
    canvas.create_polygon(x-9,44, x,3, x+9,44, x+4,84, x-4,84, fill="#eee0bf")
    canvas.create_polygon(x,3, x+9,44, x+4,84, x,84, fill="#6a5850")
    for dy, color in ((4, "#a51a08"), (0, ACCENT)):
        canvas.create_text(23, 39+dy, text="DETHRACE", anchor="w", fill=color,
                           font=("Helvetica", -48, "bold italic"))
    canvas.create_text(30, 81, text="C A R M A G E D D O N    /    L A U N C H E R",
                       anchor="w", fill=INK, font=("Helvetica", -11, "bold"))
    canvas.create_rectangle(0, 94, width, 102, fill="#171414", outline="")
    for i in range(-10, width, 20):
        canvas.create_polygon(i,102, i+7,94, i+17,94, i+10,102, fill=ACCENT)


def configure_theme(root):
    style = ttk.Style(root)
    style.theme_use("clam")
    steel, edge, red = "#373332", "#5a514b", "#ba2513"
    bold = ("Helvetica", 10, "bold")
    style.configure(".", background=PANEL, foreground=INK, font=("Helvetica", 11),
                    bordercolor=BG, lightcolor=edge, darkcolor=BG, focuscolor=ACCENT)
    style.map(".", foreground=[("disabled", "#938981")])
    style.configure("TNotebook", background=BG, borderwidth=0)
    style.configure("TNotebook.Tab", padding=(9, 10), background=steel, font=bold)
    style.map("TNotebook.Tab", padding=[("selected", (9, 10))],
              background=[("selected", red), ("active", edge)],
              foreground=[("selected", "#ffffff"), ("active", ACCENT)])
    style.configure("TButton", padding=(15, 9), background=steel, font=bold)
    style.map("TButton", background=[("pressed", BG), ("active", edge)])
    style.configure("Play.TButton", background=ACCENT, foreground=BG, focuscolor=red,
                    font=("Helvetica", 12, "bold italic"))
    style.map("Play.TButton", background=[("pressed", "#ff8210"), ("active", "#ffe367")])
    for kind in ("TCheckbutton", "TRadiobutton"):
        style.configure(kind, indicatorbackground=BG, indicatorforeground=BG,
                        indicatormargin=(0, 2, 8, 2), bordercolor=edge)
        style.map(kind, background=[("active", PANEL)],
                  foreground=[("disabled", "#938981"), ("active", ACCENT)],
                  indicatorbackground=[("disabled", steel), ("selected", ACCENT), ("active", edge)])
    for kind in ("TCombobox", "TSpinbox"):
        style.configure(kind, background=steel, arrowcolor=ACCENT, fieldbackground=BG,
                        insertcolor=INK, selectbackground=red, selectforeground=INK, padding=4)
        style.map(kind, fieldbackground=[("disabled", PANEL), ("readonly", BG)],
                  foreground=[("disabled", SOFT), ("readonly", INK)],
                  arrowcolor=[("disabled", SOFT)], background=[("active", edge)])
    for option, color in (("background", BG), ("foreground", INK),
                          ("selectBackground", red), ("selectForeground", INK)):
        root.option_add("*TCombobox*Listbox." + option, color)


class Launcher:
    def __init__(self, root, prefs, executable):
        self.root, self.prefs, self.executable = root, prefs, executable
        self.fields, self.initial = {}, {}
        root.title("Dethrace Launcher")
        root.configure(bg=BG)
        root.resizable(False, False)
        configure_theme(root)
        banner = tk.Canvas(root, bg=BG, height=102, width=648, highlightthickness=0)
        banner.pack(fill="x", pady=(0, 16))
        banner.bind("<Configure>", draw_banner)
        tabs = ttk.Notebook(root)
        tabs.pack(fill="both", padx=24)
        handling, controller, vibration, camera_tab, display, hud, extras = [
            ttk.Frame(tabs, padding=24) for _ in range(7)
        ]
        for tab, title in zip((handling, controller, vibration, camera_tab, display, hud, extras),
                              ("Handling", "Controller", "Vibration", "Camera", "Display", "HUD", "Extras")):
            tabs.add(tab, text=title.upper())
            tab.columnconfigure(0, weight=1)

        self.modern = self.field("General", "ModernHandling", "0")
        for i, (name, detail) in enumerate([
            ("Classic", "Original steering and keyboard controls."),
            ("Modern", "Faster steering, fixed 50 Hz physics and gamepad input."),
        ]):
            ttk.Radiobutton(handling, text=name.upper(), value=str(i), variable=self.modern).grid(
                row=i*2, column=0, sticky="w")
            ttk.Label(handling, text=detail, foreground=SOFT).grid(
                row=i*2+1, column=0, columnspan=2, sticky="w", padx=23, pady=(4, 17))
        ttk.Label(handling, text="MODERN  /  SINGLE PLAYER", foreground=ACCENT, font=("Helvetica", 10, "bold")).grid(
            row=4, column=0, sticky="w", pady=10)
        self.tuners = []
        for i, (key, label) in enumerate(TUNING, 5):
            ttk.Label(handling, text=label).grid(row=i, column=0, sticky="w")
            box = ttk.Spinbox(handling, textvariable=self.field("General", key, "1.0"),
                              from_=0 if i == 6 else 0.05, to=10, increment=0.05, width=9)
            box.grid(row=i, column=1, sticky="e", pady=5)
            self.tuners.append(box)
        ttk.Label(handling, text="1.0 is standard. Set centring to 0 to turn it off.", foreground=SOFT).grid(
            row=7, column=0, columnspan=2, sticky="w", pady=10)

        ttk.Checkbutton(controller, text="Modern handling (required for analog driving)",
                        variable=self.modern).grid(row=0, column=0, columnspan=2, sticky="w", pady=(0, 12))
        self.choices = {}
        for i, (key, label, default) in enumerate(ACTIONS, 1):
            options = {**(STICKS if key == "Steer" else BUTTONS), "None": "Unbound"}
            var = self.field("Controller", key, default, options)
            self.choices[key] = var, options
            ttk.Label(controller, text=label).grid(row=i, column=0, sticky="w")
            ttk.Combobox(controller, state="readonly", values=list(options.values()),
                         textvariable=var, width=21).grid(row=i, column=1, pady=4)
        ttk.Button(controller, text="Reset mapping", command=self.reset_mapping).grid(
            row=7, column=1, sticky="e", pady=(12, 0))
        ttk.Checkbutton(controller, text="Controller menu navigation",
                        variable=self.field("Controller", "MenuNavigation", "1")).grid(
            row=7, column=0, sticky="w", pady=(12, 0))
        self.vibration_settings = (("ImpactVibration", "Impacts (%)", "0", 0, 100),
                                   ("TerrainVibration", "Rough terrain (%)", "0", 0, 100),
                                   ("TractionVibration", "Traction loss (%)", "0", 0, 100))
        for i, (key, label, default, minimum, maximum) in enumerate(self.vibration_settings):
            ttk.Label(vibration, text=label).grid(row=i, column=0, sticky="w")
            ttk.Spinbox(vibration, textvariable=self.field("Controller", key, default),
                        from_=minimum, to=maximum, increment=5, width=9).grid(row=i, column=1, sticky="e", pady=6)
        ttk.Label(vibration, foreground=SOFT, wraplength=430,
                  text="Vibration follows controller input in single-player races. Set an effect to 0 to turn it off.").grid(
            row=3, column=0, columnspan=2, sticky="w", pady=12)
        self.camera = self.field("General", "ChaseCamera", "Classic")
        self.look = self.field("Camera", "LookAhead", "Normal")
        for i, (name, var, choices) in enumerate([
            ("Chase camera", self.camera, ("Classic", "Modern", "Cinematic")),
            ("Corner look-ahead", self.look, ("Off", "Low", "Normal", "High")),
        ]):
            ttk.Label(camera_tab, text=name).grid(row=i, column=0, sticky="w")
            box = ttk.Combobox(camera_tab, state="readonly", values=choices,
                               textvariable=var, width=15)
            box.grid(row=i, column=1, sticky="e", pady=6)
        self.look_box = box
        self.camera_options = {}
        for i, (name, label, default) in enumerate([
            ("Stabilize", "Reduce vertical shake", "1"),
            ("FixedFOV", "Keep field of view fixed", "0"),
            ("Orbit", "Right-stick orbit with automatic centring", "1"),
        ], 2):
            option = ttk.Checkbutton(camera_tab, text=label, variable=self.field("Camera", name, default))
            option.grid(row=i, column=0, columnspan=2, sticky="w", pady=9)
            self.camera_options[name] = option
        self.camera_note = ttk.Label(camera_tab, foreground=SOFT, wraplength=430)
        self.camera_note.grid(row=5, column=0, columnspan=2, sticky="w", pady=12)
        self.camera.trace_add("write", self.refresh)
        self.choices["Steer"][0].trace_add("write", self.refresh)
        self.display_choices = {
            ("General", "Windowed"): {"0": "Borderless fullscreen", "1": "Windowed"},
            ("Display", "VehicleShadows"): {"Classic": "Classic", "Dynamic": "Dynamic", "High": "Dynamic (high)"},
            ("General", "FPSLimit"): {"0": "Unlimited", **{str(n): f"{n} fps" for n in (30, 60, 75, 90, 120, 144, 165, 240)}},
        }
        for i, (label, section, key, default, values) in enumerate([
            ("Window mode", "General", "Windowed", "0", None),
            ("Monitor", "Display", "Monitor", "1", tuple(map(str, range(1, 9)))),
            ("Race resolution", "Display", "Resolution", "Classic",
             ("Classic", "Desktop", "1024x768", "1280x720", "1920x1080", "2560x1080",
              "2560x1440", "3440x1440", "3840x2160")),
            ("Frame limit", "General", "FPSLimit", "60", None),
            ("Vehicle shadows", "Display", "VehicleShadows", "Classic", None),
        ]):
            options = self.display_choices.get((section, key))
            if options:
                raw = self.prefs.values.get((section, key), default)
                if key == "FPSLimit" and raw.isdecimal():
                    options.setdefault(raw, f"{raw} fps")
                values = list(options.values())
            ttk.Label(display, text=label).grid(row=i, column=0, sticky="w")
            ttk.Combobox(display, state="readonly", textvariable=self.field(section, key, default, options),
                         values=values, width=21).grid(row=i, column=1, sticky="e", pady=6)
        ttk.Checkbutton(display, text="Vertical sync", variable=self.field("Display", "VSync", "1")).grid(
            row=5, column=0, sticky="w", pady=6)
        ttk.Label(display, foreground=SOFT, wraplength=430,
                  text="Race resolution applies to the external software view. Dynamic shadows require "
                       "software rendering. Choose which cars cast shadows in the game options.").grid(
            row=6, column=0, columnspan=2, sticky="w", pady=6)
        self.hud_settings = (("Scale", "HUD scale (%)", "100", 75, 150),
                             ("SafeArea", "Safe-area margin (%)", "3", 0, 15))
        saved_style = self.prefs.values.get(("HUD", "Style"), "Classic")
        hud_styles = {"Classic": "Classic", "Modern": "Modern"}
        hud_styles[saved_style] = "Modern" if saved_style.casefold() == "modern" else "Classic"
        self.hud_style = self.field("HUD", "Style", "Classic", hud_styles)
        ttk.Label(hud, text="HUD style").grid(row=0, column=0, sticky="w")
        ttk.Combobox(hud, state="readonly", values=("Classic", "Modern"), textvariable=self.hud_style,
                     width=15).grid(row=0, column=1, sticky="e", pady=6)
        self.hud_tuners = []
        for i, (key, label, default, minimum, maximum) in enumerate(self.hud_settings, 1):
            ttk.Label(hud, text=label).grid(row=i, column=0, sticky="w")
            box = ttk.Spinbox(hud, textvariable=self.field("HUD", key, default),
                              from_=minimum, to=maximum, width=9)
            box.grid(row=i, column=1, sticky="e", pady=6)
            self.hud_tuners.append(box)
        ttk.Label(hud, foreground=SOFT, wraplength=430,
                  text="The modern HUD uses these settings for the timer, instruments, race messages, "
                       "and map in single-player software races.").grid(
            row=3, column=0, columnspan=2, sticky="w", pady=12)
        self.hud_style.trace_add("write", self.refresh)
        for i, (section, key, label, default) in enumerate(EXTRAS):
            ttk.Checkbutton(extras, text=label, variable=self.field(section, key, default)).grid(
                row=i, column=0, sticky="w", pady=7)
        self.modern.trace_add("write", self.refresh)
        self.refresh()
        bar = tk.Frame(root, bg=BG)
        bar.pack(fill="x", padx=24, pady=20)
        self.status = tk.Label(bar, bg=BG, fg=SOFT)
        self.status.pack(side="left")
        ttk.Button(bar, text="PLAY GAME", style="Play.TButton", command=self.play).pack(side="right")
        ttk.Button(bar, text="SAVE", command=self.save).pack(side="right", padx=10)

    def field(self, section, key, default, options=None):
        pair = section, key
        value = self.prefs.values.get(pair, default)
        if options:
            value = options.get(value, options[default])
        var = tk.StringVar(self.root, value)
        self.fields[pair] = var
        self.initial[pair] = value
        var.trace_add("write", lambda *_: self.status.configure(text=""))
        return var

    def refresh(self, *_):
        classic = self.camera.get() == "Classic"
        conflict = self.choices["Steer"][0].get() == STICKS["RightX"]
        self.look_box.configure(state="disabled" if classic else "readonly")
        for name, option in self.camera_options.items():
            disabled = classic or (name == "Orbit" and conflict)
            option.configure(state="disabled" if disabled else "normal")
        if classic:
            note = "Choose Modern or Cinematic to adjust the chase camera."
        elif conflict:
            note = "Orbit is unavailable while the right stick is assigned to steering."
        else:
            note = "Move the right stick sideways to orbit. Release it to return behind the car."
        self.camera_note.configure(text=note)
        for box in self.tuners:
            box.configure(state="normal" if self.modern.get() == "1" else "disabled")
        for box in self.hud_tuners:
            box.configure(state="normal" if self.hud_style.get() == "Modern" else "disabled")

    def reset_mapping(self):
        for key, _, default in ACTIONS:
            var, options = self.choices[key]
            var.set(options[default])

    def save(self):
        try:
            changes = {}
            for pair, var in self.fields.items():
                value = var.get()
                if value == self.initial[pair]:
                    continue
                section, key = pair
                if section == "Controller" and key in self.choices:
                    value = next(k for k, v in self.choices[key][1].items() if v == value)
                elif pair in self.display_choices:
                    value = next(k for k, v in self.display_choices[pair].items() if v == value)
                changes[pair] = value
            if any(section == "Controller" and key in self.choices for section, key in changes):
                assigned = {}
                for key, label, _ in ACTIONS:
                    button = self.choices[key][0].get()
                    if button == "Unbound":
                        continue
                    if button in assigned:
                        raise ValueError(f"{assigned[button]} and {label} both use {button}. "
                                         "Choose a different input or Unbound.")
                    assigned[button] = label
            for key, label in TUNING:
                pair = "General", key
                if pair in changes:
                    minimum = 0 if key == "SelfCentringSpeed" else 0.05
                    try:
                        number = float(changes[pair])
                        if not minimum <= number <= 10:
                            raise ValueError
                    except ValueError:
                        raise ValueError(f"{label} must be between {minimum} and 10.") from None
                    changes[pair] = str(number)
            for section, settings in (("HUD", self.hud_settings), ("Controller", self.vibration_settings)):
                for key, label, _, minimum, maximum in settings:
                    pair = section, key
                    if pair in changes:
                        try:
                            number = int(changes[pair])
                            if not minimum <= number <= maximum:
                                raise ValueError
                        except ValueError:
                            raise ValueError(f"{label} must be a whole number from {minimum} to {maximum}.") from None
                        changes[pair] = str(number)
            self.prefs.save(changes)
            self.prefs = Preferences(self.prefs.path)
            self.initial = {pair: var.get() for pair, var in self.fields.items()}
            self.status.configure(text="Settings saved")
            return True
        except (ValueError, OSError) as exc:
            messagebox.showerror("Could not save settings", str(exc))
            return False

    def play(self):
        if not self.executable.is_file():
            selected = filedialog.askopenfilename(title="Select the Dethrace executable")
            if not selected:
                return
            self.executable = Path(selected)
        if self.save():
            try:
                subprocess.Popen([str(self.executable)], cwd=self.executable.parent)
                self.root.destroy()
            except OSError as exc:
                messagebox.showerror("Could not start Dethrace", str(exc))


if __name__ == "__main__":
    root = tk.Tk()
    folder = Path(__file__).resolve().parent
    binary = folder / ("dethrace.exe" if sys.platform == "win32" else "dethrace")
    if sys.platform == "darwin" and not binary.exists():
        binary = folder / "Deth Race.app/Contents/MacOS/Deth Race"
    try:
        Launcher(root, Preferences(config_path()), binary)
        root.mainloop()
    except OSError as exc:
        messagebox.showerror("Could not open preferences", str(exc))
