"""Map bundle helpers for export_bundle.ps1 and apply_edits.ps1 (engine docs/map-bundle.md).

  bundle.py meshes <level.t3d> <bundle dir> <map file> <commands.txt>
      Writes the SCCTEd command file that exports every static mesh the level references as ASE.
  bundle.py manifest <bundle dir> <map> <map file> [--textures <extracted_textures dir>] [--material <name>]
      Copies the base textures of the exported meshes' materials and writes bundle.json with file hashes.
  bundle.py apply <edits dir> <commands.txt> [--folder Remake] [--name <map file name>] [--after <t3d>]
      Writes the SCCTEd command file that applies an edits bundle and saves a separate map file.
  bundle.py actors <a.t3d> <b.t3d>
      Compares two levels' actor lists (class, name, placement, mesh) and prints the differences.
"""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import re
import shutil
import sys

ACTOR = re.compile(r"^Begin Actor Class=(\S+) Name=(\S+)\s*$(.*?)^End Actor", re.S | re.M)


def actors(t3d):
    text = Path(t3d).read_text(encoding="latin-1")
    out = []
    for cls, name, body in ACTOR.findall(text):
        props = {}
        for line in body.splitlines():
            line = line.strip()
            if "=" in line and not line.startswith(("Begin", "End", "Vertex", "Origin", "Normal", "Texture")):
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
    meshes = sorted({object_path(p["StaticMesh"]) for _, _, p in actors(args.t3d) if "StaticMesh" in p})
    lines = [f"MAP LOAD FILE=..\\Data\\Maps\\{args.map_file}"]
    for mesh in meshes:
        lines.append(f'OBJ EXPORT TYPE=STATICMESH NAME="{mesh}" FILE="{bundle / "meshes" / file_name(mesh)}"')
    lines.append("QUIT")
    Path(args.commands).write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"{len(meshes)} static meshes")


def cmd_manifest(args):
    bundle = Path(args.bundle).resolve()
    level = bundle / "level.t3d"
    refs = sorted({object_path(p["StaticMesh"]) for _, _, p in actors(level) if "StaticMesh" in p})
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
        for name, bitmap in re.findall(r'\*SUBMATERIAL\s+\d+\s*\{\s*\*MATERIAL_NAME\s+"([^"]+)".*?\*BITMAP\s+"([^"]*)"', text, re.S):
            materials.setdefault(name, bitmap)
    textures = {}
    if args.textures:
        root = Path(args.textures)
        index = {}
        with open(root / "all_mesh_textures.csv", newline="", encoding="utf-8") as stream:
            for row in csv.DictReader(stream):
                if row["texture_slot"] == "Base" and row["texture_path"]:
                    index.setdefault(row["material_name"].rsplit(".", 1)[-1], row["texture_path"])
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
        "format": "enhanced-map-bundle", "version": 1, "map": args.map, "t3d": "level.t3d",
        "material": args.material, "source": {"file": f"Data\\Maps\\{args.map_file}",
                                               "sha256": sha256(source) if source and source.exists() else None},
        "actors": len(actors(level)), "meshes": meshes, "missingMeshes": missing, "materials": materials,
        "textures": textures, "files": files,
    }
    (bundle / "bundle.json").write_text(json.dumps(manifest, indent=1), encoding="utf-8")
    print(f"bundle.json: {manifest['actors']} actors, {len(meshes)} meshes ({len(missing)} missing), "
          f"{len(materials)} materials, {len(textures)} textures")


def cmd_apply(args):
    edits_dir = Path(args.edits).resolve()
    edits = json.loads((edits_dir / "edits.json").read_text(encoding="utf-8"))
    if edits.get("format") != "enhanced-map-edits" or edits.get("version") != 1:
        sys.exit("not an edits bundle (edits.json format enhanced-map-edits, version 1)")
    name = args.name or edits["output"]
    lines = [f"MAP LOAD FILE=..\\Data\\Maps\\{edits['sourceMap']}.scl"]
    if edits["mode"] == "new":
        # The new map keeps the source map's level settings; every actor that can be deleted goes.
        lines += ["ACTOR SELECT ALL", "ACTOR DELETE", "SELECT NONE"]
    for mesh in edits["meshes"]:
        lines.append(f'STATICMESH IMPORT PACKAGE={edits["package"]} GROUP={edits["group"]} '
                     f'FILE="{edits_dir / mesh["file"]}" NAME={mesh["name"]}')
    if edits.get("paste"):
        lines += ["SELECT NONE", f'PLUGIN PASTET3D FILE="{edits_dir / edits["paste"]}"', "SELECT NONE"]
    if edits["rebuild"].get("bsp"):
        lines.append("MAP REBUILD")
    if args.paths:
        lines.append("PATHS BUILD")
    if edits["rebuild"].get("lighting"):
        lines += ["LIGHT APPLY", "SELECT NONE"]
    saved = f"..\\Data\\Maps\\{args.folder}\\{name}.scl"
    lines.append(f"MAP SAVE FILE={saved}")
    if args.after:
        lines += [f"MAP LOAD FILE={saved}", "ACTOR SELECT ALL", f'PLUGIN COPYT3D FILE="{Path(args.after).resolve()}"']
    lines.append("QUIT")
    Path(args.commands).write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"{len(edits['meshes'])} meshes, {len(edits['actors'])} actors -> Data\\Maps\\{args.folder}\\{name}.scl")


def key(cls, name, p):
    return (cls, name, p.get("Location", ""), p.get("Rotation", ""), p.get("StaticMesh", ""), p.get("DrawScale3D", ""))


def cmd_actors(args):
    a = {name: key(cls, name, p) for cls, name, p in actors(args.a)}
    b = {name: key(cls, name, p) for cls, name, p in actors(args.b)}
    only_a = sorted(set(a) - set(b))
    only_b = sorted(set(b) - set(a))
    changed = sorted(n for n in set(a) & set(b) if a[n] != b[n])
    report = {"a": len(a), "b": len(b), "onlyA": [a[n][:3] for n in only_a], "onlyB": [b[n][:3] for n in only_b],
              "changed": [{"a": a[n], "b": b[n]} for n in changed]}
    print(json.dumps(report, indent=1))
    if args.json:
        Path(args.json).write_text(json.dumps(report, indent=1))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("meshes")
    p.add_argument("t3d"); p.add_argument("bundle"); p.add_argument("map_file"); p.add_argument("commands")
    p = sub.add_parser("manifest")
    p.add_argument("bundle"); p.add_argument("map"); p.add_argument("map_file")
    p.add_argument("--textures"); p.add_argument("--game"); p.add_argument("--material", default="BeachRock02_LGH")
    p = sub.add_parser("apply")
    p.add_argument("edits"); p.add_argument("commands")
    p.add_argument("--folder", default="Remake"); p.add_argument("--name"); p.add_argument("--after")
    p.add_argument("--paths", action="store_true")
    p = sub.add_parser("actors")
    p.add_argument("a"); p.add_argument("b"); p.add_argument("--json")
    args = parser.parse_args()
    {"meshes": cmd_meshes, "manifest": cmd_manifest, "apply": cmd_apply, "actors": cmd_actors}[args.command](args)


if __name__ == "__main__":
    main()
