"""Runs on the editor thread inside Unreal, with no network access."""
from pathlib import Path
import hashlib
import json
import re
import unreal

USD = {".usd", ".usda", ".usdc"}


def check(value, reason):
    if not value:
        raise RuntimeError(reason)


def audit(home, files, root):
    from pxr import Sdf, Usd, UsdGeom
    import posixpath
    layers = []
    for n in files:
        if Path(n).suffix.lower() not in USD:
            continue
        layer = Sdf.Layer.FindOrOpen(str(home / n))
        check(layer, "Unreadable USD layer")
        text = layer.ExportToString()
        check("@@@" not in text and "@" + chr(96) not in text, "Unsupported USD expression")
        refs = set(layer.GetExternalReferences()) | set(re.findall(r"@([^@\r\n]+)@", text))
        for ref in refs:
            resolved = posixpath.normpath(posixpath.join(posixpath.dirname(n), ref))
            check(not ref.startswith("/") and "\\" not in ref and ":" not in ref and "`" not in ref and
                  resolved in files, "Unlisted USD dependency in " + n)
        layers.append(layer)
    stage = Usd.Stage.Open(str(home / root))
    check(stage and not stage.GetCompositionErrors(), "USD composition failed")
    unit = UsdGeom.GetStageMetersPerUnit(stage)
    bbox = UsdGeom.BBoxCache(Usd.TimeCode.Default(), ["default","render"]).ComputeWorldBound(
        stage.GetPseudoRoot()).ComputeAlignedBox()
    check(not bbox.IsEmpty(), "Empty visible bounds")
    prims = list(stage.Traverse(Usd.TraverseInstanceProxies()))
    return dict(unit_m=unit, up=UsdGeom.GetStageUpAxis(stage),
                size_cm=list(bbox.GetSize() * (100*unit)), center_cm=list(bbox.GetMidpoint() * (100*unit)),
                layers=len(layers), meshes=sum(p.IsA(UsdGeom.Mesh) for p in prims),
                shaders=sorted({str(p.GetAttribute("info:id").Get()) for p in prims if p.GetTypeName()=="Shader"}),
                physics=[dict(path=str(p.GetPath()), schemas=p.GetAppliedSchemas(),
                              mass=str(p.GetAttribute("physics:mass").Get()))
                         for p in prims if "Physics" in str(p.GetAppliedSchemas())][:32])


def verified(result, destination):
    receipt = Path(result["receipt"])
    info = json.loads(receipt.read_bytes())
    home = receipt.parent
    check(home.name == hashlib.sha256(result["pin"].encode()).hexdigest()[:24] and
          destination.endswith("_"+home.name), "Pin does not match destination")
    check(info["pin"] == result["pin"] and info["schema"] == 1, "Source mismatch")
    asset = info["pin"].split("@", 1)[0].rsplit("/", 1)[-1]
    stem = re.sub("[^a-zA-Z0-9]", "_", asset[:30])
    check(destination == "/Game/SimReady/" + stem + "_" + home.name, "Unexpected project path")
    check(info["license"] in {"CC-BY-4.0", "CC0-1.0"}, "License excluded")
    check(info["root"] in info["files"] and Path(info["root"]).suffix.lower() in USD, "Invalid USD root")
    for name, (size, digest) in info["files"].items():
        path = home / name
        check(not Path(name).anchor and ":" not in name, "Absolute path")
        check(".." not in Path(name).parts and path.resolve().is_relative_to(home.resolve()) and path.stat().st_size == size and
              hashlib.sha256(path.read_bytes()).hexdigest() == digest, "USD cache changed")
    info["audit"] = audit(home, info["files"], info["root"])
    return info, home


def convert(result, destination):
    info, home = verified(result, destination)
    unreal.log("SimReady USD " + json.dumps(info["audit"]))
    check(re.fullmatch(r"/Game/SimReady/[a-zA-Z0-9_]+", destination), "Invalid destination")
    disk = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())) / destination[6:]
    library = unreal.EditorAssetLibrary
    check(not disk.exists() and not library.does_directory_exist(destination),
          "Destination occupied. Check existing assets in Content Browser.")
    options = unreal.UsdStageImportOptions()
    for name, value in dict(import_actors=False, import_geometry=True, import_materials=True,
                            import_level_sequences=False, import_skeletal_animations=False,
                            use_existing_asset_cache=False, override_stage_options=False,
                            render_context_to_import="", prim_path_folder_structure=False,
                            existing_asset_policy=unreal.ReplaceAssetPolicy.IGNORE).items():
        options.set_editor_property(name, value)
    task = unreal.AssetImportTask()
    task.filename = str(home / info["root"])
    task.destination_path = destination
    task.automated = True
    task.replace_existing = False
    task.save = False  # Strip USD-only user data before the first on-disk save.
    task.options = options
    task.factory = unreal.UsdStageAssetImportFactory()
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    assets = library.list_assets(destination, recursive=True)
    check(assets, "USD Importer returned no assets")
    meshes = []
    removed = 0
    for name in assets:
        obj = library.load_asset(name)
        if isinstance(obj, unreal.StaticMesh):
            meshes.append(name)
        if not obj:
            raise RuntimeError("Cannot load imported asset")
        if isinstance(obj, (unreal.StaticMesh, unreal.Texture2D, unreal.MaterialInstanceConstant)):
            # The editor-only USD classes otherwise survive in cooked exports.
            count = unreal.SimReadyBakingLibrary.strip_usd_user_data(obj)
            check(count >= 0, "Expected a newly imported object")
            removed += count
    check(meshes, "No static mesh created")
    check(library.save_directory(destination, only_if_is_dirty=True, recursive=True), "Save failed")
    info.update(assets=list(assets), meshes=meshes, usd_tags_removed=removed)
    unreal.log(f"SimReady static import removed {removed} USD user-data entries")
    disk.mkdir(parents=True, exist_ok=True)
    with (disk / "Attribution.json").open("x", encoding="utf-8") as file:
        json.dump(info, file, indent=2)
    unreal.log("SimReady imported " + json.dumps(list(assets)))


def execute(response, destination):
    data = json.loads(Path(response).read_bytes())
    convert(data, destination)
