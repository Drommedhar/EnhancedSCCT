"""Gather the Lighthouse remake's built content into the folder the path tracer loads (the level's Remake key, relative
to System\\plugins) and write its scene.json.

    python tools/remake/assemble_scene.py <content_remake_dir> <target_dir>

content_remake_dir holds what the other tools built: terrain/ (terrain.py), cliff/ (cliff_band.py), coast/
(coast_kit_build.py: the fallen rock), cave/ (cave_tunnel.py) and materials/ (material_pack.py). Each part lists its
meshes (files.json or scene_part.json); the cave adds hide rules. target_dir is replaced part by part.
"""
import json
import shutil
import sys
from pathlib import Path

PARTS = ["terrain", "cliff", "coast", "cave"]


def main():
    src, dst = Path(sys.argv[1]), Path(sys.argv[2])
    dst.mkdir(parents=True, exist_ok=True)
    meshes, hide = [], []
    for part in PARTS + ["materials"]:
        if not (src / part).is_dir():
            print(f"no {part}: skipped")
            continue
        if (dst / part).exists():
            shutil.rmtree(dst / part)
        shutil.copytree(src / part, dst / part)
        listing = src / part / "scene_part.json"
        if not listing.exists():
            listing = src / part / "files.json"
        if part != "materials" and listing.exists():
            doc = json.loads(listing.read_text())
            meshes += doc.get("meshes", [])
            hide += doc.get("hide", [])
    scene = {"meshes": meshes, "hide": hide}
    (dst / "scene.json").write_text(json.dumps(scene, indent=1))
    size = sum(f.stat().st_size for f in dst.rglob("*") if f.is_file())
    print(f"{len(meshes)} meshes, {len(hide)} hide rules, {size / 2**20:.0f} MB -> {dst}")


if __name__ == "__main__":
    main()
