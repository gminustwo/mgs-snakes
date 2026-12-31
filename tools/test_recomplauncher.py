#!/usr/bin/env python3
"""Checks recomplauncher.json (RecompLauncher's profile: setup, start, settings, saves) against the
game; needs no game files.

  python tools/test_recomplauncher.py [--schema <recomplauncher.json schema>] [--exe <mgs_snakes>] [--disc1 <disc 1>]

--schema: validate against RecompLauncher's published schema (https://recomplauncher.com/schema/
recomplauncher.json; needs the jsonschema module). --exe: run the setup step (--prepare) as the
launcher does, with RECOMPLAUNCHER_DATA in a temporary folder (on Windows from a hard-linked copy of
the program with a user folder of its own), never in your own user folder. --disc1 with --exe: your
disc 1 image; the setup must accept it, and the settings.ini it writes must hold the manifest's
defaults.
"""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = ROOT / "recomplauncher.json"
PROGRAMS = ["mgs_snakes.exe", "Twin Snakes Decomp.app", "TwinSnakesDecomp.AppImage"]
SCHEMA = EXE = DISC1 = None


def manifest():
    return json.loads(MANIFEST.read_text(encoding="utf-8"))


def written_keys():
    # the keys settings::save writes (src/runtime/settings.cpp)
    text = (ROOT / "src/runtime/settings.cpp").read_text(encoding="utf-8")
    return set(re.findall(r'fprintf\(f, "([a-z0-9_]+)=', text))


def setting_values(s):
    """(key, value) pairs a setting can write, and its defaults."""
    pairs = [(k, v) for c in s.get("choices", []) for k, v in c.get("set", {}).items()]
    if "slider" in s:
        pairs.append((s["slider"]["key"], None))
    return pairs


class ManifestTests(unittest.TestCase):
    def test_programs_and_arguments(self):
        m = manifest()
        self.assertEqual(m["repo"], "gminustwo/mgs-snakes")
        self.assertEqual(m["start"]["program"], PROGRAMS)
        self.assertEqual(m["prepare"]["program"], PROGRAMS)
        # one argument per disc, flag and path together: an optional disc not picked leaves it out
        discs = ["--disc1={input:disc1}", "--disc2={input:disc2}"]
        self.assertEqual(m["start"]["args"], ["--play"] + discs)
        self.assertEqual(m["prepare"]["args"], ["--prepare"] + discs)
        main = (ROOT / "src/runtime/main.cpp").read_text(encoding="utf-8")
        for flag in ('"--prepare"', '"--disc1="', '"--disc2="'):
            self.assertIn(flag, main)
        self.assertIn('"--play"', (ROOT / "src/runtime/gfx/gx_bridge.cpp").read_text(encoding="utf-8"))

    def test_two_discs(self):
        inputs = manifest()["inputs"]
        self.assertEqual([i["id"] for i in inputs], ["disc1", "disc2"])
        # The formats named in the label: RecompLauncher takes a compressed image (.rvz, .gcz, .wia,
        # NKit) as it is only when the label names its kind (its profile.rs check_copy); otherwise it
        # offers to make a plain .iso first (issue #50: its NKit conversion grew to 40 GB)
        self.assertEqual([i["label"] for i in inputs],
                         ["Disc 1 (.rvz, .iso, .gcz, .wia or .nkit.iso)", "Disc 2 (.rvz, .iso, .gcz, .wia or .nkit.iso)"])
        for i in inputs:
            for kind in (".rvz", ".gcz", ".wia", ".nkit"):
                self.assertIn(kind, i["label"].lower())
        for i in inputs:
            self.assertEqual(i["role"], "disc")
            self.assertEqual(i["check"], {"ids": ["GGSEA4", "GGSPA4", "GGSJA4"]})
            # the images the game reads (src/common/disc_image.cpp; main.cpp findDisc)
            self.assertEqual(i["formats"], [{"type": "file", "extensions": ["rvz", "iso", "gcm", "wia", "gcz"]}])
            # (every disc required, as RecompLauncher's multi-disc example: optional inputs show as add-ons)
            self.assertFalse(i.get("optional", False))
        main = (ROOT / "src/runtime/main.cpp").read_text(encoding="utf-8")
        for ext in i["formats"][0]["extensions"]:
            self.assertIn(f'ext != ".{ext}"', main)

    def test_settings_are_the_games_own(self):
        m = manifest()
        keys = written_keys()
        ids = [s["id"] for s in m["settings"]]
        self.assertEqual(len(ids), len(set(ids)))
        for s in m["settings"]:
            pairs = setting_values(s)
            self.assertTrue(pairs, s["id"])
            for k, _ in pairs:
                self.assertIn(k, keys, s["id"])
            self.assertEqual(set(s["defaults"]), {k for k, _ in pairs}, s["id"])
            for k, v in s["defaults"].items():
                if "slider" in s:
                    sl = s["slider"]
                    self.assertLess(sl["min"], sl["max"])
                    self.assertTrue(sl["min"] <= float(v) <= sl["max"], s["id"])
                else:
                    self.assertIn(v, [c["set"][k] for c in s["choices"]], s["id"])
            for k in s.get("when", {}):
                self.assertIn(k, keys, s["id"])
        groups = {g["id"] for g in m["groups"]}
        self.assertTrue(groups <= {s.get("group") for s in m["settings"]})

    def test_places_are_in_data(self):
        # Under RecompLauncher everything goes in {data} (RECOMPLAUNCHER_DATA: mods.cpp userDir), the shader
        # cache in {data}/cache (gx_bridge.cpp), the memory card in {data}/saves (hw.cpp cardImagePath)
        src = ROOT / "src/runtime"
        self.assertIn('getenv("RECOMPLAUNCHER_DATA")', (src / "mods.cpp").read_text(encoding="utf-8"))
        self.assertIn('mods::userDir() + "cache/"', (src / "gfx/gx_bridge.cpp").read_text(encoding="utf-8"))
        self.assertIn("mods::dataDirGiven()", (src / "hw/hw.cpp").read_text(encoding="utf-8"))
        m = manifest()
        self.assertEqual(m["config"][0]["file"], [{"path": "{data}/settings.ini"}])
        sub = {"saves": "/saves", "logs": "/logs", "data": "", "textures": "/textures", "mods": "/mods", "characters": "/characters"}
        self.assertEqual(m["folders"], {k: [{"path": "{data}" + s}] for k, s in sub.items()})
        self.assertEqual(m["saves"], ["{data}/saves"])
        for a in m["actions"]:
            self.assertIn(a.get("open") or a["clear"].split("/")[0], m["folders"])
        self.assertIn({"id": "cache", "label": "Shader cache", "clear": "data/cache"},
                      [{k: a[k] for k in ("id", "label", "clear") if k in a} for a in m["actions"]])

    def test_no_self_update_under_the_launcher(self):
        text = (ROOT / "src/runtime/update.cpp").read_text(encoding="utf-8")
        self.assertIn('getenv("RECOMPLAUNCHER")', text)
        for fn in ("void check() {\n    if (launcherManaged()) return;", "void install() {\n    if (launcherManaged()) return;"):
            self.assertIn(fn, text)

    def test_release_packages_carry_it(self):
        self.assertIn("recomplauncher.json", (ROOT / "tools/make_release_win.ps1").read_text(encoding="utf-8"))
        self.assertIn("recomplauncher.json", (ROOT / "tools/make_appimage.sh").read_text(encoding="utf-8"))

    def test_matches_the_schema(self):
        if not SCHEMA:
            self.skipTest("pass --schema to validate against RecompLauncher's published schema")
        import jsonschema
        jsonschema.Draft7Validator(json.loads(SCHEMA.read_text(encoding="utf-8"))).validate(manifest())


class SetupStepTests(unittest.TestCase):
    """The program's --prepare in a copy of its own; your user folder is never used."""

    def setUp(self):
        if not EXE:
            self.skipTest("pass --exe to run the setup step")
        # (Windows: on the program's drive, for hard links)
        self.tmp = Path(tempfile.mkdtemp(prefix="tsr setup ", dir=EXE.parent.parent if sys.platform == "win32" else None))
        self.env = {k: v for k, v in os.environ.items() if not k.startswith(("R2_", "RECOMPLAUNCHER"))}
        self.user = self.tmp / "recompdata"  # (what the launcher passes: {install}/recompdata, made before the step)
        self.user.mkdir()
        self.env.update(SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy", RECOMPLAUNCHER="1", RECOMPLAUNCHER_DATA=str(self.user))
        self.own = None  # the copy's own user folder (Windows), which must stay empty
        if sys.platform == "win32":
            app = self.tmp / "app"
            app.mkdir()
            for f in EXE.parent.iterdir():
                if f.suffix.lower() in (".exe", ".dll") and f.is_file():
                    try:
                        os.link(f, app / f.name)
                    except OSError:
                        shutil.copy2(f, app / f.name)
            self.own = app / "user"
            self.own.mkdir()  # (portable: never %APPDATA%, should the data folder be ignored)
            self.exe = app / EXE.name
        else:
            self.exe = EXE
            self.env["APPIMAGE_EXTRACT_AND_RUN"] = "1"
            self.env["XDG_DATA_HOME"] = str(self.tmp / "xdg")  # (never your own, should the data folder be ignored)

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def run_setup(self, *args):
        return subprocess.run([str(self.exe), "--prepare", *args], env=self.env, cwd=self.tmp, capture_output=True,
                              text=True, timeout=60)

    def test_no_disc_is_an_argument_error(self):
        r = self.run_setup()
        self.assertEqual(r.returncode, 2, r.stdout + r.stderr)
        self.assertFalse((self.user / "settings.ini").exists())

    def test_another_file_is_refused_by_input(self):
        bad = self.tmp / "not a disc.iso"
        bad.write_bytes(bytes(0x10000))
        r = self.run_setup("--disc1=" + str(bad))
        self.assertEqual(r.returncode, 1, r.stdout + r.stderr)
        self.assertRegex(r.stdout, r"(?m)^wrong-input disc1 \S")
        progress = [float(line.split()[1]) for line in r.stdout.splitlines() if line.startswith("progress ")]
        self.assertTrue(progress and progress == sorted(progress) and all(0 <= p < 1 for p in progress), r.stdout)
        self.assertFalse((self.user / "settings.ini").exists())
        self.assertFalse(list(self.user.glob("logs/*.log")))  # (no session log for the setup step)

    def test_your_disc_and_the_defaults(self):
        if not DISC1:
            self.skipTest("pass --disc1 <your disc 1 image> with --exe")
        r = self.run_setup("--disc1=" + str(DISC1))
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertIn("progress 0.95 Ready", r.stdout)
        ini = {}
        for line in (self.user / "settings.ini").read_text(encoding="utf-8").splitlines():
            if line and not line.startswith("#") and "=" in line:
                k, v = line.split("=", 1)
                ini[k] = v
        self.assertEqual(ini["disc_path"], str(DISC1))
        for s in manifest()["settings"]:
            for k, v in s["defaults"].items():
                self.assertEqual(ini[k], v, s["id"])
        if self.own:
            self.assertEqual(list(self.own.iterdir()), [])


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--schema", type=Path)
    ap.add_argument("--exe", type=lambda s: Path(s).resolve())
    ap.add_argument("--disc1", type=lambda s: Path(s).resolve())
    o, rest = ap.parse_known_args()
    SCHEMA, EXE, DISC1 = o.schema, o.exe, o.disc1
    unittest.main(argv=[sys.argv[0], *rest])
