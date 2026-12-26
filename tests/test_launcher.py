import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from tools.launcher import Launcher, Preferences, detect_game, tk, ttk


class LauncherTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.path = Path(temp.name) / "dethrace.ini"

    def test_detection(self):
        game = self.path.parent / "Original"
        (game / "DATA").mkdir(parents=True)
        (game / "DATA/GENERAL.TXT").touch()
        self.path.write_text(f"[Launcher]\nGameDirectory = {game}\n", encoding="utf8")
        prefs = Preferences(self.path)
        self.assertEqual(detect_game(prefs, self.path.parent / "bin/dethrace"), game)
        prefs.values["Launcher", "GameDirectory"] = str(self.path.parent / "missing")
        self.assertEqual(detect_game(prefs, game / "dethrace"), game)

    def test_patch(self):
        self.path.write_bytes(b"[General]\r\nModernHandling = 0 ; keep\r\n[Games]\r\nc1 = /path\r\n")
        prefs = Preferences(self.path)
        prefs.save({("General", "ModernHandling"): "1", ("Controller", "Horn"): "North"})
        self.assertEqual(self.path.read_bytes(),
                         b"[General]\r\nModernHandling = 1 ; keep\r\n[Games]\r\nc1 = /path\r\n"
                         b"[Controller]\r\nHorn = North\r\n")
        with self.assertRaises(ValueError):
            prefs.save({("Controller", "Horn"): "East"})

    def test_draw_distance(self):
        root = tk.Tk()
        self.addCleanup(root.destroy)
        pair = "Display", "DrawDistance"
        for saved, expected in (("Extended", "2x"), ("Far", "2x"), ("2x", "2x"),
                                ("4x", "4x"), ("8x", "8x"), ("unknown", "Classic")):
            with self.subTest(saved=saved):
                self.path.write_text(f"[Display]\nDrawDistance = {saved}\n", encoding="utf8")
                window = tk.Toplevel(root)
                app = Launcher(window, Preferences(self.path), self.path.with_name("dethrace"))
                self.assertEqual(list(app.display_choices[pair]), ["Classic", "2x", "4x", "8x"])
                self.assertEqual(app.fields[pair].get(), expected)
                window.destroy()

    def test_presets(self):
        root = tk.Tk()
        self.addCleanup(root.destroy)
        binary = self.path.with_name("dethrace")
        app = Launcher(root, Preferences(self.path), binary)
        self.assertEqual(app.preset.get(), "Classic")
        app.choices["Horn"][0].set("D-pad left")
        app.fields["Display", "Monitor"].set("2")
        app.fields["Sound", "Enabled"].set("0")
        app.apply_preset(1)
        self.assertEqual(app.preset.get(), "Modern")
        self.assertEqual(app.hud_style.get(), "Modern")
        self.assertEqual(app.camera.get(), "Modern")
        self.assertEqual(app.fields["Display", "InsetResolution"].get(), "Match race")
        self.assertEqual(app.fields["Display", "VehicleShadows"].get(), "Dynamic")
        self.assertEqual(app.fields["General", "CollisionResponse"].get(), "1")
        self.assertEqual(app.choices["Horn"][0].get(), "D-pad left")
        app.hud_style.set("Classic")
        self.assertEqual(app.preset.get(), "Custom")
        self.assertTrue(app.custom.winfo_manager())
        self.assertTrue(app.save())
        reopened = Launcher(tk.Toplevel(root), Preferences(self.path), binary)
        self.assertEqual(reopened.preset.get(), "Custom")
        reopened.hud_style.set("Modern")
        self.assertEqual(reopened.preset.get(), "Modern")
        self.assertEqual(reopened.fields["Display", "InsetResolution"].get(), "Match race")
        self.assertEqual(reopened.fields["Display", "DrawDistance"].get(), "4x")
        reopened.fields["Display", "DrawDistance"].set("8x")
        self.assertEqual(reopened.preset.get(), "Custom")
        reopened.apply_preset(1)
        self.assertEqual(reopened.fields["Display", "DrawDistance"].get(), "4x")
        self.assertEqual(reopened.fields["Display", "TextureFiltering"].get(), "Mipmapped")
        reopened.fields["Display", "TextureFiltering"].set("Bilinear")
        self.assertEqual(reopened.preset.get(), "Custom")
        self.assertTrue(reopened.save())
        filtered = Launcher(tk.Toplevel(root), Preferences(self.path), binary)
        self.assertEqual(filtered.fields["Display", "TextureFiltering"].get(), "Bilinear")
        self.assertEqual(filtered.preset.get(), "Custom")
        reopened.fields["Display", "TextureFiltering"].set("Classic")
        self.assertEqual(reopened.preset.get(), "Custom")
        self.assertTrue(reopened.save())
        self.assertEqual(Preferences(self.path).values["Display", "TextureFiltering"], "Classic")
        reopened.apply_preset(1)
        self.assertEqual(reopened.fields["Display", "TextureFiltering"].get(), "Mipmapped")
        reopened.fields["Display", "Lighting"].set("Dynamic")
        self.assertEqual(reopened.preset.get(), "Custom")
        reopened.apply_preset(0)
        self.assertEqual(reopened.fields["Display", "TextureFiltering"].get(), "Classic")
        self.assertEqual(reopened.fields["Display", "DrawDistance"].get(), "Classic")
        self.assertEqual(reopened.fields["Display", "Lighting"].get(), "Classic")
        self.assertEqual(reopened.preset.get(), "Classic")
        self.assertEqual(reopened.hud_style.get(), "Classic")
        self.assertEqual(reopened.choices["Horn"][0].get(), "D-pad left")
        self.assertEqual(reopened.fields["Display", "Monitor"].get(), "2")
        self.assertEqual(reopened.fields["Sound", "Enabled"].get(), "0")
        self.assertFalse(reopened.custom.winfo_manager())

    @patch("tools.launcher.subprocess.Popen")
    def test_splat_pack(self, popen):
        root = tk.Tk()
        binary = self.path.parent / "dethrace.exe"
        binary.touch()
        original = self.path.parent / "CARMA"
        splat = self.path.parent / "SPLAT"
        for folder in (original, splat):
            (folder / "DATA/RACES").mkdir(parents=True)
            (folder / "DATA/GENERAL.TXT").touch()
        (splat / "DATA/RACES/CASTLE.TXT").touch()
        self.path.write_text(f"[Games]\nc1 = {original}\nsp = {splat}\n", encoding="utf8")
        app = Launcher(root, Preferences(self.path), binary)
        self.assertEqual(app.game, original)
        app.edition.set("Splat Pack")
        app.change_edition()
        self.assertEqual(app.game, splat)
        app.play()
        popen.assert_called_once_with([str(binary), "--dir", str(splat.resolve())], cwd=binary.parent)
        prefs = Preferences(self.path)
        self.assertEqual(prefs.values["Launcher", "Edition"], "Splat Pack")
        self.assertEqual(prefs.values["Launcher", "GameDirectory"], str(original.resolve()))
        self.assertEqual(prefs.values["Launcher", "SplatPackDirectory"], str(splat.resolve()))

    def test_physics_options(self):
        root = tk.Tk()
        self.addCleanup(root.destroy)
        self.path.write_bytes(b"[General]\nModernHandling = 0\nPhysicsPerFrame = 1\n")
        app = Launcher(root, Preferences(self.path), self.path.with_name("dethrace"))
        damping = app.fields["General", "SuspensionDamping"]
        impacts = app.fields["General", "CollisionResponse"]
        self.assertEqual((damping.get(), impacts.get()), ("0", "0"))
        for a, b in [("1", "0"), ("1", "1"), ("0", "1"), ("0", "0")]:
            damping.set(a)
            impacts.set(b)
            self.assertTrue(app.save())
            saved = Preferences(self.path).values
            self.assertEqual(saved["General", "SuspensionDamping"], a)
            self.assertEqual(saved.get(("General", "CollisionResponse"), "0"), b)
            self.assertEqual(saved["General", "ModernHandling"], "0")
            self.assertEqual(saved["General", "PhysicsPerFrame"], "1")

    @patch("tools.launcher.subprocess.Popen")
    def test_circuit_without_game_directory(self, popen):
        root = tk.Tk()
        binary = self.path.with_name("dethrace")
        binary.touch()
        app = Launcher(root, Preferences(self.path), binary)
        app.modern.set("1")
        app.fields["General", "CollisionResponse"].set("1")
        app.fields["General", "SteeringSensitivity"].set("1.2")
        self.addCleanup(root.destroy)
        self.assertEqual(app.track.get(), "derby")
        tabs = next(w for w in root.winfo_children() if isinstance(w, ttk.Notebook))
        tabs.select(next(t for t in tabs.tabs() if tabs.tab(t, "text") == "TEST DRIVE"))
        root.update()
        frame = root.nametowidget(tabs.select())
        cards = next(w for w in frame.winfo_children() if isinstance(w, ttk.Frame))
        cards.winfo_children()[1].event_generate("<Button-1>")
        self.assertEqual(app.track.get(), "eight")
        app.fields["TestDrive", "Opponents"].set("3")
        app.fields["TestDrive", "Pace"].set("Fast")
        app.fields["TestDrive", "FrameCap"].set("120")
        button = next(w for parent in root.winfo_children() for w in parent.winfo_children()
                      if isinstance(w, ttk.Button) and w.cget("text") == "START TEST DRIVE")
        button.invoke()
        self.assertEqual(Preferences(self.path).values["TestDrive", "Map"], "eight")
        popen.assert_called_once_with(
            [str(binary), "--circuit", "--handling", "1", "0", "1", "1.2", "1.0",
             "--map", "eight", "--ai", "3", "--pace", "2", "--fps", "120"],
            cwd=binary.parent)

    @patch("tools.launcher.subprocess.Popen")
    @patch("tools.launcher.messagebox.showerror")
    @patch("tools.launcher.filedialog.askdirectory")
    def test_launch(self, picker, error, popen):
        game = self.path.parent.resolve() / "Carmageddon Max Pack"
        (game / "DATA").mkdir(parents=True)
        (game / "DATA/GENERAL.TXT").touch()
        root = tk.Tk()
        binary = self.path.with_name("dethrace")
        binary.touch()
        app = Launcher(root, Preferences(self.path), binary)
        with patch.object(root, "report_callback_exception") as callback_error:
            root.update()
            callback_error.assert_not_called()
        self.assertEqual(app.fields["General", "ChaseCamera"].get(), "Classic")
        self.assertEqual(app.hud_style.get(), "Classic")
        self.assertTrue(all(box.instate(["disabled"]) for box in app.hud_tuners))
        app.hud_style.set("Modern")
        self.assertTrue(all(box.instate(["!disabled"]) for box in app.hud_tuners))
        app.fields["HUD", "Scale"].set("125")
        app.fields["HUD", "SafeArea"].set("6")
        orbit = app.camera_options["Orbit"]
        self.assertTrue(orbit.instate(["disabled"]))
        app.fields["General", "ChaseCamera"].set("Cinematic")
        self.assertFalse(orbit.instate(["disabled"]))
        app.look.set("High")
        app.fields["Camera", "FixedFOV"].set("1")
        self.assertEqual(app.fields["General", "Windowed"].get(), "Borderless fullscreen")
        app.fields["General", "Windowed"].set("Windowed")
        app.fields["General", "FPSLimit"].set("144 fps")
        app.fields["Display", "VSync"].set("0")
        app.fields["Display", "Monitor"].set("2")
        app.fields["Display", "Resolution"].set("Desktop")
        self.assertEqual(app.fields["Display", "VehicleShadows"].get(), "Classic")
        app.fields["Display", "VehicleShadows"].set("Dynamic (high)")
        self.assertEqual(app.fields["Display", "Lighting"].get(), "Classic")
        app.fields["Display", "Lighting"].set("Dynamic (high)")
        self.assertEqual(app.fields["Display", "TextureFiltering"].get(), "Classic")
        self.assertEqual(app.fields["Display", "DrawDistance"].get(), "Classic")
        app.fields["Display", "DrawDistance"].set("8x")
        app.modern.set("1")
        app.choices["Steer"][0].set("Right stick")
        self.assertTrue(orbit.instate(["disabled"]))
        app.choices["Horn"][0].set("A / Cross")
        app.play()
        error.assert_called_once()
        popen.assert_not_called()
        app.reset_mapping()
        self.assertFalse(orbit.instate(["disabled"]))
        self.assertEqual(app.choices["Repair"][0].get(), "Y / Triangle")
        self.assertEqual(app.choices["Recovery"][0].get(), "Back / Select")
        self.assertEqual(app.choices["LookBack"][0].get(), "Right stick click")
        app.choices["LookBack"][0].set("Left stick click")
        app.choices["Horn"][0].set("D-pad left")
        app.fields["General", "SteeringSensitivity"].set("1.25")
        app.fields["Sound", "Enabled"].set("0")
        self.assertEqual(app.fields["Controller", "MenuNavigation"].get(), "1")
        app.fields["Controller", "MenuNavigation"].set("0")
        app.fields["Controller", "ImpactVibration"].set("101")
        self.assertFalse(app.save())
        app.fields["Controller", "ImpactVibration"].set("75")
        app.fields["Controller", "TerrainVibration"].set("30")
        app.fields["Controller", "TractionVibration"].set("45")
        with patch("tools.launcher.detect_game", return_value=None):
            app.game = None
            picker.side_effect = ["", str(self.path.parent), str(game / "DATA")]
            app.play()
            app.play()
            popen.assert_not_called()
            app.play()
        popen.assert_called_once_with([str(binary), "--dir", str(game)], cwd=binary.parent)
        self.assertEqual(Preferences(self.path).values, {
            ("Launcher", "GameDirectory"): str(game),
            ("General", "ModernHandling"): "1", ("General", "SteeringSensitivity"): "1.25",
            ("General", "ChaseCamera"): "Cinematic",
            ("General", "Windowed"): "1", ("General", "FPSLimit"): "144",
            ("Display", "VSync"): "0", ("Display", "Monitor"): "2",
            ("Display", "Resolution"): "Desktop", ("Display", "DrawDistance"): "8x",
            ("Display", "VehicleShadows"): "High", ("Display", "Lighting"): "High",
            ("HUD", "Style"): "Modern", ("HUD", "Scale"): "125", ("HUD", "SafeArea"): "6",
            ("Camera", "LookAhead"): "High", ("Camera", "FixedFOV"): "1",
            ("Controller", "Horn"): "Left", ("Sound", "Enabled"): "0",
            ("Controller", "LookBack"): "LeftStick",
            ("Controller", "MenuNavigation"): "0", ("Controller", "ImpactVibration"): "75",
            ("Controller", "TerrainVibration"): "30", ("Controller", "TractionVibration"): "45",
        })
