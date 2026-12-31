"""Package only reviewed plugin files from a Win64 BuildPlugin output."""
from pathlib import Path
import argparse
import hashlib
import json
import os
import runpy
import tempfile
import zipfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("build", type=Path)
parser.add_argument("--output-dir", type=Path)
parser.add_argument("--install-engine", type=Path)
args = parser.parse_args()
base = Path(__file__).resolve().parents[1]
built = args.build
version = json.loads((built / "SimReadyBrowser.uplugin").read_bytes())
original = json.loads((base / "SimReadyBrowser/SimReadyBrowser.uplugin").read_bytes())
if version.get("EngineVersion") != "5.9.0" or not version.get("Installed"):
    raise ValueError("Expected an installed UE 5.9.0 plugin")
for key in ("Version", "VersionName", "Modules", "Plugins", "SupportedTargetPlatforms"):
    if version[key] != original[key]:
        raise ValueError("Rebuild after editing the descriptor: " + key)
if [m["Type"] for m in version["Modules"]] != ["Editor"]:
    raise ValueError("Only the editor module may be packaged")
target = (args.output_dir or base / "dist") / f"SimReadyBrowser-{version['VersionName']}-UE5.9-Win64.zip"
target.parent.mkdir(exist_ok=True, parents=True)
if target.exists():
    raise FileExistsError("Select a new output directory: " + str(target))
paths = [
    "SimReadyBrowser.uplugin",
    "Resources/SimReady.svg",
    "Resources/Icon128.png",
    "Resources/provider.py",
    "Resources/import_asset.py",
    "Resources/game_assets.py",
    "Source/SimReadyBrowser/SimReadyBrowser.Build.cs",
    "Source/SimReadyBrowser/Private/Provider.h",
    "Source/SimReadyBrowser/Private/BrowserText.h",
    "Source/SimReadyBrowser/Private/BrowserGrid.h",
    "Source/SimReadyBrowser/Private/SimReadyBrowser.cpp",
    "Source/SimReadyBrowser/Private/SimReadyBakingLibrary.h",
    "Source/SimReadyBrowser/Private/SimReadyBakingLibrary.cpp",
    "Binaries/Win64/UnrealEditor-SimReadyBrowser.dll",
    "Binaries/Win64/UnrealEditor.modules",
    "Binaries/Win64/UnrealEditor.uclasses",
]
entries = {name: (built / name).read_bytes() for name in paths}
manifest = json.loads(entries["Binaries/Win64/UnrealEditor.modules"])
if manifest["Modules"] != {"SimReadyBrowser": "UnrealEditor-SimReadyBrowser.dll"}:
    raise ValueError("Unexpected module manifest")
for name in ("LICENSE", "CHANGELOG.md", "INSTALL.md", "BINARY-TERMS.md"):
    entries[name] = (base / name).read_bytes()
for name, data in entries.items():
    if not data:
        raise ValueError("Empty package file: " + name)
    if name.startswith(("Resources/", "Source/")) and data != (base / "SimReadyBrowser" / name).read_bytes():
        raise ValueError("Rebuild after editing: " + name)
    for word in ("\\users\\", "/users/", "appdata\\", "-----begin private", "github_pat_", "ghp_"):
        if any(word.encode(enc) in data.lower() for enc in ("ascii", "utf-16le")):
            raise ValueError("Private data marker in " + name)
    print(name)
with tempfile.NamedTemporaryFile(dir=target.parent, delete=False, suffix=".part") as stream:
    partial = Path(stream.name)
try:
    with zipfile.ZipFile(partial, "w", zipfile.ZIP_DEFLATED) as archive:
        for name, data in entries.items():
            archive.writestr("SimReadyBrowser/" + name, data)
    with zipfile.ZipFile(partial) as z:
        if z.testzip() or any(z.read("SimReadyBrowser/" + n) != data for n, data in entries.items()):
            raise ValueError("ZIP verification failed")
    # Win64 rename never replaces a concurrently published ZIP.
    os.rename(partial, target)
finally:
    partial.unlink(missing_ok=True)
print(target.name, hashlib.sha256(target.read_bytes()).hexdigest())
if args.install_engine:
    install = runpy.run_path(str(base/"Tools/engine_install.py"))["install"]
    try:
        print("Shared engine plugin:", install(args.install_engine, entries))
        print("Enable SimReady Asset Browser in each desired project. No project was edited.")
    except (OSError, ValueError, KeyError) as error:
        parser.error(f"Shared install failed: {error}. Existing files were not replaced. See INSTALL.md.")
