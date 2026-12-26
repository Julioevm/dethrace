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
    ("Recovery", "Reset car (recovery)", "Back"),
    ("Repair", "Repair", "North"),
    ("Map", "Map", "Up"),
    ("Mirror", "Rear-view mirror", "Down"),
    ("Cockpit", "Cockpit view", "Right"),
    ("LookBack", "Look back (hold)", "RightStick"),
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
TRACKS = {
    "derby": ("Derby Bowl", "Ram rivals in a circular arena. Protect your sides and be the last car running."),
    "eight": ("Figure Eight", "Race both loops and watch for crossing traffic at the central intersection."),
    "oval": ("Test Oval", "Compare jumps, bumps and braking on a timed oval with two long straights."),
}
TUNING = [("SteeringSensitivity", "Steering sensitivity"),
          ("SelfCentringSpeed", "Self-centring speed")]

EDITIONS = {"Carmageddon": "GameDirectory", "Splat Pack": "SplatPackDirectory"}

# Values shown in the settings tabs, in Classic and Modern order.
PRESETS = {
    ("General", "ModernHandling"): ("0", "1"),
    ("General", "SuspensionDamping"): ("0", "1"),
    ("General", "CollisionResponse"): ("0", "1"),
    ("General", "ChaseCamera"): ("Classic", "Modern"),
    ("Display", "Resolution"): ("Classic", "Desktop"),
    ("Display", "InsetResolution"): ("Classic", "Match race"),
    ("Display", "VehicleShadows"): ("Classic", "Dynamic"),
    ("Display", "Lighting"): ("Classic", "Classic"),
    ("Display", "DrawDistance"): ("Classic", "4x"),
    ("Display", "TextureFiltering"): ("Classic", "Mipmapped"),
    ("HUD", "Style"): ("Classic", "Modern"),
    ("Controller", "ImpactVibration"): ("0", "75"),
    ("Controller", "TerrainVibration"): ("0", "30"),
    ("Controller", "TractionVibration"): ("0", "45"),
}


def config_path():
    if sys.platform == "win32":
        base = Path(os.environ["APPDATA"])
    elif sys.platform == "darwin":
        base = Path.home() / "Library/Application Support"
    else:
        base = Path(os.environ.get("XDG_DATA_HOME", Path.home() / ".local/share"))
    return base / "dethrace/dethrace.ini"


def game_directory(folder, edition="Carmageddon"):
    try:
        folder = Path(folder).expanduser().resolve()
        if folder.name.lower() == "data":
            folder = folder.parent
        data = folder / "DATA"
        if (data / "GENERAL.TXT").is_file() and (
                (data / "RACES/CASTLE.TXT").is_file() == (edition == "Splat Pack")):
            return folder
    except (OSError, ValueError, RuntimeError):
        pass
    return None


def detect_game(prefs, executable, edition="Carmageddon"):
    values = prefs.values
    default = values.get(("General", "DefaultGame"))
    candidates = [values.get(("Launcher", EDITIONS[edition])),
                  values.get(("Games", default)), os.getenv("DETHRACE_ROOT_DIR"),
                  executable.parent, Path.cwd(), prefs.path.parent]
    candidates.extend(value for (section, _), value in values.items() if section == "Games")
    candidates.extend(values.get(("Launcher", key)) for key in EDITIONS.values())
    for candidate in filter(None, candidates):
        folder = game_directory(candidate, edition)
        if folder:
            return folder
    if sys.platform == "win32":
        import winreg
        drive = Path(os.getenv("SystemDrive", "C:") + "/")
        bases = [drive, drive / "GOG Games", drive / "Program Files (x86)/GOG Galaxy/Games",
                 drive / "Program Files (x86)/Steam/steamapps/common"]
        for hive in (winreg.HKEY_CURRENT_USER, winreg.HKEY_LOCAL_MACHINE):
            for view in (winreg.KEY_WOW64_32KEY, winreg.KEY_WOW64_64KEY):
                try:
                    with winreg.OpenKey(hive, r"Software\Valve\Steam", 0, winreg.KEY_READ | view) as key:
                        bases.append(Path(winreg.QueryValueEx(key, "SteamPath")[0]) / "steamapps/common")
                except OSError:
                    pass
    else:
        bases = [Path.home() / path for path in (".steam/steam/steamapps/common", ".local/share/Steam/steamapps/common",
                                                "Library/Application Support/Steam/steamapps/common", "GOG Games")]
    for base in bases:
        for name in ("Carmageddon", "Carmageddon Max Pack", "Carmageddon Splat Pack", "Splat Pack"):
            candidates.append(base / name)
    names = ("CARMA",) if edition == "Carmageddon" else ("SPLAT", "SPLATPACK", "Splat Pack")
    for candidate in filter(None, candidates):
        root = Path(candidate)
        for parent in (root, root.parent):
            for name in names:
                folder = game_directory(parent / name, edition)
                if folder:
                    return folder
        folder = game_directory(root, edition)
        if folder:
            return folder
    return None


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
        home, handling, test_drive, controller, vibration, camera_tab, display, hud, extras = [
            ttk.Frame(tabs, padding=24) for _ in range(9)
        ]
        for tab, title in zip((home, handling, test_drive, controller, vibration, camera_tab, display, hud, extras),
                              ("Play", "Handling", "Test Drive", "Controller", "Vibration", "Camera", "Display", "HUD", "Extras")):
            tabs.add(tab, text=title.upper())
            tab.columnconfigure(0, weight=1)

        self.build_home(home)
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

        ttk.Label(handling, text="PHYSICS  /  SINGLE PLAYER", foreground=ACCENT).grid(
            row=8, column=0, sticky="w", pady=6)
        for i, (key, label) in enumerate([
            ("SuspensionDamping", "Softer compression and firmer rebound"),
            ("CollisionResponse", "Extra rebound on hard impacts"),
        ], 9):
            ttk.Checkbutton(handling, text=label, variable=self.field("General", key, "0")).grid(
                row=i, column=0, columnspan=2, sticky="w", pady=3)
        ttk.Label(handling, text="Either option uses 50 Hz physics with both steering modes.", foreground=SOFT).grid(
            row=11, column=0, columnspan=2, sticky="w", pady=6)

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
            row=len(ACTIONS) + 1, column=1, sticky="e", pady=(12, 0))
        ttk.Checkbutton(controller, text="Controller menu navigation",
                        variable=self.field("Controller", "MenuNavigation", "1")).grid(
            row=len(ACTIONS) + 1, column=0, sticky="w", pady=(12, 0))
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
            ("Display", "InsetResolution"): {"Classic": "Classic", "MatchRace": "Match race"},
            ("Display", "VehicleShadows"): {"Classic": "Classic", "Dynamic": "Dynamic", "High": "Dynamic (high)"},
            ("Display", "Lighting"): {"Classic": "Classic", "Dynamic": "Dynamic", "High": "Dynamic (high)"},
            ("Display", "TextureFiltering"): {value: value for value in ("Classic", "Mipmapped", "Bilinear")},
            ("Display", "DrawDistance"): {value: value for value in ("Classic", "2x", "4x", "8x")},
            ("General", "FPSLimit"): {"0": "Unlimited", **{str(n): f"{n} fps" for n in (30, 60, 75, 90, 120, 144, 165, 240)}},
        }
        for i, (label, section, key, default, values) in enumerate([
            ("Window mode", "General", "Windowed", "0", None),
            ("Monitor", "Display", "Monitor", "1", tuple(map(str, range(1, 9)))),
            ("Race resolution", "Display", "Resolution", "Classic",
             ("Classic", "Desktop", "1024x768", "1280x720", "1920x1080", "2560x1080",
              "2560x1440", "3440x1440", "3840x2160")),
            ("Mirror & map window", "Display", "InsetResolution", "Classic", None),
            ("Frame limit", "General", "FPSLimit", "60", None),
            ("Draw distance", "Display", "DrawDistance", "Classic", None),
            ("Texture filtering", "Display", "TextureFiltering", "Classic", None),
            ("Vehicle shadows", "Display", "VehicleShadows", "Classic", None),
            ("Lighting", "Display", "Lighting", "Classic", None),
        ]):
            options = self.display_choices.get((section, key))
            if options:
                raw = self.prefs.values.get((section, key), default)
                if key == "FPSLimit" and raw.isdecimal():
                    options.setdefault(raw, f"{raw} fps")
                values = list(options.values())
            ttk.Label(display, text=label).grid(row=i, column=0, sticky="w")
            ttk.Combobox(display, state="readonly", textvariable=self.field(section, key, default, options),
                         values=values, width=21).grid(row=i, column=1, sticky="e", pady=3)
        ttk.Checkbutton(display, text="Vertical sync", variable=self.field("Display", "VSync", "1")).grid(
            row=9, column=0, sticky="w", pady=6)
        ttk.Label(display, foreground=SOFT, wraplength=430,
                  text="Mipmapped reduces distant shimmer. Bilinear also smooths nearby track "
                       "textures. Both options require software rendering.").grid(
            row=10, column=0, columnspan=2, sticky="w", pady=6)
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
        for pair in PRESETS:
            self.fields[pair].trace_add("write", self.update_preset)
        self.update_preset()
        bar = tk.Frame(root, bg=BG)
        bar.pack(fill="x", padx=24, pady=20)
        self.status = tk.Label(bar, bg=BG, fg=SOFT)
        self.status.pack(side="left")
        self.games = {}
        self.game_button = ttk.Button(bar, command=self.select_game, width=24)
        self.game_button.pack(side="left", padx=8)
        self.change_edition()
        self.build_test_drive(test_drive)
        launch = ttk.Button(bar, style="Play.TButton",
                            command=lambda: self.play(circuit=tabs.select() == str(test_drive)))
        save = ttk.Button(bar, text="SAVE", command=self.save)

        def update_launch(*_):
            if tabs.select() == str(home):
                launch.pack_forget()
                save.pack_forget()
                return
            launch.configure(text="START TEST DRIVE" if tabs.select() == str(test_drive) else "PLAY GAME")
            launch.pack(side="right")
            save.pack(side="right", padx=10)
        tabs.bind("<<NotebookTabChanged>>", update_launch)
        update_launch()

    def build_home(self, home):
        self.preset = tk.StringVar(self.root)
        home.rowconfigure(0, weight=1)
        panel = ttk.Frame(home)
        panel.grid(row=0, column=0)
        edition = self.prefs.values.get(("Launcher", "Edition"), "Carmageddon")
        self.edition = tk.StringVar(self.root, edition if edition in EDITIONS else "Carmageddon")
        row = ttk.Frame(panel)
        row.pack(fill="x", pady=(0, 24))
        for name in EDITIONS:
            ttk.Radiobutton(row, text=name, value=name, variable=self.edition,
                            command=self.change_edition).pack(side="left", padx=(0, 18))
        for index, (name, detail) in enumerate((
            ("Classic", "Original steering, chase camera and HUD."),
            ("Modern", "Gamepad driving, updated physics, camera and HUD,\n"
                       "desktop resolution, 4x draw distance, mipmapping, shadows and vibration."),
        )):
            ttk.Radiobutton(panel, text=name, variable=self.preset, value=name,
                            command=lambda choice=index: self.apply_preset(choice)).pack(anchor="w")
            ttk.Label(panel, text=detail, foreground=SOFT).pack(anchor="w", padx=24, pady=(5, 24))
        self.custom = ttk.Radiobutton(panel, text="Custom", variable=self.preset, value="Custom")
        self.play_button = ttk.Button(panel, text="PLAY GAME", style="Play.TButton", command=self.play)
        self.play_button.pack(fill="x", pady=12)

    def apply_preset(self, index):
        for pair, values in PRESETS.items():
            self.fields[pair].set(values[index])

    def update_preset(self, *_):
        for index, name in enumerate(("Classic", "Modern")):
            if all(self.fields[pair].get() == values[index] for pair, values in PRESETS.items()):
                self.preset.set(name)
                self.custom.pack_forget()
                return
        self.preset.set("Custom")
        if not self.custom.winfo_manager():
            self.custom.pack(anchor="w", before=self.play_button)

    def change_edition(self):
        edition = self.edition.get()
        self.game = self.games.get(edition) or detect_game(self.prefs, self.executable, edition)
        self.show_game()

    def show_game(self):
        edition = self.edition.get()
        self.games[edition] = self.game
        self.game_button.configure(text=f"Game: {self.game.name}" if self.game else f"Choose {edition}…")
        self.status.configure(text="")

    def select_game(self):
        edition = self.edition.get()
        selected = filedialog.askdirectory(title=f"Select the {edition} folder containing DATA",
                                           initialdir=str(self.game or self.executable.parent))
        if not selected:
            return False
        folder = game_directory(selected, edition)
        if not folder:
            messagebox.showerror("Game folder", f"Choose the {edition} folder containing DATA/GENERAL.TXT.")
            return False
        self.game = folder
        self.show_game()
        return True

    def build_test_drive(self, tab):
        ttk.Label(tab, text="CHOOSE A MAP", foreground=ACCENT).grid(
            row=0, column=0, sticky="w", pady=(0, 10))
        ttk.Label(tab, text="No game files required", foreground=SOFT).grid(
            row=0, column=1, sticky="e", pady=(0, 10))
        maps = ttk.Frame(tab)
        maps.grid(row=1, column=0, columnspan=2, sticky="ew")
        self.track = self.field("TestDrive", "Map", "derby")
        if self.track.get() not in TRACKS:
            self.track.set("derby")
        previews = {}
        for i, (key, (name, _)) in enumerate(TRACKS.items()):
            maps.columnconfigure(i, weight=1, uniform="tracks")
            canvas = tk.Canvas(maps, width=160, height=119, bg=BG, highlightthickness=2,
                               cursor="hand2", takefocus=True)
            canvas.grid(row=0, column=i, padx=4, sticky="ew")
            for event in ("<Button-1>", "<Return>", "<space>"):
                canvas.bind(event, lambda _, value=key: self.track.set(value))
            previews[key] = canvas

            def paint(event, surface=canvas, course=key, title=name):
                x = event.width / 2
                surface.delete("all")
                for width, color in [(13, "#384858"), (2, "#5fe1d4")]:
                    style = dict(width=width, outline=color)
                    if course == "derby":
                        surface.create_oval(x-30, 14, x+30, 74, **style)
                    elif course == "eight":
                        for side in (-1, 1):
                            surface.create_oval(x+side*25-25, 19, x+side*25+25, 69, **style)
                    else:
                        for offset, start in ((-31, 90), (31, -90)):
                            surface.create_arc(x+offset-23, 21, x+offset+23, 67, start=start,
                                               extent=180, style=tk.ARC, **style)
                        for y in (21, 67):
                            surface.create_line(x-31, y, x+31, y, width=width, fill=color)
                y = {"oval": 21, "derby": 74, "eight": 44}[course]
                surface.create_rectangle(x-4, y-4, x+4, y+4, fill=ACCENT, outline="")
                surface.create_text(x, 100, text=title, fill=INK, font=("Helvetica", 11, "bold"))
            canvas.bind("<Configure>", paint)

        description = ttk.Label(tab, wraplength=565, foreground=INK)
        description.grid(row=2, column=0, columnspan=2, sticky="w", pady=15)
        settings = [
            ("Opponents", "AI opponents", "5", tuple(str(i) for i in range(8))),
            ("Pace", "AI pace", "Normal", ("Slow", "Normal", "Fast")),
            ("FrameCap", "Frame cap (fps)", "60", ("30", "60", "120")),
        ]
        for row, (key, label, default, values) in enumerate(settings, 3):
            var = self.field("TestDrive", key, default)
            if var.get() not in values:
                var.set(default)
            ttk.Label(tab, text=label).grid(row=row, column=0, sticky="w")
            box = ttk.Combobox(tab, values=values, textvariable=var, width=16, state="readonly")
            box.grid(row=row, column=1, sticky="e", pady=4)
            if key == "Pace":
                pace = box
        opponents = self.fields["TestDrive", "Opponents"]

        def update_track(*_):
            for key, preview in previews.items():
                preview.configure(highlightbackground=ACCENT if key == self.track.get() else PANEL)
            description.configure(text=TRACKS[self.track.get()][1])
            pace.configure(state="disabled" if opponents.get() == "0" else "readonly")
        self.track.trace_add("write", update_track)
        opponents.trace_add("write", update_track)
        update_track()
        ttk.Label(tab, foreground=SOFT, wraplength=540,
                  text="Uses your Handling settings. Press C or M to compare presets, R to restart "
                       "and Esc to exit. Choose 0 opponents for solo practice.").grid(
            row=6, column=0, columnspan=2, sticky="w", pady=(15, 0))

    def field(self, section, key, default, options=None):
        pair = section, key
        value = self.prefs.values.get(pair, default)
        if pair == ("Display", "DrawDistance"):
            value = "2x" if value.casefold() in ("extended", "far") else value.casefold()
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
            edition = self.edition.get()
            if edition != self.prefs.values.get(("Launcher", "Edition"), "Carmageddon"):
                changes["Launcher", "Edition"] = edition
            for name, folder in self.games.items():
                key = "Launcher", EDITIONS[name]
                if folder and str(folder) != self.prefs.values.get(key):
                    changes[key] = str(folder)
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

    def play(self, circuit=False):
        if not self.executable.is_file():
            selected = filedialog.askopenfilename(title="Select the Dethrace executable")
            if not selected:
                return
            self.executable = Path(selected)
        if not circuit and not (self.game and game_directory(self.game, self.edition.get())):
            self.game = detect_game(self.prefs, self.executable, self.edition.get())
            self.show_game()
            if not self.game and not self.select_game():
                return
        if self.save():
            try:
                command = [str(self.executable)]
                if circuit:
                    command.extend(["--circuit", "--handling"])
                    command.extend(self.fields["General", key].get() for key in (
                        "ModernHandling", "SuspensionDamping", "CollisionResponse",
                        "SteeringSensitivity", "SelfCentringSpeed"))
                    pace = ("Slow", "Normal", "Fast").index(self.fields["TestDrive", "Pace"].get())
                    command.extend(["--map", self.track.get(), "--ai", self.fields["TestDrive", "Opponents"].get(),
                                    "--pace", str(pace), "--fps", self.fields["TestDrive", "FrameCap"].get()])
                else:
                    command.extend(["--dir", str(self.game)])
                subprocess.Popen(command, cwd=self.executable.parent)
                if not circuit:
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
