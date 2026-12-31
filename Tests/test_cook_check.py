"""Exercise the offline cook checks on deliberately incomplete reports. Never start a game."""
import json
from pathlib import Path
import runpy
import tempfile
import unittest


CHECK = runpy.run_path(str(Path(__file__).with_name("check_game.py")))
validate = CHECK["validate"]


class CookGuard(unittest.TestCase):
    def setUp(self):
        workspace = tempfile.TemporaryDirectory()
        self.addCleanup(workspace.cleanup)
        self.project = Path(workspace.name)
        self.bin = self.project/"Binaries/Win64"
        self.bin.mkdir(parents=True)
        self.report = self.project/"Reports/d3d11-60"
        self.report.mkdir(parents=True)

    def receipt(self, dev=False, **override):
        target = dict(TargetName="SRProbe", Platform="Win64", TargetType="Game",
                      Configuration="Development" if dev else "Shipping", BuildPlugins=["ACLPlugin"])
        target.update(override)
        name = "SRProbe.target" if dev else "SRProbe-Win64-Shipping.target"
        (self.bin/name).write_text(json.dumps(target))

    def test_mislabeled_game(self):
        for field, wrong in [("TargetName","Other"), ("Configuration","Development"),
                             ("Platform","Linux"), ("TargetType","Editor")]:
            with self.subTest(field=field), self.assertRaisesRegex(ValueError, "Wrong game receipt"):
                self.receipt(**{field:wrong})
                validate(self.project, False, False)

    def test_messaging_and_editor_plugins_rejected(self):
        for name in ("TcpMessaging", "UdpMessaging", "SimReadyBrowser", "USDImporter", "PythonScriptPlugin"):
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, "Unexpected plugin"):
                self.receipt(BuildPlugins=["ACLPlugin",name])
                validate(self.project, False, False)

    def test_no_execution_allowed_for_development(self):
        self.receipt(dev=True)
        for output in ("metrics.txt", "network.json"):
            with self.subTest(output=output), self.assertRaisesRegex(ValueError, "must not run"):
                (self.report/output).touch()
                validate(self.project, False, False, cook_only=True)
            (self.report/output).unlink()

    def test_missing_or_duplicate_metrics(self):
        read = CHECK["one"]
        line = "SR_GAME shipping=1 trace=0\n"
        self.assertEqual(read(line,"GAME"), {"shipping":"1","trace":"0"})
        for bad in ("", line*2):
            with self.assertRaises(ValueError):
                read(bad, "GAME")


if __name__ == "__main__":
    unittest.main()
