"""Build an install ZIP using the caller's UE 5.9.0 installation, without opening a project."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import uuid


def main():
    source = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-Engine", type=Path, default=Path(sys.executable).parents[5])
    parser.add_argument("-OutputDirectory", type=Path, default=source / "dist")
    parser.add_argument("-InstallEngine", action="store_true",
                        help="Also install the verified result in this engine. Never edit a project.")
    args = parser.parse_args()
    engine = args.Engine.resolve()
    descriptor = source / "SimReadyBrowser/SimReadyBrowser.uplugin"
    uat = engine / "Build/BatchFiles/RunUAT.bat"
    python = engine / "Binaries/ThirdParty/Python3/3.13/Win64/python.exe"
    version_file = engine / "Build/Build.version"
    for file in (descriptor, uat, python, version_file,
                 engine / "Plugins/Importers/USDImporter/USDImporter.uplugin",
                 engine / "Plugins/Experimental/PythonScriptPlugin/PythonScriptPlugin.uplugin"):
        if not file.is_file():
            parser.error(f"Missing {file}. Check -Engine and the UE 5.9 installation.")
    version = json.loads(version_file.read_bytes())
    if [version[k] for k in ("MajorVersion", "MinorVersion", "PatchVersion")] != [5, 9, 0]:
        parser.error("This kit targets UE 5.9.0 Win64.")
    name = json.loads(descriptor.read_bytes())["VersionName"]
    output = args.OutputDirectory.resolve()
    target = output / f"SimReadyBrowser-{name}-UE5.9-Win64.zip"
    if target.exists():
        parser.error(f"ZIP exists. Choose a new -OutputDirectory to keep both copies. {target}")
    # BuildPlugin cleans -Package. Never use the user's output folder as that workspace.
    build = Path(tempfile.gettempdir()) / ("SRB-" + uuid.uuid4().hex[:12])
    if build.exists():
        parser.error("Temporary build path collision. Please retry.")
    if any(c in str(p) for p in (build, descriptor, uat) for c in '&%|<>^"!\r\n'):
        parser.error("Use a simple path for the build kit, TEMP folder and engine.")
    print(f"Building SimReadyBrowser {name} for UE 5.9.0 Win64 (CL {version['Changelist']})", flush=True)
    result = subprocess.run([str(uat), "BuildPlugin", f"-Plugin={descriptor}", f"-Package={build}",
                             "-TargetPlatforms=Win64", "-NoTargetPlatforms", "-NoP4", "-UTF8Output"])
    if result.returncode:
        parser.error("BuildPlugin failed. Check the C++ toolchain, SDK and AutomationTool log.")
    package = [str(python), "-I", "-B", "-X", "utf8", str(source / "Tools/package.py"),
               str(build), "--output-dir", str(output)]
    if args.InstallEngine:
        package += ["--install-engine", str(engine)]
    result = subprocess.run(package)
    if result.returncode or not target.is_file():
        if args.InstallEngine and target.is_file():
            parser.error("The ZIP is ready. Shared installation was not confirmed. Check INSTALL.md.")
        parser.error("Failed to verify the install package.")
    print(f"Install ZIP: {target}")
    print(f"BuildPlugin output: {build}")


if __name__ == "__main__":
    main()
