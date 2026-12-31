"""Optional shared install of the in-memory files just checked by package.py.

The installer never unpacks user-supplied ZIPs, changes project descriptors or
replaces an existing plugin. It does not request elevation or change ACLs.
"""
import json
import os
from pathlib import Path
import tempfile


PLUGIN = "SimReadyBrowser"
DESCRIPTOR = PLUGIN + ".uplugin"


def link(path):
    return path.is_symlink() or getattr(path, "is_junction", lambda: False)()


def verify(root, files):
    if not root.is_dir() or link(root):
        raise ValueError("Unexpected installation directory")
    for name, content in files.items():
        path = root / name
        if (link(path) or not path.is_file() or path.resolve() != path or
                path.read_bytes() != content):
            raise ValueError("Installed content mismatch: " + name)


def install(engine, files):
    """Install only a just-built Win64 package into its matching engine."""
    if os.name != "nt":
        raise OSError("Only Win64 is supported")
    engine = Path(engine).resolve(strict=True)
    plugins = engine/"Plugins"
    parent = plugins/"Marketplace"
    target = parent/PLUGIN
    if not plugins.is_dir() or link(plugins) or link(parent) or link(target):
        raise ValueError("Unexpected engine plugin path")
    version = json.loads((engine/"Build/Build.version").read_bytes())
    editor = json.loads((engine/"Binaries/Win64/UnrealEditor.modules").read_bytes())
    built = json.loads(files["Binaries/Win64/UnrealEditor.modules"])
    descriptor = json.loads(files[DESCRIPTOR])
    if ([version[k] for k in ("MajorVersion","MinorVersion","PatchVersion")] != [5,9,0] or
            not editor.get("BuildId") or editor["BuildId"] != built["BuildId"] or
            built["Modules"] != {PLUGIN:"UnrealEditor-SimReadyBrowser.dll"} or
            descriptor.get("EngineVersion") != "5.9.0" or not descriptor.get("Installed") or
            # UE 5.9 BuildPlugin omits this flag. For engine plugins its
            # unspecified value is disabled, per FPlugin::IsEnabledByDefault.
            descriptor.get("EnabledByDefault", False) is not False or
            [m["Type"] for m in descriptor["Modules"]] != ["Editor"]):
        raise ValueError("Engine version, editor BuildId or plugin settings do not match")
    for name in files:
        if (not all(part.isascii() and part.replace("_","").replace("-","").replace(".","").isalnum()
                    for part in name.split("/")) or ".." in name):
            raise ValueError("Invalid package path")
    # Don't leave two versions for the engine to discover. Source project
    # copies are managed independently and must be checked by the project owner.
    def stop(error):
        raise error
    for root, dirs, names in os.walk(plugins, followlinks=False, onerror=stop):
        # Unreal stops discovering plugins under a descriptor.
        if any(n.casefold().endswith(".uplugin") for n in names):
            dirs.clear()
        else:
            dirs[:] = [d for d in dirs if not link(Path(root)/d)]
        if any(n.casefold() == DESCRIPTOR.casefold() for n in names):
            location = Path(root)
            if location != target:
                raise FileExistsError("Another copy exists: " + str(location))
    if target.exists():
        verify(target, files)
        return target
    parent.mkdir(exist_ok=True)
    if parent.resolve() != parent or link(parent):
        raise ValueError("Unexpected Marketplace path")
    with tempfile.TemporaryDirectory(dir=parent, prefix=".sr-install-") as work:
        stage = Path(work)/PLUGIN
        stage.mkdir()
        # Publish the descriptor last, after all its dependencies are present.
        for name in sorted(files, key=lambda n: n == DESCRIPTOR):
            path = stage/name
            path.parent.mkdir(parents=True, exist_ok=True)
            with path.open("xb") as stream:
                stream.write(files[name])
        verify(stage, files)
        if target.exists() or link(target):
            raise FileExistsError("Plugin appeared during installation")
        # Windows rename does not replace an existing directory.
        stage.rename(target)
    verify(target, files)
    return target
