"""Validate real output from RunCookCheck.ps1. No engine or network needed for rechecks."""
import argparse
import json
import math
from pathlib import Path
import re
import struct


# Direct readings from the two pinned USD layers. Keep these test oracles out
# of production; the importer must derive the values from the selected source.
REVISION = "653d91e182011f357cf1644013cc94ddf194d349"
AUTHORED = {
    "tape": ("tape_clear_a01", "a2dd5f9cfcdc00033b54c8755411f8e91d574f70e06fe27352cfcd1b6b1bdfb0",
             "body", 0.02432269975543022, [-0.000028680002, -0.000073743206, 0.025121322],
             [0.000025818614, 0.000025818379, 0.000042467338]),
    "box": ("box_cardboard_a01", "2e84f1414884ec776cb8fa67021688b87c1ab79a3b0083ce5eba3abb3679fecc",
            "collider", 0.9999663233757019, [-0.001272527, -0.0013029841, 0.275276],
            [0.061976083, 0.07076783, 0.0603648]),
}


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def log(path):
    data = path.read_bytes()
    return data.decode("utf-16" if data.startswith((b"\xff\xfe", b"\xfe\xff")) else "utf-8-sig", "replace")


def records(text, key):
    return [dict(pair.split("=", 1) for pair in line.split() if "=" in pair)
            for line in re.findall(r"(?m)(?:^|LogTemp: Display: )SR_" + re.escape(key) + r" (.*)", text)]


def one(text, key):
    rows = records(text, key)
    require(len(rows) == 1, "Expected one " + key)
    return rows[0]


def near(a, b, label, rel=0, absolute=1e-5):
    require(math.isclose(float(a), float(b), rel_tol=rel, abs_tol=absolute), f"{label}: {a} vs {b}")


def check_source(kind, doc, static):
    name, digest, origin, kg, center, moments = AUTHORED[kind]
    require(doc["pin"] == f"nvidia/simready-assets/{name}@{REVISION}" and
            doc["bom_sha256"] == digest and doc["license"] == "CC-BY-4.0", "Review the new sample revision")
    if static:
        require(doc["usd_tags_removed"] == 6, "Expected all six USD user-data entries to be detached")
        return
    p = doc["physics"]
    require(p["source_m_per_unit"] == p["source_kg_per_unit"] == 1 and p["mass_source"] == origin
            and p["source_collision"] == "sdf", "Wrong USD units or mass source")
    near(p["mass_kg"], kg, "Original kg", absolute=1e-8)
    for v, expected, sign in zip(p["center_cm"], center, [1,-1,1]):
        near(v, expected*sign*100, "USD centre", absolute=1e-5)
    for v, expected in zip(p["inertia_kg_cm2"], moments):
        near(v, expected*10000, "USD inertia", rel=1e-6)
    for key, value in zip(("static_friction","friction","restitution","density_g_cm3"), (0.7,0.7,0.4,0.689)):
        near(p["surface"][key], value, key)


def inspect_body(text, kind, doc, static, rate, impulse, slide):
    info = one(text, "INFO " + kind)
    mats = records(text, "MATERIAL " + kind)
    require(info["mesh"] == doc["meshes"][0], "Unexpected mesh")
    require(info["sim"] == info["movable"] == str(int(not static)), "Unexpected motion mode")
    require(len(mats) == (2 if kind == "tape" else 1), "Wrong material slot count")
    for item in mats:
        require(item["textures"] == "3" and len(set(item["maps"].split(","))) == 3, "Missing maps")
        require(item["parent"].startswith("/USDCore/Materials/UsdPreviewSurface" if static else
                                          info["mesh"].rsplit("/", 1)[0]+"/M_"), "Missing PBR material")
    require(info["centerHit"] == str(int(kind == "box")) and info["edgeHit"] == "1", "Collision trace")
    motion = [{k: float(v) for k, v in row.items()} for row in records(text, "MOTION " + kind)]
    require(len(motion) >= (2 if impulse else rate*2), "Insufficient motion data")
    require(all(all(math.isfinite(v) for v in row.values()) for row in motion), "Non-finite motion")
    for row in motion:
        near(row["dt"], 1/rate, "Timestep", absolute=1e-6)
    first, last = motion[0], motion[-1]
    near(first["z"], 90, "Initial height", absolute=0.1)
    report = dict(runtime=info, materials=mats)
    if static:
        require(info["complexAsSimple"] == "1" and all(abs(f["z"]-90) < 0.001 for f in motion),
                "Static asset moved")
        return report
    p = doc["physics"]
    require(info["gravity"] == "1" and info["complexAsSimple"] == "0", "No dynamic collision")
    require(info["pm"].startswith("PM_") and int(info["shapes"]) == p["proxy"]["shapes"] ==
            (24 if kind == "tape" else 1), "Wrong collision or physical material")
    near(info["mass"], p["mass_kg"], "kg", rel=0.001, absolute=1e-7)
    for field, authored, rel, tolerance in (("com","center_cm",0,0.002),
                                            ("inertia","inertia_kg_cm2",0.01,1e-6)):
        values = info[field].split(",")
        require(len(values) == len(p[authored]) == 3, "Incomplete " + field)
        for v, expected in zip(values, p[authored]):
            near(v, expected, field, rel=rel, absolute=tolerance)
    for field, name in (("friction","friction"),("static","static_friction"),
                        ("restitution","restitution"),("density","density_g_cm3")):
        near(info[field], p["surface"][name], name)
    report["solver"] = one(text, "SOLVER " + kind)
    settings = report["solver"]
    require(settings["ccd"] == "1" and [int(settings[k]) for k in ("position", "velocity", "projection")] ==
            (p["solver"]["iterations"] or [-1, -1, -1]), "Solver settings lost")
    if impulse:
        response = one(text, "IMPULSE " + kind)
        vx = float(response["Jx"]) / p["mass_kg"]
        wz = float(response["Lz"]) / p["inertia_kg_cm2"][2]
        near(response["vx"], vx, "J/m", rel=0.01, absolute=1e-6)
        near(response["wz"], wz, "L/I", rel=0.01, absolute=1e-6)
        return dict(response=response, expected_vx=vx, expected_wz=wz)
    if slide:
        start = one(text, "SLIDE " + kind)
        rows = [f for f in motion if 181 < f["frame"] < 215 and f["vx"] > 10]
        require(len(rows) >= 3 and rows[0]["vx"] > 65 and abs(last["vx"]) < 0.1,
                "Sliding response not observed")
        dt = (rows[-1]["frame"]-rows[0]["frame"])/rate
        deceleration = (rows[0]["vx"]-rows[-1]["vx"])/dt
        g = abs(float(one(text,"GAME")["gravity"]))
        distance = last["x"]-float(start["startX"])
        require(3 < distance < 12 and 0.45 < deceleration/g < 0.95 and last["up"] > 0.999,
                "Unexpected sliding distance or deceleration")
        return dict(distance_cm=round(distance, 6), effective_deceleration_g=round(deceleration/g,6),
                    first=rows[0], last=rows[-1], final=last)
    drift = math.hypot(last["x"]-first["x"], last["y"]-first["y"])
    min_v = min(f["vz"] for f in motion)
    max_v = max(f["vz"] for f in motion)
    require(last["frame"]/rate >= 5 and min_v < -300 and 50 < max_v < 240, "Drop/bounce failed")
    # Sample only the free flight before first contact. Game ticks straddle
    # the collision, so the velocity ratio isn't the material restitution.
    falling = [f for f in motion if f["z"] > 35 and f["vz"] < -1]
    require(len(falling) >= 5, "Insufficient free-fall samples")
    elapsed = (falling[-1]["frame"]-falling[0]["frame"])/rate
    require(elapsed > 0, "Invalid sample order")
    acceleration = (falling[-1]["vz"]-falling[0]["vz"])/elapsed
    gravity = float(one(text, "GAME")["gravity"])
    near(gravity, -980, "Test world gravity")
    near(acceleration, gravity, "Measured free fall", rel=0.01)
    first_up = next(i for i, f in enumerate(motion) if f["vz"] > 50)
    require(first_up and -300 > motion[first_up-1]["vz"] and motion[first_up]["z"] < 8,
            "No ground impact before rebound")
    rebound = max(f["z"] for f in motion[first_up:])
    require(5 < rebound < 20, "Unexpected rebound height")
    require(all(abs(f["minZ"]) <= 0.1 and f["up"] >= 0.999 and abs(f["spin"]) < 0.01
                and max(abs(f[k]) for k in ("vx","vy","vz")) < 0.1 for f in motion[-4:]),
            kind + " did not settle flat")
    require(drift <= 1, f"{kind} drift {drift:.4f} cm")
    report.update(drift_cm=round(drift, 6), min_vz=min_v, max_vz=max_v, final=last,
                  fall_accel_cm_s2=round(acceleration, 5), rebound_cm=rebound,
                  sampled_speed_ratio=round(max_v / -min_v, 6))
    return report


def validate(project, static, d3d12, cook_only=False):
    reports = project / "Reports"
    config = "Development" if cook_only else "Shipping"
    receipt = "SRProbe.target" if cook_only else "SRProbe-Win64-Shipping.target"
    target = json.loads((project / "Binaries/Win64" / receipt).read_bytes())
    require((target["TargetName"], target["Platform"], target["Configuration"], target["TargetType"]) ==
            ("SRProbe", "Win64", config, "Game"), "Wrong game receipt")
    require(not {"UdpMessaging", "TcpMessaging", "SimReadyBrowser", "PythonScriptPlugin", "USDImporter"} &
            set(target["BuildPlugins"]), "Unexpected plugin in target")
    if cook_only:
        require(not any(reports.glob("*/metrics.txt")) and not any(reports.glob("*/network.json")),
                "A cook-only test must not run a game")
    deps = (reports/"Map.json").read_text(encoding="utf8")
    cook = log(reports/"cook.log")
    require("SR_SCENE PASS" in log(reports/"map.log") and "Result: Succeeded" in log(reports/"build.log"),
            "Missing test map or build")
    require("BUILD SUCCESSFUL" in cook and "Packages Remain 0" in cook and "Error:" not in cook,
            "Cook did not complete cleanly")
    require("Failed to find script package" not in cook, "Unresolved cook dependency")
    drop = project / "Drop/Windows"
    files = [p for p in drop.rglob("*") if p.is_file()]
    require(all(any(p.suffix == ext and p.stat().st_size for p in files) for ext in (".utoc",".ucas",".pak")),
            "Missing IoStore/Pak output")
    require(not any(p.suffix.lower() in {".usd",".usda",".usdc",".usdz",".mdl",".py",".pdb"} or
                    "simreadybrowser" in p.name.lower() for p in files), "Unexpected staged file")
    if not static:
        require(not (project/"Plugins").exists() and not re.search(r"USD|SimReadyBrowser|PythonScriptPlugin", deps),
                "GameReady has an editor/USD dependency")
        for row in json.loads(deps):
            for name, links in row["packages"].items():
                require("/GameReady/" in name and all(s.startswith(("/Engine/", "/Script/")) or
                        s.startswith(name.rsplit("/",1)[0]+"/") for s in links), "External reference")
    docs = {}
    for record in (project/"Content/SimReady").rglob("Attribution.json"):
        doc = json.loads(record.read_bytes())
        key = doc["pin"].split("/")[-1].split("_")[0]
        require(key not in docs and len(doc["assets"]) == (6 if static else 7), "Wrong asset count")
        check_source(key, doc, static)
        docs[key] = doc
    require(set(docs) == {"box","tape"}, "Expected both samples")
    scenarios = ["d3d11-60"]
    if not static:
        scenarios.extend(["d3d11-30","d3d11-120","impulse","slide"])
    if d3d12:
        scenarios.append("d3d12-60")
    if cook_only:
        scenarios = []
        print("PASS Development cook only (not launched)")
    substeps = "bSubstepping=True" in (project/"Config/DefaultEngine.ini").read_text()
    results = dict(static=static, shipping=not cook_only, substeps=substeps, staged_files=len(files),
                   configuration=config, build_plugins=target["BuildPlugins"], scenarios={})
    for case in scenarios:
        path = reports / case
        text = log(path/"metrics.txt")
        network = json.loads((path/"network.json").read_bytes())
        require(network["exit_code"] == 0 and network["samples"] >= 3 and network["max_non_loopback"] == 0,
                case + " network check failed")
        impulse = case == "impulse"
        slide = case == "slide"
        rate = 60 if impulse or slide else int(case.split("-")[1])
        rhi = "D3D12" if case.startswith("d3d12") else "D3D11"
        require(not re.search(r"Error:|Fatal error|Failed to find script package|Missing import", text),
                case + " game errors")
        game, end = one(text,"GAME"), one(text,"END")
        require(game["shipping"] == "1" and game["trace"] == "0" and game["rhi"].upper() == rhi, "Wrong game target")
        require(game["cooked"] == "1" and game["map"] == "SRProbeMap" and end["specimens"] == "2"
                and int(end["frames"]) == (6 if impulse else math.floor(335*rate/60+0.5)),
                "Game did not finish the map")
        for plugin in ("SimReadyBrowser","SRBrowserCheck","USDImporter","USDCore","USDClasses","USDUtilities",
                       "UnrealUSDWrapper","USDStage","PythonScriptPlugin","UnrealEd"):
            require(one(text,"PLUGIN " + plugin)["module"] == "0", plugin + " module loaded")
        for name in ("UdpMessaging","TcpMessaging"):
            adapter = one(text,"PLUGIN " + name)
            require(adapter["enabled"] == adapter["module"] == "0", "Unexpected network adapter " + name)
        if not impulse and not slide:
            for name in ("overview","box","tape"):
                data = (path/(name+".png")).read_bytes()
                require(len(data)>10000 and data[:8] == b"\x89PNG\r\n\x1a\n" and
                        struct.unpack(">II", data[16:24]) == (1280,720), "Missing game screenshot")
        results["scenarios"][case] = {k: inspect_body(text,k,d,static,rate,impulse,slide) for k,d in docs.items()}
        results["scenarios"][case]["network"] = network
        print("PASS Shipping", case)
    (reports/"Results.json").write_text(json.dumps(results, indent=2, allow_nan=False)+"\n", encoding="utf8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project", type=Path)
    parser.add_argument("--static", action="store_true")
    parser.add_argument("--d3d12", action="store_true")
    parser.add_argument("--cook-only", action="store_true")
    args = parser.parse_args()
    require(re.fullmatch(r"SRPlay[a-f0-9]{8}", args.project.name), "Only inspect disposable test projects")
    validate(args.project, args.static, args.d3d12, args.cook_only)
