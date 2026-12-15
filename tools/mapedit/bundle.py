"""Map bundle helpers for export_bundle.ps1 and apply_edits.ps1 (engine docs/map-bundle.md).

bundle.py meshes <level.t3d> <bundle dir> <map file> <commands.txt>
    Writes the SCCTEd command file that exports every static mesh the level references as ASE.
bundle.py manifest <bundle dir> <map> <map file> [--textures <extracted_textures dir>] [--material <name>]
    Copies the base textures of the exported meshes' materials and writes bundle.json with file hashes.
bundle.py apply <edits dir> <commands.txt> [--folder Remake] [--name <map file name>] [--after <t3d>] [--level <t3d>]
    Writes the SCCTEd command file that applies an edits bundle and saves a separate map file.
bundle.py actors <a.t3d> <b.t3d>
    Compares two levels' actor lists (class, name, placement, mesh) and prints the differences. Movers are matched
    by Tag, since the kept movers (keep_movers) are renamed by the paste.
"""

import argparse
import csv
import hashlib
import json
import re
import shutil
import sys
from pathlib import Path

ACTOR = re.compile(
    r"^Begin Actor Class=(\S+) Name=(\S+)\s*$(.*?)^End Actor", re.DOTALL | re.MULTILINE
)


def actors(t3d):
    text = Path(t3d).read_text(encoding="latin-1")
    out = []
    for cls, name, body in ACTOR.findall(text):
        props = {}
        for line in body.splitlines():
            line = line.strip()
            if "=" in line and not line.startswith(
                ("Begin", "End", "Vertex", "Origin", "Normal", "Texture")
            ):
                key, value = line.split("=", 1)
                props.setdefault(key.strip(), value.strip())
        out.append((cls, name, props))
    return out


def object_path(ref):
    m = re.match(r"\w+'(.*)'$", ref)
    return m.group(1) if m else ref.strip('"')


def file_name(path):
    return re.sub(r"[^A-Za-z0-9_.-]", "_", path) + ".ase"


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as stream:
        for chunk in iter(lambda: stream.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def cmd_meshes(args):
    bundle = Path(args.bundle).resolve()
    (bundle / "meshes").mkdir(parents=True, exist_ok=True)
    meshes = sorted(
        {
            object_path(p["StaticMesh"])
            for _, _, p in actors(args.t3d)
            if "StaticMesh" in p
        }
    )
    lines = [f"MAP LOAD FILE=..\\Data\\Maps\\{args.map_file}"]
    for mesh in meshes:
        lines.append(
            f'OBJ EXPORT TYPE=STATICMESH NAME="{mesh}" FILE="{bundle / "meshes" / file_name(mesh)}"'
        )
    lines.append("QUIT")
    Path(args.commands).write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"{len(meshes)} static meshes")


def cmd_manifest(args):
    bundle = Path(args.bundle).resolve()
    level = bundle / "level.t3d"
    refs = sorted(
        {object_path(p["StaticMesh"]) for _, _, p in actors(level) if "StaticMesh" in p}
    )
    meshes, missing = {}, []
    for mesh in refs:
        path = bundle / "meshes" / file_name(mesh)
        if path.exists() and path.stat().st_size > 0:
            meshes[mesh] = f"meshes/{path.name}"
        else:
            missing.append(mesh)
    # Material names and bitmaps as SCCTEd's exporter writes them
    materials = {}
    for rel in meshes.values():
        text = (bundle / rel).read_text(encoding="latin-1")
        for name, bitmap in re.findall(
            r'\*SUBMATERIAL\s+\d+\s*\{\s*\*MATERIAL_NAME\s+"([^"]+)".*?\*BITMAP\s+"([^"]*)"',
            text,
            re.DOTALL,
        ):
            materials.setdefault(name, bitmap)
    textures = {}
    if args.textures:
        root = Path(args.textures)
        index = {}
        with open(
            root / "all_mesh_textures.csv", newline="", encoding="utf-8"
        ) as stream:
            for row in csv.DictReader(stream):
                if row["texture_slot"] == "Base" and row["texture_path"]:
                    index.setdefault(
                        row["material_name"].rsplit(".", 1)[-1], row["texture_path"]
                    )
        (bundle / "textures").mkdir(exist_ok=True)
        for name in materials:
            source = index.get(name)
            if source and (root / source).exists():
                shutil.copyfile(root / source, bundle / "textures" / f"{name}.png")
                textures[name] = f"textures/{name}.png"
    files = {"level.t3d": sha256(level)}
    for rel in list(meshes.values()) + list(textures.values()):
        files[rel] = sha256(bundle / rel)
    source = Path(args.game) / "Data" / "Maps" / args.map_file if args.game else None
    manifest = {
        "format": "enhanced-map-bundle",
        "version": 1,
        "map": args.map,
        "t3d": "level.t3d",
        "material": args.material,
        "source": {
            "file": f"Data\\Maps\\{args.map_file}",
            "sha256": sha256(source) if source and source.exists() else None,
        },
        "actors": len(actors(level)),
        "meshes": meshes,
        "missingMeshes": missing,
        "materials": materials,
        "textures": textures,
        "files": files,
    }
    (bundle / "bundle.json").write_text(
        json.dumps(manifest, indent=1), encoding="utf-8"
    )
    print(
        f"bundle.json: {manifest['actors']} actors, {len(meshes)} meshes ({len(missing)} missing), "
        f"{len(materials)} materials, {len(textures)} textures"
    )


# SCCTEd's MAP SAVE removes plain Movers with neither a brush nor a static mesh as degenerate. Lighthouse has three
# (Mover1/3/7, hidden and triggered by pattern events); Mover1 carries the RemoveBlock blocker planes, so dropping it
# changes the game. The replacements keep every stock property and add a hidden static mesh with no collision, which
# MAP SAVE keeps (a brush cannot be pasted onto a Mover: its Brush reference is refused).
NO_COLLISION = [
    f"ColFlag{k}=ECF_None"
    for k in ("Player", "NPC", "Havok", "Camera", "Proj", "EEV", "NPCShot")
]


def keep_movers(t3d):
    text = Path(t3d).read_text(encoding="latin-1")
    # A collision plane if the level has one (never drawn: the movers stay hidden), else any of its meshes
    meshes = sorted({p["StaticMesh"] for _, _, p in actors(t3d) if "StaticMesh" in p})
    mesh = next((m for m in meshes if "_COL'" in m), meshes[0] if meshes else None)
    blocks = []
    for name, body in re.findall(
        r"^Begin Actor Class=Mover Name=(\S+)\s*$(.*?)^End Actor",
        text,
        re.DOTALL | re.MULTILINE,
    ):
        if (
            "Begin Brush" in body
            or re.search(r"^\s*StaticMesh=", body, re.MULTILINE)
            or not mesh
        ):
            continue
        props = [
            line.strip()
            for line in body.splitlines()
            if line.strip() and not line.strip().startswith("Name=")
        ]
        props = [line for line in props if not line.startswith("bHidden=")]
        props += [
            f"StaticMesh={mesh}",
            "DrawType=DT_StaticMesh",
            "bHidden=True",
        ] + NO_COLLISION
        blocks.append(
            "\n".join(
                [
                    f"Begin Actor Class=Mover Name={name}",
                    *props,
                    f'Name="{name}"',
                    "End Actor",
                ]
            )
        )
    return blocks


# Level services a new map keeps from its source map: physics and sky zones, the ocean and weather, mission control,
# music, speech and the OPSAT map. The doors stay too: the level's ENavMesh objects outlive their NavMeshActors and
# check their door links on load (a deleted ESwingingDoor stops the game at "This NavMesh needs to be rebuild. Doors
# have change."). Everything else (geometry, lights, volumes, AI, gameplay objects, the player start) goes.
KEEP_IN_NEW_MAP = {
    "DefaultPhysicsVolume",
    "SkyZoneInfo",
    "EOceanWaterInfo",
    "XLightningCloud",
    "EWeatherTrigger",
    "WindEmitter",
    "ELambert",
    "EMusic",
    "ESpeechDispatcher",
    "E3DMapSystem",
    "ESwingingDoor",
}


def source_level(edits):
    project = Path(edits.get("project", ""))
    map_json = project.parent / "map.json"
    if not project.name or not map_json.exists():
        return None
    level = (
        Path(json.loads(map_json.read_text(encoding="utf-8")).get("bundle", ""))
        / "level.t3d"
    )
    return level if level.exists() else None


def gameplay_commands(folder, edits):
    """Resolve references after UnrealEd has renamed the pasted actors."""
    bindings = []
    fields = {"CurrentEAIZone", "Members", "Portals", "AssociatedEAIZone",
              "FrontOpener", "AlarmTriggerDev"}
    for _, name, props in actors(folder / edits["paste"]):
        if not name.startswith("GP_"):
            continue
        for key, value in props.items():
            field = key.split("(")[0]
            target = object_path(value).removeprefix("MyLevel.")
            if field in fields and target.startswith("GP_"):
                bindings.append(f"{name} {field} {target}")
                if field == "FrontOpener":
                    bindings.append(f"{target} LinkedDoor {name}")
    commands = []
    if bindings:
        path = folder / "bindings.txt"
        path.write_text("\n".join(bindings) + "\n", encoding="ascii")
        commands.append(f'PLUGIN BIND FILE="{path}"')
    for index, route in enumerate(edits.get("pendingPatrols", [])):
        if not route["bCircular"] or len(route["Info"]) < 2:
            raise ValueError(f"Expected a circular patrol with two or more points: {route['ID']}")
        path = folder / f"patrol{index}.txt"
        rows = [route["ID"]]
        for point in route["Info"]:
            rows.append(f'{point["Point"]} {point["SleepTime"]} {point["WaitFocus"] or "-"} {point["Anim"] or "-"}')
        path.write_text("\n".join(rows) + "\n", encoding="ascii")
        commands.append(f'PLUGIN PATROL FILE="{path}"')
    return commands


def cmd_apply(args):
    edits_dir = Path(args.edits).resolve()
    edits = json.loads((edits_dir / "edits.json").read_text(encoding="utf-8"))
    if edits.get("format") != "enhanced-map-edits" or edits.get("version") != 1:
        sys.exit(
            "not an edits bundle (edits.json format enhanced-map-edits, version 1)"
        )
    name = args.name or edits["output"]
    lines = [f"MAP LOAD FILE=..\\Data\\Maps\\{edits['sourceMap']}.scl"]
    level = Path(args.level) if args.level else source_level(edits)
    if level and not level.exists():
        sys.exit(f"{level} does not exist")
    if edits["mode"] == "new":
        # The new map keeps the source map's level settings and services; its world goes, class by class. ACTOR SELECT
        # ALL would take bIsSpecial actors too, and SCCTEd's "delete bIsSpecial actors?" question (run_editor answers
        # No) then cancels the whole delete.
        if not level:
            sys.exit(
                "a new map needs the source map's level.t3d (--level, or the export_bundle.ps1 bundle)"
            )
        # Door portals point to source BSP brushes. Saving the game dereferences
        # each cached portal, including deleted brushes (Lighthouse Brush123).
        source_classes = {cls for cls, _, _ in actors(level)}
        if "ESwingingDoor" in source_classes:
            lines.append("PLUGIN CLEARDOORPORTALS")
        keep = KEEP_IN_NEW_MAP.copy()
        if edits.get("pendingPatrols"):
            keep.add("NavMeshActor")
        classes = sorted(source_classes - keep)
        for cls in classes:
            lines += [
                "SELECT NONE",
                f"ACTOR SELECT OFCLASS CLASS={cls}",
                "ACTOR DELETE",
            ]
        # A class with a bIsSpecial actor (Brush: the builder brush) is refused whole: select the special actors and the
        # kept services, invert, and delete what is left
        kept = sorted(source_classes & keep)
        lines += [
            "SELECT NONE",
            "ACTOR SELECT ALLSPECIAL",
            *[f"ACTOR SELECT OFCLASS CLASS={cls}" for cls in kept],
            "ACTOR SELECT INVERT",
            "ACTOR DELETE",
            "SELECT NONE",
        ]
    for mesh in edits["meshes"]:
        lines.append(
            f"STATICMESH IMPORT PACKAGE={edits['package']} GROUP={edits['group']} "
            f'FILE="{edits_dir / mesh["file"]}" NAME={mesh["name"]}'
        )
    if edits.get("paste"):
        lines += [
            "SELECT NONE",
            f'PLUGIN PASTET3D FILE="{edits_dir / edits["paste"]}"',
            "SELECT NONE",
        ]
    bindings = gameplay_commands(edits_dir, edits) if edits.get("paste") else []
    if args.start:
        bindings.append(f'PLUGIN STARTAT FILE="{Path(args.start).resolve()}"')
    lines.extend(bindings)
    movers = keep_movers(level) if level and edits["mode"] != "new" else []
    if movers:
        path = edits_dir / "keep_movers.t3d"
        path.write_text(
            "Begin Map\n" + "\n".join(movers) + "\nEnd Map\n", encoding="latin-1"
        )
        lines += ["SELECT NONE", f'PLUGIN PASTET3D FILE="{path}"', "SELECT NONE"]
    elif edits["mode"] != "new":
        print(
            "warning: the source bundle's level.t3d was not found; MAP SAVE will drop brushless movers"
        )
    if edits["rebuild"].get("bsp"):
        lines.append("MAP REBUILD")
    if args.paths or edits.get("pendingPatrols"):
        lines.append("NAVMESH BUILD")
    if edits["rebuild"].get("lighting"):
        lines += ["LIGHT APPLY", "SELECT NONE"]
    saved = f"..\\Data\\Maps\\{args.folder}\\{name}.scl"
    lines.append(f"MAP SAVE FILE={saved}")
    if bindings or args.after:
        lines.append(f"MAP LOAD FILE={saved}")
        lines.extend(line.replace("PLUGIN ", "PLUGIN CHECK", 1).replace("CHECKSTARTAT ", "CHECKSTART ") for line in bindings)
    if args.after:
        lines += [
            "ACTOR SELECT ALL",
            f'PLUGIN COPYT3D FILE="{Path(args.after).resolve()}"',
        ]
    # SCCTEd can fault on QUIT after MAP SAVE, even for an additive edit.
    # The runner closes the editor once the plugin marks the last command done.
    Path(args.commands).write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(
        f"{len(edits['meshes'])} meshes, {len(edits['actors'])} actors, {len(movers)} kept movers "
        f"-> Data\\Maps\\{args.folder}\\{name}.scl"
    )


def key(cls, name, p):
    if cls == "Mover":
        # A kept mover gains a hidden placeholder mesh and a new name; its placement, tag and keys are what matter
        return (
            cls,
            p.get("Tag", name),
            p.get("Location", ""),
            p.get("Rotation", ""),
            p.get("KeyPos(1)", ""),
            p.get("InitialState", ""),
        )
    return (
        cls,
        name,
        p.get("Location", ""),
        p.get("Rotation", ""),
        p.get("StaticMesh", ""),
        p.get("DrawScale3D", ""),
    )


def identity(cls, name, p):
    return f"Mover:{p['Tag']}" if cls == "Mover" and "Tag" in p else name


def cmd_actors(args):
    a = {identity(cls, name, p): key(cls, name, p) for cls, name, p in actors(args.a)}
    b = {identity(cls, name, p): key(cls, name, p) for cls, name, p in actors(args.b)}
    only_a = sorted(set(a) - set(b))
    only_b = sorted(set(b) - set(a))
    changed = sorted(n for n in set(a) & set(b) if a[n] != b[n])
    report = {
        "a": len(a),
        "b": len(b),
        "onlyA": [a[n][:3] for n in only_a],
        "onlyB": [b[n][:3] for n in only_b],
        "changed": [{"a": a[n], "b": b[n]} for n in changed],
    }
    print(json.dumps(report, indent=1))
    if args.json:
        Path(args.json).write_text(json.dumps(report, indent=1))


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("meshes")
    p.add_argument("t3d")
    p.add_argument("bundle")
    p.add_argument("map_file")
    p.add_argument("commands")
    p = sub.add_parser("manifest")
    p.add_argument("bundle")
    p.add_argument("map")
    p.add_argument("map_file")
    p.add_argument("--textures")
    p.add_argument("--game")
    p.add_argument("--material", default="BeachRock02_LGH")
    p = sub.add_parser("apply")
    p.add_argument("edits")
    p.add_argument("commands")
    p.add_argument("--folder", default="Remake")
    p.add_argument("--name")
    p.add_argument("--after")
    p.add_argument("--start")
    p.add_argument("--paths", action="store_true")
    p.add_argument(
        "--level",
        help="the source map's level.t3d (default: the bundle the project was imported from)",
    )
    p = sub.add_parser("actors")
    p.add_argument("a")
    p.add_argument("b")
    p.add_argument("--json")
    args = parser.parse_args()
    {
        "meshes": cmd_meshes,
        "manifest": cmd_manifest,
        "apply": cmd_apply,
        "actors": cmd_actors,
    }[args.command](args)


if __name__ == "__main__":
    main()
