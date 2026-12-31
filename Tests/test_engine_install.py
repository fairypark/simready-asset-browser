"""No editors or real engine paths. The simulated engine lives in a fresh temporary folder."""
import json
import os
from pathlib import Path
import runpy
import tempfile
import unittest


install = runpy.run_path(str(Path(__file__).resolve().parents[1]/"Tools/engine_install.py"))["install"]


def document(**items):
    return json.dumps(items).encode("utf8")


@unittest.skipUnless(os.name == "nt", "Windows install operation")
class EngineInstall(unittest.TestCase):
    def setUp(self):
        workspace = tempfile.TemporaryDirectory()
        self.addCleanup(workspace.cleanup)
        self.engine = Path(workspace.name).resolve()/"Engine"
        self.plugins = self.engine/"Plugins"
        self.plugins.mkdir(parents=True)
        (self.engine/"Build").mkdir()
        (self.engine/"Binaries/Win64").mkdir(parents=True)
        (self.engine/"Build/Build.version").write_bytes(document(MajorVersion=5, MinorVersion=9, PatchVersion=0))
        self.modules = "Binaries/Win64/UnrealEditor.modules"
        (self.engine/self.modules).write_bytes(document(BuildId="test"))
        self.descriptor = "SimReadyBrowser.uplugin"
        self.metadata = dict(EngineVersion="5.9.0", Installed=True, Modules=[dict(Type="Editor")])
        self.files = {
            self.descriptor:document(**self.metadata),
            self.modules:document(BuildId="test", Modules={"SimReadyBrowser":"UnrealEditor-SimReadyBrowser.dll"}),
            "Resources/provider.py":b"# mock",
        }
        self.dest = self.plugins/"Marketplace/SimReadyBrowser"

    def test_install_and_identical_retry(self):
        for _ in range(2):
            self.assertEqual(install(self.engine, self.files), self.dest)
        self.assertEqual({p.relative_to(self.dest).as_posix():p.read_bytes()
                          for p in self.dest.rglob("*") if p.is_file()}, self.files)
        self.assertEqual(list(self.dest.parent.iterdir()), [self.dest])

    def test_existing_files_preserved(self):
        self.dest.mkdir(parents=True)
        marker = self.dest/self.descriptor
        marker.write_bytes(b"existing")
        with self.assertRaises(ValueError):
            install(self.engine, self.files)
        self.assertEqual(marker.read_bytes(), b"existing")
        self.assertEqual(list(self.dest.iterdir()), [marker])

    def test_existing_copy_in_another_location(self):
        existing = self.plugins/"Another"/self.descriptor
        existing.parent.mkdir()
        existing.write_bytes(b"other")
        with self.assertRaises(FileExistsError):
            install(self.engine, self.files)
        self.assertFalse(self.dest.exists())
        self.assertEqual(existing.read_bytes(), b"other")

    def test_invalid_destination_or_build(self):
        for key in ("../unexpected", "C:/bad", "Resources//extra", "other:stream", r"..\test"):
            with self.subTest(key=key), self.assertRaises(ValueError):
                install(self.engine, {**self.files,key:b"unused"})
        (self.engine/self.modules).write_bytes(document(BuildId="other"))
        with self.assertRaises(ValueError):
            install(self.engine, self.files)
        self.assertFalse(self.dest.exists())

    def test_autoenable_and_runtime_rejected(self):
        for changes in (dict(EnabledByDefault=True), dict(Modules=[dict(Type="Runtime")]),
                        dict(Installed=False), dict(EngineVersion="5.8.0")):
            with self.subTest(changes=changes), self.assertRaises(ValueError):
                entry = document(**{**self.metadata,**changes})
                install(self.engine, {**self.files, self.descriptor:entry})
        self.assertFalse(self.dest.exists())


if __name__ == "__main__":
    unittest.main()
