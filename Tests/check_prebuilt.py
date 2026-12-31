"""Exercise release guards against an actual locally built ZIP, without loading its DLL."""
import argparse
import hashlib
import io
import json
from pathlib import Path
import runpy
import tempfile
import zipfile

release = runpy.run_path(str(Path(__file__).resolve().parents[1] / "Tools/release.py"))
validate = release["validate_binary"]


def reject(label, action):
    try:
        action()
    except ValueError:
        print("REJECT", label)
        return
    raise AssertionError("Accepted " + label)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("package", type=Path)
    args = parser.parse_args()
    blob = args.package.read_bytes()
    validate(blob)
    digest = hashlib.sha256(blob).hexdigest()
    print("PASS", digest, "Win64 editor ZIP")
    with zipfile.ZipFile(io.BytesIO(blob)) as source:
        members = {n: source.read(n) for n in source.namelist()}

    def changed(label, name, replacement):
        output = io.BytesIO()
        patched = dict(members)
        patched["SimReadyBrowser/" + name] = replacement
        with zipfile.ZipFile(output, "w") as z:
            for path, data in patched.items():
                z.writestr(path, data)
        reject(label, lambda: validate(output.getvalue()))

    win = "Binaries/Win64/UnrealEditor"
    module = json.loads(members["SimReadyBrowser/" + win + ".modules"])
    module["BuildId"] = "mismatch"
    changed("different engine", win + ".modules", json.dumps(module))
    changed("non-DLL", win + "-SimReadyBrowser.dll", b"not executable")
    changed("different source", "Resources/provider.py", b"# changed\n")
    changed("different toolbar icon", "Resources/SimReady.svg", b"<svg/>")
    changed("different plugin icon", "Resources/Icon128.png", b"not a PNG")
    changed("extra debug file", win + "-SimReadyBrowser.pdb", b"unused")
    changed("escaping path", "../unexpected", b"unused")
    plugin = json.loads(members["SimReadyBrowser/SimReadyBrowser.uplugin"])
    plugin["EnabledByDefault"] = True
    changed("unrequested activation", "SimReadyBrowser.uplugin", json.dumps(plugin))
    with tempfile.TemporaryDirectory() as tmp:
        dest = Path(tmp)
        mismatch = ("1" if digest[0] == "0" else "0") + digest[1:]
        reject("untested digest", lambda: release["publish_binary"](dest, args.package, mismatch))
        if list(dest.iterdir()):
            raise AssertionError("Unexpected file after rejection")
        release["publish_binary"](dest, args.package, digest)
        [output] = dest.iterdir()
        if output.read_bytes() != blob:
            raise AssertionError("Modified package")
        print("PASS byte-identical publication")


if __name__ == "__main__":
    main()
