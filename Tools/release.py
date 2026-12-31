"""Prepare reproducible sources and optionally the exact tested UE 5.9.0 binary. No upload."""
import argparse
import hashlib
import io
import json
from pathlib import Path
import subprocess
import tempfile
import zipfile


BASE = Path(__file__).resolve().parents[1]
PLUGIN = "SimReadyBrowser"
VERSION = json.loads((BASE / PLUGIN / f"{PLUGIN}.uplugin").read_bytes())["VersionName"]
KIT = [
    "Build.cmd", "INSTALL.md", "LICENSE", "BINARY-TERMS.md", "CHANGELOG.md",
    "Tools/build.py", "Tools/package.py", "Tools/engine_install.py",
    "SimReadyBrowser/SimReadyBrowser.uplugin",
    "SimReadyBrowser/Config/FilterPlugin.ini",
    "SimReadyBrowser/Resources/SimReady.svg",
    "SimReadyBrowser/Resources/Icon128.png",
    "SimReadyBrowser/Resources/import_asset.py",
    "SimReadyBrowser/Resources/game_assets.py",
    "SimReadyBrowser/Resources/provider.py",
    "SimReadyBrowser/Source/SimReadyBrowser/Private/BrowserText.h",
    "SimReadyBrowser/Source/SimReadyBrowser/Private/BrowserGrid.h",
    "SimReadyBrowser/Source/SimReadyBrowser/Private/Provider.h",
    "SimReadyBrowser/Source/SimReadyBrowser/Private/SimReadyBrowser.cpp",
    "SimReadyBrowser/Source/SimReadyBrowser/Private/SimReadyBakingLibrary.h",
    "SimReadyBrowser/Source/SimReadyBrowser/Private/SimReadyBakingLibrary.cpp",
    "SimReadyBrowser/Source/SimReadyBrowser/SimReadyBrowser.Build.cs",
]


def tracked():
    if subprocess.check_output(["git", "status", "--porcelain"], cwd=BASE):
        raise RuntimeError("Use a clean checkout to build the full release.")
    paths = subprocess.check_output(["git", "ls-files", "-z"], cwd=BASE)
    names = paths.decode("utf-8").rstrip("\0").split("\0")
    if not set(KIT).issubset(names):
        raise RuntimeError("Missing build-kit sources in Git.")
    return names


def read(name):
    path = BASE / name
    if not path.is_file() or path.is_symlink() or not path.resolve().is_relative_to(BASE):
        raise ValueError("Expected regular project file: " + name)
    if name not in {".gitattributes", ".gitignore", "LICENSE", "Build.cmd", "SimReadyBrowser/Resources/SimReady.svg"}:
        if path.suffix not in {".py", ".cpp", ".h", ".cs", ".uplugin", ".ini", ".ps1", ".md", ".txt", ".png", ".json"}:
            raise ValueError("Unexpected release extension: " + name)
        if name.startswith(".") or any(part in path.relative_to(BASE).parts for part in (
                "Saved", "Intermediate", "Binaries", "DerivedDataCache", "dist", "__pycache__")):
            raise ValueError("Unexpected release path: " + name)
    data = path.read_bytes()
    if path.suffix != ".png":
        text = data.decode("utf-8")
        if any(drive + separator + "users" + separator in text.lower()
               for drive in ("c:", "d:", "e:") for separator in ("\\", "/")):
            raise ValueError("Private path in " + name)
        data = text.replace("\r\n", "\n").encode("utf-8")
        if path.suffix == ".cmd":
            data = data.replace(b"\n", b"\r\n")
    return data


def publish_zip(directory, suffix, files):
    target = directory / f"{PLUGIN}-{VERSION}-{suffix}.zip"
    with tempfile.TemporaryDirectory(dir=directory) as work:
        temporary = Path(work) / target.name
        with zipfile.ZipFile(temporary, "w") as z:
            for name in sorted(files):
                item = zipfile.ZipInfo("simready-asset-browser/" + name)
                item.create_system = 3
                item.external_attr = 0o100644 << 16
                z.writestr(item, read(name), compress_type=zipfile.ZIP_DEFLATED)
        with zipfile.ZipFile(temporary) as z:
            if z.testzip() or len(z.namelist()) != len(files):
                raise ValueError("ZIP verification failed")
            for name in files:
                if z.read("simready-asset-browser/" + name) != read(name):
                    raise ValueError("Source changed while packaging: " + name)
        if target.exists() and temporary.read_bytes() != target.read_bytes():
            raise FileExistsError("Select a new output directory: " + str(target))
        if not target.exists():
            temporary.rename(target)
    return hashlib.sha256(target.read_bytes()).hexdigest() + "  " + target.name


def validate_binary(blob):
    """Validate package provenance separately from the SHA-256 of the distribution."""
    root = PLUGIN + "/"
    dll = "UnrealEditor-SimReadyBrowser.dll"
    win = root + "Binaries/Win64/"
    docs = ["LICENSE", "CHANGELOG.md", "BINARY-TERMS.md", "INSTALL.md"]
    entries = {n: n for n in KIT if n.startswith((root + "Resources/", root + "Source/"))}
    entries.update({root + n: n for n in docs})
    plugin = root + PLUGIN + ".uplugin"
    names = set(entries) | {plugin, win+dll, win+"UnrealEditor.modules", win+"UnrealEditor.uclasses"}
    with zipfile.ZipFile(io.BytesIO(blob)) as z:
        if set(z.namelist()) != names or len(z.infolist()) != len(names) or z.comment:
            raise ValueError("Unexpected prebuilt archive entries")
        for item in z.infolist():
            if (not 0 < item.file_size < 16*1024*1024 or item.comment or item.extra or
                    item.flag_bits & 1 or ((item.external_attr >> 16) & 0o170000) not in (0, 0o100000)):
                raise ValueError("Unexpected archive metadata")
            body = z.read(item)
            if item.filename in entries:
                source = entries[item.filename]
                content = body if source.endswith(".png") else body.replace(b"\r\n", b"\n")
                if content != read(source):
                    raise ValueError("Prebuilt archive differs from checkout: " + item.filename)
            for marker in ("\\users\\", "/users/", "appdata\\", "-----begin private", "github_pat_", "ghp_"):
                if any(marker.encode(enc) in body.lower() for enc in ("ascii", "utf-16le")):
                    raise ValueError("Private data marker: " + item.filename)
        desc = json.loads(z.read(plugin))
        original = json.loads(read(plugin))
        for field in ("Version", "VersionName", "Modules", "Plugins", "SupportedTargetPlatforms", "CanContainContent"):
            if desc.get(field) != original[field]:
                raise ValueError("Unexpected descriptor field: " + field)
        if (desc.get("Installed") is not True or desc.get("EnabledByDefault", False) is not False or
                desc.get("EngineVersion") != "5.9.0" or [m["Type"] for m in desc["Modules"]] != ["Editor"]):
            raise ValueError("Expected a disabled-by-default, installed editor plug-in")
        modules = json.loads(z.read(win+"UnrealEditor.modules"))
        classes = json.loads(z.read(win+"UnrealEditor.uclasses"))
        if (modules != {"BuildId": "61469031", "Modules": {PLUGIN: dll}} or
                classes.get("BuildId") != modules["BuildId"] or set(classes["Modules"]) != {PLUGIN} or
                classes["Modules"][PLUGIN]["Classes"] != ["SimReadyBakingLibrary"]):
            raise ValueError("Wrong UE 5.9.0 build or class manifest")
        data = z.read(win+dll)
        pos = int.from_bytes(data[60:64], "little")
        if (not data.startswith(b"MZ") or data[pos:pos+6] != b"PE\0\0\x64\x86" or
                not int.from_bytes(data[pos+22:pos+24], "little") & 0x2000):
            raise ValueError("Expected a Win64 DLL")


def publish_binary(directory, package, verified_hash):
    if not package.is_file() or package.is_symlink() or package.stat().st_size > 24*1024*1024:
        raise ValueError("Expected a local, tested plug-in package")
    blob = package.read_bytes()
    digest = hashlib.sha256(blob).hexdigest()
    if digest != verified_hash.lower():
        raise ValueError("The prebuilt ZIP must match the hash from the editor test")
    validate_binary(blob)
    dest = directory / f"{PLUGIN}-{VERSION}-UE5.9.0-Win64-Prebuilt.zip"
    if dest.exists():
        if dest.read_bytes() != blob:
            raise FileExistsError("Existing prebuilt package differs")
    else:
        with tempfile.TemporaryDirectory(dir=directory) as work:
            part = Path(work)/dest.name
            part.write_bytes(blob)
            part.rename(dest)
    return digest + "  " + dest.name


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output-dir", type=Path, default=BASE / "dist" / "public")
    parser.add_argument("--kit-only", action="store_true", help="Build a development kit without Git.")
    parser.add_argument("--install-zip", type=Path, help="Include the exact Win64 archive tested in the editor.")
    parser.add_argument("--tested-sha256", help="Installation SHA-256 printed by RunGridCheck.ps1.")
    args = parser.parse_args()
    if bool(args.install_zip) != bool(args.tested_sha256) or (args.kit_only and args.install_zip):
        parser.error("Use --install-zip and --tested-sha256 together with a clean full release")
    files = [] if args.kit_only else tracked()
    args.output_dir.mkdir(exist_ok=True, parents=True)
    checks = [publish_zip(args.output_dir, "UE5.9-Win64-BuildKit", KIT)]
    if files:
        checks.append(publish_zip(args.output_dir, "Source", files))
        if args.install_zip:
            checks.append(publish_binary(args.output_dir, args.install_zip, args.tested_sha256))
        sums = args.output_dir / "SHA256SUMS.txt"
        data = ("\n".join(sorted(checks, key=lambda x: x[66:])) + "\n").encode("ascii")
        if sums.exists() and sums.read_bytes() != data:
            raise FileExistsError("Existing checksums differ. Use a fresh output directory.")
        if not sums.exists():
            sums.write_bytes(data)
    print(*checks, sep="\n")


if __name__ == "__main__":
    main()
