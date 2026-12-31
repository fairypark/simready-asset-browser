"""Build a separate native Chaos actor from a verified single-body import.

No networking, no live level changes, no writes to the original asset folder's files.
The math helpers are also exercised outside UE.
"""
from pathlib import Path
import json
import math
import runpy


class NotSupported(ValueError):
    """The source needs a human decision. Never substitute demo physics values."""


def require(condition, message):
    if not condition:
        raise NotSupported(message)


def positive(v):
    return type(v) in (int, float) and math.isfinite(v) and v > 0


def xyz(v):
    return [float(x) for x in v]


def mass_properties(body, collider, meters, kg):
    """Use the enabled body's explicit mass first, else the single collider's."""
    require(positive(meters) and positive(kg), "Invalid USD units")
    require(all(p.get("mass") is None or p["mass"] == 0 or positive(p["mass"])
                for p in (body, collider)), "Invalid mass")
    which = "body" if positive(body.get("mass")) else "collider"
    src = body if which == "body" else collider
    require(positive(src.get("mass")), "No explicit mass on a single rigid body")
    mass = kg * src["mass"]
    require(0.001 <= mass <= 1e6, "Mass outside supported range")
    require(src.get("center") is not None and src.get("inertia") is not None, "Missing mass frame")
    require(len(src["inertia"]) == len(src["center"]) == 3, "Invalid mass frame")
    require(all(math.isfinite(v) for v in src["center"]), "Invalid center")
    require(src.get("aligned") is True, "Rotated inertia frame")
    # UE's Z-up conversion reflects the USD Y axis. Diagonal moments are unchanged by reflection.
    scale = meters * 100.0
    center = [v * scale * sign for v, sign in zip(src["center"], (1, -1, 1))]
    moments = [v * kg * scale * scale for v in src["inertia"]]
    require(all(positive(v) for v in moments) and 2 * max(moments) < sum(moments),
            "Invalid principal moments")
    return dict(mass_kg=mass, center_cm=center, inertia_kg_cm2=moments, mass_source=which)


def surface_properties(dynamic, static, restitution, density, meters, kg):
    require(all(type(v) in (float, int) and math.isfinite(v) and 0 <= v <= 10
                for v in (dynamic, static)), "Invalid friction")
    require(type(restitution) in (float, int) and 0 <= restitution <= 1, "Invalid restitution")
    require(positive(density) and positive(meters) and positive(kg), "Invalid material density")
    density_g_cm3 = density * kg / meters**3 / 1000
    require(0.0001 <= density_g_cm3 <= 100, "Out-of-range material density")
    return dict(friction=dynamic, static_friction=static, restitution=restitution,
                density_g_cm3=density_g_cm3)


def covered_sides(norm, counts, indices):
    """Require a face covering the middle of each side, including the lid."""
    covered, offset = set(), 0
    for count in counts:
        face = indices[offset:offset+count]
        offset += count
        for axis in range(3):
            side = (axis, norm[face[0]][axis] > 0)
            if side in covered:
                continue
            sign = 1 if side[1] else -1
            if any(sign * norm[i][axis] < 0.85 for i in face):
                continue
            # The winding number around the projected centre also handles concave faces.
            winding = 0
            u, v = (axis+1) % 3, (axis+2) % 3
            a = norm[face[-1]]
            for i in face:
                b = norm[i]
                cross = a[u]*b[v] - a[v]*b[u]
                if a[v] <= 0 < b[v] and cross > 0:
                    winding += 1
                elif b[v] <= 0 < a[v] and cross < 0:
                    winding -= 1
                a = b
            if winding:
                covered.add(side)
        if len(covered) == 6:
            return True
    return False


def proxy(points, counts, indices, center, size):
    """Only accept box-like surfaces and Z-aligned hollow cylinders, in local cm."""
    require(8 <= len(points) <= 250000 and len(indices) <= 1500000 and
            sum(counts) == len(indices) and counts and min(counts) >= 3 and
            min(indices) >= 0 and max(indices) < len(points), "Unsupported mesh topology")
    require(all(math.isfinite(x) and 0.3 <= x <= 20000 for x in size), "Unsupported dimensions")
    half = [x / 2 for x in size]
    rel = [tuple(p[i] - center[i] for i in range(3)) for p in points]
    norm = [tuple(p[i] / half[i] for i in range(3)) for p in rel]
    require(all(math.isfinite(v) and abs(v) < 1.02 for p in norm for v in p),
            "Mesh geometry differs from visible bounds")
    corners = {tuple(x >= 0 for x in p) for p in norm if min(map(abs, p)) > 0.85}
    if len(corners) == 8 and sum(max(map(abs, p)) > 0.92 for p in norm) >= 0.9 * len(norm):
        require(covered_sides(norm, counts, indices), "Box has an open or unsupported face")
        return dict(kind="box", shapes=1, inner_radius_cm=0.0)
    require(abs(half[0] - half[1]) < 0.01 * half[0], "Not a supported box or annulus")
    inner = min(math.hypot(x, y) for x, y, z in rel)
    require(0.15 * half[0] <= inner <= half[0] - 0.15, "No usable bore")
    for sign in (-1, 1):
        for r in (inner, half[0]):
            bands = {int((math.atan2(y, x) + math.pi) * 12 / math.tau) % 12 for x, y, z in rel
                     if abs(math.hypot(x, y) - r) < half[0]*0.05 and z*sign > half[2]*0.80}
            require(len(bands) == 12, "Incomplete ring surface")
    # Reject caps and faces crossing the axis, including caps with no central vertex.
    offset = 0
    for count in counts:
        ids = indices[offset:offset+count]
        offset += count
        x0, y0, _ = rel[ids[0]]
        radius = math.hypot(x0, y0)
        require(all((x0 * rel[i][0] + y0 * rel[i][1]) / radius > inner*0.92 for i in ids),
                "Surface crosses the bore")
    return dict(kind="annulus_z", shapes=24, inner_radius_cm=inner)


def usd_profile(root, audit):
    from pxr import Usd, UsdGeom, UsdPhysics, UsdShade
    stage = Usd.Stage.Open(str(root))
    require(stage and not stage.GetCompositionErrors() and audit["up"] == "Z", "Requires a composed Z-up USD")
    meters = UsdGeom.GetStageMetersPerUnit(stage)
    kg = UsdPhysics.GetStageKilogramsPerUnit(stage)
    prims = list(stage.Traverse(Usd.TraverseInstanceProxies()))
    bodies = [p for p in prims if p.HasAPI(UsdPhysics.RigidBodyAPI)]
    colliders = [p for p in prims if p.HasAPI(UsdPhysics.CollisionAPI)]
    require(len(bodies) == len(colliders) == audit["meshes"] == 1 and not any(
        p.IsA(UsdPhysics.Joint) or p.HasAPI(UsdPhysics.ArticulationRootAPI) for p in prims),
        "Only one unconstrained rigid body and one collider are supported")
    rigid, mesh = bodies[0], colliders[0]
    require(mesh.IsA(UsdGeom.Mesh) and mesh.GetPath().HasPrefix(rigid.GetPath()), "Unsupported collider")
    def prop(p, name):
        attr = p.GetAttribute("physics:" + name)
        require(not attr or not attr.ValueMightBeTimeVarying(), "Animated physics property")
        return attr.Get() if attr else None
    require(prop(rigid, "rigidBodyEnabled") and not prop(rigid, "kinematicEnabled")
            and prop(mesh, "collisionEnabled") and not prop(rigid, "startsAsleep"),
            "Disabled, sleeping or kinematic body")
    require(not any(any(prop(rigid, v) or ()) for v in ("velocity", "angularVelocity")),
            "Nonzero initial velocity")
    for prim in (mesh, rigid):
        xf = UsdGeom.Xformable(prim).ComputeLocalToWorldTransform(Usd.TimeCode.Default())
        require(all(abs(xf[r][c] - float(r == c)) < 1e-6 for r in range(4) for c in range(4)),
                "Transformed mass frame")
        while prim and not prim.IsPseudoRoot():
            geom = UsdGeom.Xformable(prim)
            require(not geom or not geom.TransformMightBeTimeVarying(), "Animated transform")
            prim = prim.GetParent()

    def mass_data(prim):
        if not prim.HasAPI(UsdPhysics.MassAPI):
            return {}
        axes = prop(prim, "principalAxes")
        return dict(mass=prop(prim, "mass"), center=prop(prim, "centerOfMass"),
                    inertia=prop(prim, "diagonalInertia"),
                    aligned=axes is not None and abs(abs(axes.GetReal())-1) < 1e-5 and
                    axes.GetImaginary().GetLength() < 1e-5)
    plan = mass_properties(mass_data(rigid), mass_data(mesh), meters, kg)
    physical, rel = UsdShade.MaterialBindingAPI(mesh).ComputeBoundMaterial("physics")
    require(physical and physical.GetPrim().HasAPI(UsdPhysics.MaterialAPI) and rel and
            str(rel.GetName()).endswith(":physics"), "Missing explicit physical material binding")
    material = physical.GetPrim()
    require(not any(p.IsA(UsdGeom.Subset) and p.GetPath().HasPrefix(mesh.GetPath()) and
                    p.GetRelationship("material:binding:physics") for p in prims),
            "Multiple physical material assignments")
    fields = ("dynamicFriction", "staticFriction", "restitution", "density")
    require(all(material.GetAttribute("physics:"+n).HasAuthoredValueOpinion() for n in fields),
            "Missing authored surface properties")
    plan["surface"] = surface_properties(*(prop(material, name) for name in fields), meters, kg)
    g = UsdGeom.Mesh(mesh)
    require(not any(attr.ValueMightBeTimeVarying() for attr in
                    (g.GetPointsAttr(), g.GetFaceVertexCountsAttr(), g.GetFaceVertexIndicesAttr())),
            "Animated geometry")
    require(not g.GetHoleIndicesAttr().Get(), "Mesh contains hidden faces")
    pts = g.GetPointsAttr().Get()
    require(pts and len(pts) <= 250000, "No supported points")
    plan["proxy"] = proxy([(v[0]*100*meters, -v[1]*100*meters, v[2]*100*meters) for v in pts],
                          list(g.GetFaceVertexCountsAttr().Get()), list(g.GetFaceVertexIndicesAttr().Get()),
                          [audit["center_cm"][0], -audit["center_cm"][1], audit["center_cm"][2]],
                          audit["size_cm"])
    plan.update(schema=1, source_m_per_unit=meters, source_kg_per_unit=kg, body=str(rigid.GetPath()),
                collider=str(mesh.GetPath()), source_collision=str(prop(mesh, "approximation")),
                binding=str(material.GetPath()))
    return plan


def texture_set(ue, mesh, prefix, audit, assets):
    """Limit the portable material translation to a verifiable opaque PBR graph."""
    bounds = mesh.get_bounds()
    size = xyz((bounds.box_extent.x*2, bounds.box_extent.y*2, bounds.box_extent.z*2))
    center = (bounds.origin.x, bounds.origin.y, bounds.origin.z)
    expected = (audit["center_cm"][0], -audit["center_cm"][1], audit["center_cm"][2])
    require(all(abs(x-y) < 0.01 for x, y in zip(size + list(center), audit["size_cm"] + list(expected))),
            "Mesh frame differs from USD")
    slots = mesh.get_editor_property("static_materials")
    mat = mesh.get_material(0) if slots else None
    require(isinstance(mat, ue.MaterialInstanceConstant) and mat.get_path_name() in assets and
            all(mesh.get_material(i) == mat for i in range(len(slots))), "Requires one shared material")
    parent = mat.get_editor_property("parent")
    require(parent and parent.get_path_name() in (
                "/USDCore/Materials/UsdPreviewSurface.UsdPreviewSurface",
                "/USDCore/Materials/UsdPreviewSurfaceTwoSided.UsdPreviewSurfaceTwoSided"),
            "Unsupported material parent")
    lib = ue.MaterialEditingLibrary
    scalar = lambda k: lib.get_material_instance_scalar_parameter_value(mat, k)
    vector = lambda k: lib.get_material_instance_vector_parameter_value(mat, k)
    texture = lambda k: lib.get_material_instance_texture_parameter_value(mat, k + "Texture")
    def matches(key, expected):
        color = vector(key)
        return all(abs(v-target) < 1e-5 for v, target in zip((color.r, color.g, color.b, color.a), expected))

    for name in ("BaseColor", "Normal", "Metallic", "Roughness"):
        require(scalar("Use"+name+"Texture") == 1 and scalar(name+"UVIndex") == 0 and
                scalar(name+"Rotation") == 0 and matches(name+"ScaleTranslation", (1,1,0,0)),
                "Unsupported UV transform or missing texture")
    require(scalar("Opacity") == 1 and all(scalar(k) == 0 for k in ("UseOpacityTexture",
        "UseVertexColorForBaseColor", "UseWorldSpaceNormals", "UseAmbientOcclusionTexture",
        "UseEmissiveColorTexture", "UseRefractionTexture")) and
        matches("EmissiveColor", (0,0,0)) and matches("MetallicTextureComponent", (0,0,1,0)) and
        matches("RoughnessTextureComponent", (0,1,0,0)) and texture("Roughness") == texture("Metallic"),
        "Unsupported shading model or texture packing")
    maps = [texture(n) for n in ("BaseColor", "Normal", "Metallic")]
    require(all(isinstance(t, ue.Texture2D) and t.get_path_name().startswith(prefix+"/") and
                t.get_path_name() in assets for t in maps) and len(set(t.get_path_name() for t in maps)) == 3,
            "Missing or shared external texture")
    require(maps[0].get_editor_property("srgb") and not maps[2].get_editor_property("srgb") and
            maps[1].get_editor_property("compression_settings") == ue.TextureCompressionSettings.TC_NORMALMAP,
            "Unexpected normal map or color space")
    return maps, "TwoSided" in parent.get_name()


def native_material(ue, material, maps, double_sided):
    lib, prop = ue.MaterialEditingLibrary, ue.MaterialProperty
    material.set_editor_property("two_sided", double_sided)
    for index, tex in enumerate(maps):
        sample = lib.create_material_expression(material, ue.MaterialExpressionTextureSample,
                                                -480, (index-1)*270)
        sample.set_editor_property("texture", tex)
        sampler = ("COLOR", "NORMAL", "MASKS" if tex.get_editor_property("compression_settings")
                   == ue.TextureCompressionSettings.TC_MASKS else "LINEAR_COLOR")[index]
        sample.set_editor_property("sampler_type", getattr(ue.MaterialSamplerType, "SAMPLERTYPE_"+sampler))
        links = ([("RGB",prop.MP_BASE_COLOR)], [("RGB",prop.MP_NORMAL)],
                 [("B",prop.MP_METALLIC), ("G",prop.MP_ROUGHNESS)])[index]
        for channel, output in links:
            require(lib.connect_material_property(sample, channel, output), "Cannot connect PBR sample")
    lib.recompile_material(material)


def build(result, destination):
    import unreal as ue
    static = runpy.run_path(str(Path(__file__).with_name("import_asset.py")))
    info, home = static["verified"](result, destination)
    disk = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_content_dir())) / destination[6:]
    require(all(not x.is_symlink() and not x.is_junction() for x in (disk, disk.parent, disk/"Attribution.json")),
            "Invalid project folder")
    original = json.loads((disk/"Attribution.json").read_bytes())
    require(all(info[k] == original[k] for k in ("pin","license","source","root","files","bom_sha256")),
            "Source and imported version differ")
    require(len(original["meshes"]) == 1, "Requires a single static mesh")
    library, tools = ue.EditorAssetLibrary, ue.AssetToolsHelpers.get_asset_tools()
    target = destination + "/GameReady"
    out = disk / "GameReady"
    require(not out.exists() and not out.is_symlink() and not out.is_junction() and
            not library.does_directory_exist(target),
            "GameReady folder already exists. No files were replaced.")
    source = original["meshes"][0]
    require(source.startswith(destination+"/") and source in original["assets"] and ".." not in source,
            "Invalid original mesh")
    mesh = library.load_asset(source)
    require(isinstance(mesh, ue.StaticMesh) and mesh.get_path_name() == source, "Moved or missing mesh")
    plan = usd_profile(home / info["root"], info["audit"])
    maps, two_sided = texture_set(ue, mesh, destination, info["audit"], original["assets"])
    stem = destination.rsplit("/",1)[-1][:-25]
    def create(prefix, cls, factory):
        obj = tools.create_asset(prefix + "_" + stem, target, cls, factory)
        require(obj, "Could not create " + prefix)
        return obj

    def duplicate(name, obj):
        copy = tools.duplicate_asset(name, target, obj)
        require(copy and copy != obj and copy.get_path_name().startswith(target+"/"), "Could not duplicate asset")
        require(ue.SimReadyBakingLibrary.strip_usd_user_data(copy) >= 0, "Cannot isolate USD metadata")
        return copy

    native_maps = [duplicate("T_"+stem+"_"+kind, tex)
                   for kind, tex in zip(("BaseColor", "Normal", "ORM"), maps)]
    mat = create("M", ue.Material, ue.MaterialFactoryNew())
    native_material(ue, mat, native_maps, two_sided)
    pm_factory = ue.PhysicalMaterialFactoryNew()
    pm_factory.set_editor_property("physical_material_class", ue.PhysicalMaterial)
    surface = create("PM", ue.PhysicalMaterial, pm_factory)
    for key, value in plan["surface"].items():
        surface.set_editor_property("density" if key == "density_g_cm3" else key, value)
    static_mesh = duplicate("SM_"+stem, mesh)
    for i in range(len(static_mesh.get_editor_property("static_materials"))):
        static_mesh.set_material(i, mat)
    factory = ue.BlueprintFactory()
    factory.set_editor_property("parent_class", ue.StaticMeshActor)
    bp = create("BP", ue.Blueprint, factory)
    require(ue.SimReadyBakingLibrary.configure_body(
        static_mesh, surface, bp, plan["mass_kg"], ue.Vector(*plan["center_cm"]),
        ue.Vector(*plan["inertia_kg_cm2"]), plan["proxy"]["inner_radius_cm"]),
        "Could not verify the mass, center and inertia in a preview scene")
    native = native_maps + [mat, surface, static_mesh, bp]
    plan["solver"] = dict(ccd=True, iterations=([16, 12, 1] if plan["proxy"]["shapes"] > 1 else None))
    for obj in native:
        require(library.save_loaded_asset(obj, only_if_is_dirty=False), "Could not save "+obj.get_name())
    info.update(assets=[a.get_path_name() for a in native], meshes=[static_mesh.get_path_name()],
                blueprint=bp.get_path_name(), physics=plan, origin_mesh=source,
                changes="USD to UE static mesh, native PBR material and Chaos actor. Approximate "
                        + plan["proxy"]["kind"] + " collision. Review simulation and appearance.")
    with (out / "Attribution.json").open("x", encoding="utf-8") as stream:
        json.dump(info, stream, indent=2, allow_nan=False)
    ue.log("SR_GAME_READY "+json.dumps(plan))
    return info


def execute(response, destination):
    import unreal as ue
    try:
        return build(json.loads(Path(response).read_bytes()), destination)
    except NotSupported as error:
        ue.log_warning("SimReady game assets: " + str(error))
        return None
