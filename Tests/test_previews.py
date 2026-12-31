"""No editor or network required. Exercise the same branch used by the virtualized grid."""
from pathlib import Path
from tempfile import TemporaryDirectory
from threading import Event
from unittest import TestCase, mock
import json
import runpy

api = runpy.run_path(str(Path(__file__).resolve().parents[1] / "SimReadyBrowser/Resources/provider.py"))
run = api["run"]
api = run.__globals__
Error = api["Error"]


class PreviewWindows(TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)/"unreal-v1"
        self.config = dict(schema=1, cache=tmp.name)
        self.names = [f"box_{i:04}" for i in range(240)]
        self.pins = [api["DATA"]+"/"+n+"@"+"a"*40 for n in self.names]
        body = "\n".join(api["HF"]+"resolve/"+"a"*40+"/"+n+"/"+api["PKG"] for n in reversed(self.names))
        self.write("submissions/"+api["DATA"], body.encode())
        self.write("namespaces/nvidia.categories.json",
                   json.dumps([{"Industrial": [api["DATA"]+"/"+self.names[-1]]}]).encode())
        self.network = mock.Mock(side_effect=AssertionError("Unexpected network access"))
        guard = mock.patch.dict(api, download=self.network)
        guard.start()
        self.addCleanup(guard.stop)

    def write(self, rel, data):
        api["atomic"](self.folder/rel, data)

    def query(self, action, report=None, **fields):
        return run(dict(self.config, action=action, **fields), report)

    def test_index_includes_late_rows_without_package_io(self):
        with mock.patch.dict(api, inspect=mock.Mock(side_effect=AssertionError("package inspected"))):
            results = self.query("index")
            self.assertEqual(results["total"], len(self.names))
            self.assertEqual([x["pin"] for x in results["items"]], self.pins)
            self.assertEqual(set(results["items"][0]), {"pin", "name"})
            self.assertEqual(self.query("index", category="industrial")["items"][0]["pin"], self.pins[-1])
            self.assertEqual(self.query("index", favorites=self.pins[99:103])["total"], 4)
            self.assertEqual(self.query("index", query="not listed")["total"], 0)
            self.assertEqual(self.query("index", query="box_023")["total"], 10)
            self.network.assert_not_called()

    def test_early_completion_before_slow_first_card_and_stable_identity(self):
        ready = Event()
        states = []
        select = self.pins[191:198]

        def delayed(item, folder, license_filter):
            if item["pin"] == select[0]:
                if not ready.wait(4):
                    raise TimeoutError()
            return dict(item, allowed=True, license="CC-BY-4.0")

        def observe(update):
            states.append(update)
            ready.set()

        with mock.patch.dict(api, inspect=mock.Mock(side_effect=delayed)):
            result = self.query("previews", observe, pins=select)
            self.assertTrue(result["complete"])
            self.assertTrue(states and not states[0]["complete"])
            self.assertEqual(len(states[0]["items"]), 1)
            self.assertNotEqual(states[0]["items"][0]["pin"], select[0])
            self.assertTrue(all(r["allowed"] for r in result["items"]))
            self.assertCountEqual([r["pin"] for r in result["items"]], select)
            self.assertTrue(all(result["items"][:len(s["items"])] == s["items"] for s in states))
            self.assertEqual(api["inspect"].call_count, len(select))
            self.network.assert_not_called()

    def test_bad_requests_fail_before_inspection(self):
        with mock.patch.dict(api, inspect=mock.Mock()):
            for pins in (self.pins[:17], [], self.pins[:1]*2, [None], [{}], "not-a-list",
                         ["https://example.org/bad"], [self.pins[0][:-1]+"b"]):
                with self.subTest(pins=pins), self.assertRaises(Error):
                    self.query("previews", pins=pins)
            with self.assertRaises(Error):
                self.query("previews", pins=self.pins[:1], license_filter="CC-NC")
            api["inspect"].assert_not_called()
            self.network.assert_not_called()

    def test_one_error_does_not_consume_other_cards(self):
        def inspect(item, folder, license_filter):
            if item["pin"] == self.pins[0]:
                raise OSError("local path must not leak")
            return dict(item, allowed=True, license="CC0-1.0")
        with mock.patch.dict(api, inspect=inspect):
            result = self.query("previews", pins=self.pins[:3])
            index = {row["pin"]: row for row in result["items"]}
            self.assertEqual(index[self.pins[0]]["error"], "Metadata unavailable")
            self.assertFalse(index[self.pins[0]]["allowed"])
            self.assertTrue(index[self.pins[2]]["allowed"])
            self.assertTrue(result["complete"])

    def test_excluded_card_skips_image_and_models(self):
        pin = self.pins[133]
        key = "info/"+api["sha"](pin.encode())[:24]+"/"
        bom = json.dumps({"format_version":"1.0", "items":[
            {"relative_path": n, "size":128, "hash":{"sha256":"c"*64}}
            for n in ("asset.usdc", ".thumbs/root_thumbnail.png")]}).encode()
        pkg = {"format_version":"1.0", "license":"CC-BY-NC-4.0", "metadata":[
            {"name":api["BOM"], "hash":{"sha256":api["sha"](bom)}}], "package_id":"test"}
        self.write(key+api["PKG"], json.dumps(pkg).encode())
        self.write(key+".metadata/"+api["BOM"], bom)
        row = self.query("previews", pins=[pin], license_filter="Eligible")["items"][0]
        self.assertFalse(row["allowed"])
        self.assertEqual(row["size"], 128)
        self.assertNotIn("preview", row)
        self.network.assert_not_called()
        self.assertFalse((self.folder/"usd").exists())

    def test_usd_thumbnail_fallback_is_only_from_verified_thumbs_directory(self):
        preview = "simready_usd/.thumbs/256x256/sm_A.usda.png"
        default = "simready_usd/.thumbs/sm_A_thumbnail.png"
        other = "simready_usd/.thumbs/normal.png"
        oversized = "simready_usd/.thumbs/large.usdc.png"
        texture = "material/photo.usda.png"
        data = {"format_version":"1.0", "items":[
            {"relative_path": n, "size": 5*1024*1024 if n == oversized else 128,
             "hash":{"sha256":"d"*64}}
            for n in (preview, default, other, oversized, texture)]}
        files, images = api["parse_bom"](data)
        self.assertEqual(set(images), {default, preview})
        self.assertEqual(set(files), {texture})
