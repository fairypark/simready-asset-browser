"""Disposable project only. Log placement, Undo and Redo, capture the first placement."""
import unreal as ue
import time
from pathlib import Path

state = {"last": -1, "time": 0, "capture": None, "done": False, "camera": False}


def observe(_):
    if time.monotonic() < state["time"]:
        return
    state["time"] = time.monotonic() + 0.5
    if not state["camera"]:
        # Only the camera in the disposable lab moves.
        view = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
        cam = ue.Vector(-360, -245, 125) if "SRBox" in ue.SystemLibrary.get_command_line() else ue.Vector(-230, -180, 22.52)
        view.set_level_viewport_camera_info(cam, ue.Rotator(roll=0, pitch=-30, yaw=28))
        state["camera"] = True
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem).get_all_level_actors()
    found = []
    for actor in actors:
        if isinstance(actor, ue.StaticMeshActor):
            mesh = actor.static_mesh_component.static_mesh
            if mesh and mesh.get_path_name().startswith("/Game/SimReady/"):
                found.append(actor)
    if len(found) != state["last"]:
        state["last"] = len(found)
        ue.log("SR_TEST actor_count=" + str(len(found)))
        for actor in found:
            comp = actor.static_mesh_component
            mesh = comp.static_mesh
            ue.log(f"SR_TEST actor={actor.get_actor_label()} bounds={actor.get_actor_bounds(False)} pivot={actor.get_actor_location()} scale={actor.get_actor_scale3d()}")
            sim = comp.is_simulating_physics()
            measured = comp.get_mass() if sim else "n/a"
            ue.log(f"SR_TEST collision={comp.get_collision_enabled()} mass_kg={measured} simulate={sim}")
            for i in range(comp.get_num_materials()):
                mat = comp.get_material(i)
                if mat:
                    ue.log(f"SR_TEST slot={i} material={mat.get_path_name()}")
                    if not isinstance(mat, ue.MaterialInstanceConstant):
                        continue  # Native graph maps are verified in the cooked game.
                    params = ue.MaterialEditingLibrary.get_texture_parameter_names(mat)
                    for param in params:
                        tex = ue.MaterialEditingLibrary.get_material_instance_texture_parameter_value(mat, param)
                        if tex and tex.get_path_name().startswith("/Game/SimReady/"):
                            ue.log(f"SR_TEST {param}={tex.get_name()} {tex.blueprint_get_size_x()}x{tex.blueprint_get_size_y()}")
        if found and not state["done"]:
            state["capture"] = time.monotonic()+5
    if found and state["capture"] and time.monotonic() > state["capture"]:
        state["done"] = True
        state["capture"] = None
        ue.AutomationLibrary.take_high_res_screenshot(1600, 900, "SR59Placement.png")


if ue.Paths.get_base_filename(ue.Paths.get_project_file_path()).startswith("SR59UI"):
    if "SRWatchDrag" in ue.SystemLibrary.get_command_line():
        level = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
        if ue.EditorAssetLibrary.does_asset_exist("/Game/DragLab"):
            assert level.load_level("/Game/DragLab")
        else:
            assert level.new_level_from_template("/Game/DragLab", "/Engine/Maps/Templates/Template_Default")
        ue.log("SR_TEST map=/Game/DragLab")
    handle = ue.register_slate_post_tick_callback(observe)
