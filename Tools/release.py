"""Create reproducible source-only GitHub release assets. Does not upload anything."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import zipfile


BASE = Path(__file__).resolve().parents[1]
PLUGIN = "SimReadyBrowser"
VERSION = json.loads((BASE / PLUGIN / f"{PLUGIN}.uplugin").read_bytes())["VersionName"]
KIT = [
    "Build.cmd", "INSTALL.md", "LICENSE", "CHANGELOG.md",
    "Tools/build.py", "Tools/package.py", "Tools/engine_install.py",
    "SimReadyBrowser/SimReadyBrowser.uplugin",
    "SimReadyBrowser/Config/FilterPlugin.ini",
    "SimReadyBrowser/Resources/import_asset.py",
    "SimReadyBrowser/Resources/game_assets.py",
    "SimReadyBrowser/Resources/provider.py",
    "SimReadyBrowser/Source/SimReadyBrowser/Private/BrowserText.h",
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
    if name not in {".gitattributes", ".gitignore", "LICENSE", "Build.cmd"}:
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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output-dir", type=Path, default=BASE / "dist" / "public")
    parser.add_argument("--kit-only", action="store_true", help="Build a development kit without Git.")
    args = parser.parse_args()
    files = [] if args.kit_only else tracked()
    args.output_dir.mkdir(exist_ok=True, parents=True)
    checks = [publish_zip(args.output_dir, "UE5.9-Win64-BuildKit", KIT)]
    if files:
        checks.append(publish_zip(args.output_dir, "Source", files))
        sums = args.output_dir / "SHA256SUMS.txt"
        data = ("\n".join(sorted(checks, key=lambda x: x[66:])) + "\n").encode("ascii")
        if sums.exists() and sums.read_bytes() != data:
            raise FileExistsError("Existing checksums differ. Use a fresh output directory.")
        if not sums.exists():
            sums.write_bytes(data)
    print(*checks, sep="\n")


if __name__ == "__main__":
    main()
