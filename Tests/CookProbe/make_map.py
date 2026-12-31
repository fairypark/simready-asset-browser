"""Create a fresh drop test map from two already imported examples. Editor only."""
from pathlib import Path
import json
import unreal as ue


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def main():
    root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
    require(root.name.startswith("SRPlay") and (root / "SRProbe.uproject").exists(), "Disposable project only")
    require(not (root / "Content/SRProbeMap.umap").exists(), "Use a new scratch map")
    level = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    require(level.new_level("/Game/SRProbeMap"), "Could not create a blank test map")
    floor = actors.spawn_actor_from_object(ue.load_asset("/Engine/BasicShapes/Cube"), ue.Vector(0, 0, -10))
    floor.set_actor_scale3d(ue.Vector(60, 60, 0.2))
    floor.set_actor_label("Test floor Z=0")
    for intensity, yaw, pitch in ((3.6, 36, -58), (1.3, -137, -30)):
        light = actors.spawn_actor_from_class(
            ue.DirectionalLight, ue.Vector(0, 0, 450), ue.Rotator(roll=0, pitch=pitch, yaw=yaw))
        lc = light.get_component_by_class(ue.DirectionalLightComponent)
        lc.set_mobility(ue.ComponentMobility.MOVABLE)
        lc.set_intensity(intensity)
        if intensity < 2:
            lc.set_cast_shadows(False)
    actors.spawn_actor_from_class(ue.PlayerStart, ue.Vector(-450, -450, 100))
    results = []
    registry = ue.AssetRegistryHelpers.get_asset_registry()
    registry.wait_for_completion()
    deps = ue.AssetRegistryDependencyOptions(include_hard_package_references=True, include_soft_package_references=True)
    for credit in sorted((root / "Content/SimReady").rglob("Attribution.json")):
        doc = json.loads(credit.read_bytes())
        tape = "tape_clear_a01@" in doc["pin"]
        kind = "Tape" if tape else "Box"
        location = ue.Vector(0, -53 if tape else 27, 90)
        obj = doc.get("blueprint", doc["meshes"][0])
        source = ue.load_asset(obj)
        require(source, "Missing drop test asset")
        actor = actors.spawn_actor_from_object(source, location)
        require(actor is not None, "Could not place " + kind)
        actor.set_actor_label("SR_" + kind)
        actor.set_editor_property("tags", [ue.Name("SR_" + kind)])
        comp = actor.get_component_by_class(ue.StaticMeshComponent)
        mesh = comp.static_mesh
        require(mesh and comp, "Missing static mesh")
        packages = {}
        for item in doc["assets"]:
            pkg = item.split(".")[0]
            packages[pkg] = sorted(str(x) for x in registry.get_dependencies(pkg, deps) or [])
        entry = dict(pin=doc["pin"], placed=actor.get_class().get_path_name(), mesh=mesh.get_path_name(),
                     simulate=comp.get_editor_property("body_instance").get_editor_property("simulate_physics"),
                     packages=packages)
        results.append(entry)
        ue.log(f"SR_SCENE {kind} mesh={mesh.get_name()} sim={entry['simulate']} source={obj}")
    require(len(results) == 2, "Missing sample")
    require(level.save_current_level(), "Cannot save map")
    (root / "Reports/Map.json").write_text(json.dumps(results, indent=2), encoding="utf8")
    ue.log("SR_SCENE PASS")


main()
