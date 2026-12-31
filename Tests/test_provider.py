import hashlib
import importlib.util
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import io

spec = importlib.util.spec_from_file_location("provider",Path(__file__).resolve().parents[1]/"SimReadyBrowser/Resources/provider.py")
p = importlib.util.module_from_spec(spec)
spec.loader.exec_module(p)


def bom(*names):
    return {"format_version":"1.0","items":[dict(relative_path=n, size=12, hash={"sha256":"a"*64}) for n in names]}


class CheckProvider(unittest.TestCase):
    def test_private_usage(self):
        with tempfile.TemporaryDirectory() as d, patch.object(p,"download") as net:
            base = Path(d)
            root = base/"unreal-v1"
            p.atomic(root/"info"/"a.png", b"1234")
            p.atomic(root/"usd"/"a.usd", b"567")
            shared = base/"assets"/"advisor.usd"
            p.atomic(shared, b"other")
            result = p.run(dict(schema=1, action="usage", cache=d), None)
            self.assertEqual(result,dict(folder=str(root),bytes=7,count=2))
            self.assertEqual(shared.read_bytes(),b"other")
            net.assert_not_called()

    def test_unsafe_names(self):
        for path in ["../a.usd", "C:/aa.usd", "a/./b", "/x", "a\\b", "LPT1.txt", "a.", "x:y", "a//b", "COM1", "a /x"]:
            with self.subTest(path=path), self.assertRaises(p.Error):
                p.safe(path)

    def test_bom(self):
        for doc in [bom("a.zip"), bom("payload.usdz"), bom("x.exe"), bom("a.usd","A.usd"),
                    bom("a.usd","../m.png"), dict(bom("a.usd"),format_version="2.0")]:
            with self.assertRaises(p.Error):
                p.parse_bom(doc)
        payload, preview = p.parse_bom(bom("a.usd",".thumbs/a_thumbnail.png","note.csv","a.png"))
        self.assertEqual(set(payload),{"a.usd","a.png"})
        self.assertEqual(len(preview),1)

    def test_untrusted_hosts(self):
        for url in ["http://huggingface.co/", "https://huggingface.co.example.org/", "https://example.org/", "file:///x"]:
            with self.assertRaises(p.Error):
                p.StrictRedirect().redirect_request(None,None,302,"",{},url)

    def test_license(self):
        for lic in ["CC-BY-NC-4.0",None,"MIT","Unknown"]:
            self.assertNotIn(lic,p.LICENSES)

    def test_schema(self):
        for version in (None,True,"1",2,1.0):
            with self.subTest(version=version), self.assertRaises(p.Error):
                p.run({"schema":version,"action":"search"},None)
        with patch.object(p,"catalog") as catalog, self.assertRaises(p.Error):
            p.run({"schema":1,"action":"unsupported"},None)
        catalog.assert_not_called()

    def test_incomplete_metadata_preserves_previous(self):
        with tempfile.TemporaryDirectory() as d, patch.object(p,"build_opener") as factory, patch.object(p.time,"sleep"):
            dest=Path(d)/"index"
            dest.write_bytes(b"previous")
            fragments=[]
            for body in (b"abc",b"",b"abc"):
                stream=io.BytesIO(body)
                stream.status=200
                stream.headers={"Content-Length":"15"}
                fragments.append(stream)
            factory.return_value.open.side_effect=fragments
            with self.assertRaises(p.Error):
                p.download(p.INDEX+"submissions/"+p.DATA,1024,dest)
            self.assertEqual(dest.read_bytes(),b"previous")
            self.assertEqual(factory.return_value.open.call_count,3)

    def test_restricted_or_malformed_metadata_never_fetches_usd(self):
        with tempfile.TemporaryDirectory() as d, patch.object(p,"download") as net:
            base=Path(d)
            key="0"*24
            home=base/"info"/key
            doc=p.json.dumps(bom("root.usd")).encode()
            p.atomic(home/".metadata"/p.BOM,doc)
            pkg=dict(format_version="1.0",metadata=[dict(name=p.BOM,hash=dict(sha256=p.sha(doc)))],package_id="test")
            meta=home/p.PKG
            for lic,author in (("CC-BY-NC-4.0","Author"),(None,"Author"),("CC-BY-4.0",["A"]),("CC-BY-4.0","A\nB")):
                p.atomic(meta,p.json.dumps(dict(pkg,license=lic,author=author)).encode())
                item=dict(source=p.HF+"resolve/"+"a"*40+"/box/"+p.PKG,key=key)
                with self.subTest(license=lic,author=author), self.assertRaises(p.Error):
                    p.inspect(item,base,acquire=True)
            self.assertTrue(all(call.args[2]==meta for call in net.call_args_list))
            self.assertFalse((base/"usd").exists())

    def test_invalid_range_never_appends(self):
        with tempfile.TemporaryDirectory() as d, patch.object(p,"build_opener") as factory:
            target=Path(d)/"root.usd"
            part=Path(d)/"root.usd.part"
            part.write_bytes(b"abc")
            reply=io.BytesIO(b"def")
            reply.status=206
            reply.headers={"Content-Range":"bytes 2-4/6"}
            factory.return_value.open.return_value=reply
            with self.assertRaises(p.Error):
                p.download(p.HF+"resolve/test",6,target,p.sha(b"abcdef"))
            self.assertEqual(part.read_bytes(),b"abc")
            self.assertFalse(target.exists())

    def test_page_and_category_no_payload(self):
        with tempfile.TemporaryDirectory() as d, patch.object(p,"inspect",side_effect=lambda i,_:i), patch.object(p,"download") as net:
            root = Path(d)/"unreal-v1"
            dataset = root/"submissions"/p.DATA
            entries = [p.HF+"resolve/"+"a"*40+f"/box_{i:02d}/"+p.PKG for i in range(11)]
            p.atomic(dataset,"\n".join(entries).encode())
            p.atomic(root/"namespaces/nvidia.categories.json",p.json.dumps([{"Industrial":[p.DATA+"/box_01"]}]).encode())
            req=dict(schema=1,action="search",cache=d,query="box")
            a=p.run(req,None)
            b=p.run(dict(req,page=1),None)
            cat=p.run(dict(req,category="Industrial"),None)
            self.assertEqual([len(r["items"]) for r in (a,b,cat)],[8,3,1])
            self.assertEqual(cat["items"][0]["name"],"box_01")
            self.assertTrue(a["more"])
            self.assertFalse(b["more"])
            net.assert_not_called()
            with self.assertRaises(p.Error):
                p.run(dict(req,action="fetch",pin="unlisted"),None)

    def test_interrupted_transfer(self):
        with tempfile.TemporaryDirectory() as d, patch.object(p,"build_opener") as factory:
            dest=Path(d)/"root.usd"
            stream=unittest.mock.MagicMock(status=200)
            stream.__enter__.return_value=stream
            stream.read.side_effect=[b"abc",KeyboardInterrupt()]
            factory.return_value.open.return_value=stream
            with self.assertRaises(KeyboardInterrupt):
                p.download(p.HF+"resolve/test",6,dest,"a"*64)
            self.assertFalse(dest.exists())
            self.assertEqual((Path(d)/"root.usd.part").read_bytes(),b"abc")

    def test_range_and_atomic(self):
        with tempfile.TemporaryDirectory() as d, patch.object(p,"build_opener") as factory:
            f = Path(d)/"mesh.usdc"
            f.write_bytes(b"previous")
            part = Path(d)/"mesh.usdc.part"
            part.write_bytes(b"abc")
            reply=io.BytesIO(b"def")
            reply.status=206
            reply.headers={"Content-Range":"bytes 3-5/6"}
            factory.return_value.open.return_value=reply
            p.download(p.HF+"resolve/test",6,f,hashlib.sha256(b"abcdef").hexdigest())
            self.assertEqual(factory.return_value.open.call_args.args[0].headers["Range"],"bytes=3-")
            self.assertEqual(f.read_bytes(),b"abcdef")
            self.assertFalse(part.exists())
            bad=io.BytesIO(b"too much")
            bad.status=200
            factory.return_value.open.return_value=bad
            with self.assertRaises(p.Error):
                p.download(p.HF+"resolve/test",6,f,"a"*64)
            self.assertEqual(f.read_bytes(),b"abcdef")


if __name__ == "__main__":
    unittest.main()
