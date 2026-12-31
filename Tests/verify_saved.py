"""Inspect saved test assets without SimReadyBrowser or its raw cache. Run inside UE."""
import hashlib
import json
from pathlib import Path
import unreal as ue


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def xyz(v):
    return [round(component, 6) for component in (v.x, v.y, v.z)]


def inspect(receipt):
    doc = json.loads(receipt.read_bytes())
    asset, revision = doc["pin"].split("@")
    name = asset.rsplit("/", 1)[-1]
    require(name in {"box_cardboard_a01", "tape_clear_a01"}, "Unexpected sample")
    require(revision == "653d91e182011f357cf1644013cc94ddf194d349", "Unexpected sample version")
    key = hashlib.sha256(doc["pin"].encode()).hexdigest()[:24]
    require(receipt.parent.name == name + "_" + key and doc["schema"] == 1, "Unknown receipt")
    require(doc["license"] == "CC-BY-4.0" and doc["notice"], "Missing credit")
    require(len(doc["files"]) == 24 and doc["audit"]["layers"] == 15, "Unexpected source inventory")
    require(len(doc["assets"]) == 6 and len(doc["meshes"]) == 1, "Unexpected saved asset count")
    assets = {}
    for path in doc["assets"]:
        require(path.startswith("/Game/SimReady/" + receipt.parent.name + "/"), "Unexpected project path")
        obj = ue.load_asset(path)
        require(obj and obj.get_path_name() == path, "Missing asset or redirector")
        assets[path] = obj
    mesh = assets[doc["meshes"][0]]
    require(isinstance(mesh, ue.StaticMesh), "No static mesh")
    mats = [a for a in assets.values() if isinstance(a, ue.MaterialInstanceConstant)]
    textures = [a for a in assets.values() if isinstance(a, ue.Texture2D)]
    require(len(mats) == 2 and len(textures) == 3, "Material or texture count changed")
    parents = []
    for material in mats:
        parent = material.get_editor_property("parent")
        require(parent is not None, "Material parent missing: " + material.get_name())
        parents.append(parent.get_path_name())
    bounds = mesh.get_bounds()
    size = xyz(bounds.box_extent * 2.0)
    center = xyz(bounds.origin)
    require(all(abs(a-b) < 0.001 for a, b in zip(size, doc["audit"]["size_cm"])), "Unexpected scale")
    require(abs(center[2] - size[2] / 2.0) < 0.001, "Unexpected pivot")
    editor = ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem)
    slots = []
    for i in range(len(mesh.get_editor_property("static_materials"))):
        material = mesh.get_material(i)
        require(material in mats, "Material reference missing")
        bound = {}
        for param in ue.MaterialEditingLibrary.get_texture_parameter_names(material):
            tex = ue.MaterialEditingLibrary.get_material_instance_texture_parameter_value(material, param)
            if tex and tex in textures:
                bound[str(param)] = [tex.get_name(), tex.blueprint_get_size_x(), tex.blueprint_get_size_y()]
        require(set(bound) >= {"MetallicTexture", "RoughnessTexture", "NormalTexture", "BaseColorTexture"},
                "Expected material maps not connected")
        require(len({entry[0] for entry in bound.values()}) == 3, "Expected three texture objects")
        slots.append(dict(material=material.get_name(), textures=bound))
    require(slots, "No material slots")
    return dict(pin=doc["pin"], size_cm=size, center_cm=center, parents=parents, slots=slots,
                lod_count=editor.get_lod_count(mesh),
                simple_shapes=editor.get_simple_collision_count(mesh),
                convex_shapes=editor.get_convex_collision_count(mesh),
                trace=str(editor.get_collision_complexity(mesh)))


def main():
    base = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
    require(base.name.startswith("SR59Offline"), "Only run from VerifySaved.ps1")
    receipts = sorted((base / "Content/SimReady").glob("*/Attribution.json"))
    require(1 <= len(receipts) <= 2, "Missing test receipts")
    reports = [inspect(path) for path in receipts]
    (base / "Saved/check-saved.json").write_text(json.dumps(reports, indent=2) + "\n", encoding="utf-8")
    ue.log(f"SR_SAVED PASS packages={len(reports)}")


main()
