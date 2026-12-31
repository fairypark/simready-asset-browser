"""Use an existing Browser receipt to test a NEW disposable Advisor-layout cache."""
from pathlib import Path
import json
import tempfile
import shutil
import sys
import importlib.util

spec = importlib.util.spec_from_file_location("provider",Path(__file__).resolve().parents[1]/"SimReadyBrowser/Resources/provider.py")
p = importlib.util.module_from_spec(spec)
spec.loader.exec_module(p)

receipt = Path(sys.argv[1])
data = json.loads(receipt.read_bytes())
pin = data["pin"]
key, commit = pin.split("@")
assert key.startswith(p.DATA + "/") and p.re.fullmatch("[0-9a-f]{40}",commit)
with tempfile.TemporaryDirectory(prefix="sr-check-") as d:
    folder = p.local(Path(d), "assets/" + p.DATA + "/" + commit + "/" + key.split("/")[-1])
    for name, values in data["files"].items():
        file = p.local(folder,name)
        file.parent.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(p.local(receipt.parent,name),file)

    def snapshot():
        return {f.relative_to(folder).as_posix():(p.sha(f.read_bytes()),f.stat().st_mtime_ns)
                for f in folder.rglob("*") if f.is_file()}

    before = snapshot()
    res = p.run(dict(cache=d, schema=1, action="fetch", pin=pin),lambda notice:None)
    assert snapshot()==before
    assert res["copies"]==len(before) and res["fetched"]==0
    print("Advisor layout, read-only, verified",len(before),"files, payload requests",res["fetched"])
    broken = Path(res["receipt"]).parent / data["root"]
    broken.write_bytes(b"bad")
    retry = p.run(dict(cache=d, schema=1, action="fetch", pin=pin),lambda notice:None)
    assert snapshot()==before and retry["copies"] == 1 and retry["fetched"] == 0
    print("Corrupt private file restored, remaining files reused",retry["reused"])
