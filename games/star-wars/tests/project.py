"""Exercise both native programs without a retail data dependency."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1] / "Project"
BIN = Path(sys.argv.pop(1)).resolve()
GAME, EDITOR = [BIN / name for name in ("star-wars", "star-wars-editor")]


class ProjectTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix="Star Wars workspace ")
        self.addCleanup(temp.cleanup)
        self.work = Path(temp.name)
        self.data = self.work / "Read only"
        self.data.mkdir()
        self.project = self.work / "New project"
        # Keep the suite independent of additional art in the user's working project.
        for folder in ("Assets", "Data", "Scripts", "Maps/Editor"):
            (self.project / folder).mkdir(parents=True)
        self.manifest = self.project / "Star-Wars.swproj"
        self.manifest.write_text("format=1\nentry=Crosswind.w3x\n")
        self.entry = self.project / "Maps/Editor/Crosswind.w3x"
        shutil.copyfile(ROOT / "Maps/Editor/Crosswind.w3x", self.entry)

    def invoke(self, exe, *args, expected=0):
        cmd = [exe, "-project", self.project, "-data", self.data, *args]
        env = dict(os.environ, HOME=str(self.work), XDG_DATA_HOME=str(self.work), SDL_VIDEODRIVER="dummy")
        proc = subprocess.run(cmd, cwd=self.work, env=env, text=True, capture_output=True, timeout=20)
        self.assertEqual(proc.returncode, expected, proc.stderr + proc.stdout)
        return proc.stdout + proc.stderr

    def test_project_identity(self):
        for exe in (EDITOR, GAME):
            with self.subTest(exe=exe.name):
                result = self.invoke(exe, "-project", self.manifest, "--check")
                self.assertIn("Star Wars | ", result)
                self.assertIn("entry Crosswind.w3x", result)

    def test_catalog_lookup_and_rescan(self):
        slot = self.project / "Assets/Models/Units"
        slot.mkdir(parents=True)
        asset = slot / "Test model.mdx"
        asset.write_bytes(b"sample")
        (slot / ".gitkeep").touch()
        (self.project / "Data/rules.json").write_text("{}")
        (self.project / "Scripts/start.lua").touch()
        (self.project / "Source").mkdir()
        (self.project / "Source/Working.blend").touch()
        for exe in (EDITOR, GAME):
            result = self.invoke(exe, "--list")
            self.assertIn("Data/rules.json", result)
            self.assertIn("Maps/Editor/Crosswind.w3x", result)
            self.assertIn("Scripts/start.lua", result)
            self.assertNotIn("Working.blend", result)
            self.assertNotIn(".gitkeep", result)
            self.assertIn("Assets/Models/Units/Test model.mdx", self.invoke(exe, "--lookup", "assets/models/units/test model.mdx"))
        asset.unlink()
        self.invoke(GAME, "--lookup", "assets/models/units/test model.mdx", expected=2)

    def test_editor_save_reopen_and_isolation(self):
        saved = self.project / "Maps/Editor/Local.w3m"
        self.invoke(EDITOR, "-map", "Local", "-roc", "--example")
        original = saved.read_bytes()
        self.assertGreater(len(original), 1000)
        self.invoke(EDITOR, "-map", "Local", "-roc", "--example")
        self.assertEqual(saved.read_bytes(), original)
        self.assertEqual(list(self.data.iterdir()), [])
        self.assertIn("Maps/Editor/Local.w3m", self.invoke(GAME, "--list"))
        self.manifest.write_text("format=1\nentry=Local.w3m\n")
        self.assertIn("Local.w3m", self.invoke(EDITOR, "--example"))
        self.assertIn("Local.w3m", self.invoke(GAME, "--check"))

    def test_bad_projects(self):
        for text in ("", "format=2\nentry=Map.w3x", "format=1\nentry=../escape.w3m",
                     "format=1\nentry=Missing.w3x", "format=1\nentry=A.w3m\nentry=B.w3m"):
            self.manifest.write_text(text)
            for exe in (GAME, EDITOR):
                self.invoke(exe, "--check", expected=2)

    def test_damaged_startup_map(self):
        self.entry.write_bytes(b"not a map")
        for exe in (GAME, EDITOR):
            self.assertIn("Invalid map archive", self.invoke(exe, "--check", expected=2))

    def test_catalog_order(self):
        for i in range(83):
            (self.project / f"Assets/file-{82-i:02d}.mdx").touch()
        result = self.invoke(EDITOR, "--list")
        files = [line for line in result.splitlines() if line.startswith("Assets/")]
        self.assertEqual(len(files), 83)
        self.assertEqual(files, sorted(files))
        self.assertIn("Crosswind.w3x", self.invoke(GAME, "-project", self.manifest, "--check"))

    def test_collision_and_links(self):
        (self.project / "Assets/A.mdx").touch()
        (self.project / "Assets/a.mdx").touch()
        if len(list((self.project / "Assets").iterdir())) == 2:
            self.assertIn("collision", self.invoke(GAME, "--check", expected=2))
        (self.project / "Assets/a.mdx").unlink()
        (self.project / "Assets/cycle").symlink_to(self.project, target_is_directory=True)
        self.assertIn("link", self.invoke(EDITOR, "--check", expected=2))

    @unittest.skipUnless(os.getenv("STAR_WARS_TEST_DATA"), "Set STAR_WARS_TEST_DATA for engine tests")
    def test_real_pair(self):
        # The map selected by F5 must win over both the default and a stale installation copy.
        for archive in ("War3.mpq", "War3Local.mpq", "War3Patch.mpq", "War3x.mpq"):
            (self.data / archive).symlink_to((Path(os.environ["STAR_WARS_TEST_DATA"]) / archive).resolve(strict=True))
        stale = self.data / "Maps/Editor/Side.w3m"
        stale.parent.mkdir(parents=True)
        stale.write_bytes(b"never overwrite this")
        env = dict(os.environ, XDG_DATA_HOME=str(self.work), HOME=str(self.work), SDL_AUDIODRIVER="dummy")

        def run(exe, *args):
            cmd = [exe, "-project", self.project, "-data", self.data, *args]
            log = subprocess.run(cmd, env=env, cwd=self.work, text=True, stdout=subprocess.PIPE,
                                 stderr=subprocess.STDOUT, timeout=180)
            self.assertEqual(log.returncode, 0, log.stdout[-2000:])
            self.assertIn("Server initialized", log.stdout)
            self.assertNotIn("JASS runtime error", log.stdout)
            return log.stdout

        direct = run(GAME, "-com_fast_forward", "+dedicated", "1", "+set", "sv_wait_for_begin", "0",
                     "+com_frame_limit", "120")
        self.assertIn("Starting Maps/Editor/Crosswind.w3x", direct)
        play = run(EDITOR, "-map", "Side", "-roc", "--low-load", "--smoke")
        self.assertIn("Starting Maps/Editor/Side.w3m", play)
        self.assertIn("G_ClientBegin", play)
        self.assertTrue(any(p.stat().st_size > 5000 for p in (self.work / "screenshots").glob("shot*.jpg")))
        self.assertEqual(stale.read_bytes(), b"never overwrite this")
        self.assertGreater((self.project / "Maps/Editor/Side.w3m").stat().st_size, 1000)

    @unittest.skipUnless(sys.platform.startswith("linux"), "Capture the launched process on Linux")
    def test_playtest_executable(self):
        # The editor accepts existing archives. Empty files make the real child stop before gameplay.
        for name in ("War3.mpq", "War3x.mpq"):
            (self.data / name).touch()
        result = self.invoke(EDITOR, "--smoke", expected=1)
        self.assertIn("Set -data to your Warcraft III archives.", result)
        self.assertEqual(result.count(f"Star Wars | {self.project} |"), 2, result)

    def test_missing_data(self):
        self.assertIn("War3.mpq", self.invoke(GAME, expected=2))


if __name__ == "__main__":
    unittest.main()
