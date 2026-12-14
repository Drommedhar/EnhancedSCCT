"""The Lighthouse remake's materials: .ptmat files over the CC0 library's maps (resized), their custom HLSL, and the
[01_Lighthouse] bindings of the game's materials to them.

    python tools/remake/material_pack.py <library_dir> <out_dir>

out_dir gets one folder of maps per library slot, the .ptmat files, the .hlsl files from tools/remake/materials/, and
bindings.ini (the lines to put in the level's section of EnhancedSCCT_PathTracing.ini, MaterialPath included).
Normal maps are DirectX (green down), as the library holds them; heights stay 16-bit.
"""
import json
import shutil
import sys
from pathlib import Path

from PIL import Image

Image.MAX_IMAGE_PIXELS = None
HERE = Path(__file__).parent

# name: (library slot, size, uv space, tile metres (triplanar) or uv scale (mesh), height scale, relief, hlsl, params)
M = {
    "LGH_CoastRock":   ("cliff_sandstone_layered", 2048, "triplanar", 4.0, 4.0, True, "CoastRock.hlsl", [[-805.3, 380.0, 0.55, 0.12]]),
    "LGH_Plaster":     ("plaster_lime_weathered", 2048, "triplanar", 2.5, 1.5, True, "WetWall.hlsl", [[0.6, 0.10, 0.0, 0.0]]),
    "LGH_Concrete":    ("concrete_old_stained", 2048, "triplanar", 2.5, 0.8, True, "WetWall.hlsl", [[0.65, 0.10, 0.0, 0.0]]),
    "LGH_Ashlar":      ("fort_masonry_ashlar", 2048, "mesh", 1.0, 1.5, True, "WetWall.hlsl", [[0.6, 0.12, 0.0, 0.0]]),
    "LGH_Rubble":      ("fort_masonry_rubble", 2048, "triplanar", 2.5, 2.5, True, "WetWall.hlsl", [[0.6, 0.12, 0.0, 0.0]]),
    "LGH_Grass":       ("grass_dry_coastal", 2048, "triplanar", 3.0, 1.5, True, "WetGround.hlsl", [[0.5, 0.25, 0.0, 0.0]]),
    "LGH_Sand":        ("beach_sand_pebbles", 1024, "triplanar", 2.5, 1.0, True, "WetGround.hlsl", [[0.55, 0.15, -805.3, 250.0]]),
    "LGH_Brick":       ("brick_old", 1024, "triplanar", 2.0, 1.5, True, "WetWall.hlsl", [[0.6, 0.12, 0.0, 0.0]]),
    "LGH_Flagstone":   ("fort_floor_flagstone", 1024, "triplanar", 2.5, 1.5, True, "WetGround.hlsl", [[0.55, 0.06, 0.0, 0.0]]),
    "LGH_Planks":      ("wood_planks_weathered", 1024, "mesh", 1.0, 0.8, True, "WetWall.hlsl", [[0.7, 0.18, 0.0, 0.0]]),
    "LGH_Beam":        ("wood_beam_old", 1024, "mesh", 1.0, 0.8, True, "WetWall.hlsl", [[0.7, 0.18, 0.0, 0.0]]),
    "LGH_RoofTiles":   ("roof_tiles_clay", 1024, "mesh", 1.0, 1.5, True, "WetWall.hlsl", [[0.65, 0.08, 0.0, 0.0]]),
    "LGH_MetalPaint":  ("metal_painted_chipped", 1024, "mesh", 1.0, 0.4, False, "WetWall.hlsl", [[0.8, 0.06, 0.0, 0.0]]),
    "LGH_MetalRust":   ("metal_rust_heavy", 1024, "mesh", 1.0, 0.4, False, "WetWall.hlsl", [[0.8, 0.10, 0.0, 0.0]]),
    "LGH_Gravel":      ("cave_floor_mud_gravel", 1024, "triplanar", 2.5, 1.5, True, "WetGround.hlsl", [[0.5, 0.1, 0.0, 0.0]]),
}

# The game's materials (by area, the top of 168) and the remake's own glTF material names -> the .ptmat
BIND = {
    "BeachRock01_LGH": "LGH_CoastRock", "SmallRock_LGH": "LGH_CoastRock", "Remake_Cliff": "LGH_CoastRock", "Remake_Cave": "LGH_CoastRock",
    "FortConcrete_LGH": "LGH_Plaster", "FortConcrete02_LGH": "LGH_Plaster", "FortConcreteBrick2_LGH": "LGH_Plaster",
    "FortConc_JustBrick_LGH": "LGH_Plaster",
    "oldcement_01_LGH": "LGH_Concrete", "Cement01_LGH": "LGH_Concrete", "FortConcrete03Black_LGH": "LGH_Concrete",
    "Wall01_LGH": "LGH_Concrete", "FloorConcrete02_LGH": "LGH_Concrete",
    "lightHouseStones_LGH": "LGH_Ashlar",
    "WallStoneOLD01_LGH": "LGH_Rubble",
    "Herbe03_LGH": "LGH_Grass",
    "BeachSand_LGH": "LGH_Sand", "Remake_Coast": "LGH_Sand",
    "OldBrick_LGH": "LGH_Brick", "Brick_LGH": "LGH_Brick",
    "FloorStone04_LGH": "LGH_Flagstone", "FloorStone02_LGH": "LGH_Flagstone", "Floorstone03_LGH": "LGH_Flagstone",
    "Wood02_LGH": "LGH_Planks", "Wood04_LGH": "LGH_Planks", "WoodPlate01_LGH": "LGH_Planks",
    "WoodBridge_LGH": "LGH_Planks", "LgtHousePlanks_01": "LGH_Planks", "WoodBoard01_LGH": "LGH_Planks",
    "FortStairs01_LGH": "LGH_Beam",
    "Chapel_Roof_LGH": "LGH_RoofTiles",
    "lghHouseRamp_lgh": "LGH_MetalPaint", "lghHouseTop_lgh": "LGH_MetalRust",
    "RockyPath_LGH": "LGH_Gravel",
}


def find(folder: Path, *keys):
    for f in sorted(folder.iterdir()):
        n = f.name.lower()
        if any(k in n for k in keys):
            return f
    return None


def resize(src: Path, dst: Path, size, grey=False, sixteen=False):
    if dst.exists():
        return
    im = Image.open(src)
    if sixteen:
        import numpy as np
        a = np.asarray(im).astype(np.float32)
        if a.ndim == 3:
            a = a[..., 0]
        if a.max() <= 255.0:
            a = a * 257.0
        f = Image.fromarray(a, mode="F").resize((size, size), Image.Resampling.LANCZOS)
        im = Image.fromarray(np.clip(np.asarray(f), 0, 65535).astype(np.uint16))
    else:
        im = im.convert("L" if grey else "RGB").resize((size, size), Image.Resampling.LANCZOS)
    im.save(dst, optimize=False)


def main():
    lib, out = Path(sys.argv[1]), Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    for name, (slot, size, space, tile, hscale, relief, hlsl, params) in M.items():
        src = lib / slot
        dst = out / slot
        dst.mkdir(exist_ok=True)
        maps = {"albedo": find(src, "_diff_", "_color"), "normal": find(src, "nor_dx", "normaldx"),
                "height": find(src, "_disp_", "displacement"), "roughness": find(src, "_rough_", "roughness"),
                "metallic": find(src, "_metal_", "metalness")}
        tex = {}
        for kind, f in maps.items():
            if f is None:
                continue
            target = dst / f"{kind}_{size}.png"
            resize(f, target, size, grey=kind in ("roughness", "metallic"), sixteen=kind == "height")
            tex[kind] = f"{slot}/{target.name}"
        uv = {"scale": [tile, tile] if space == "mesh" else [1.0, 1.0], "offset": [0.0, 0.0], "space": space}
        if space == "triplanar":
            uv["triplanarScale"] = round(1.0 / (tile * 100.0), 6)
        doc = {"type": "opaque", "textures": tex,
               "factors": {"albedo": [1.0, 1.0, 1.0], "roughness": 1.0, "metallic": 1.0 if "metallic" in tex else 0.0,
                           "opacity": 1.0, "normalStrength": 1.0, "heightScale": hscale, "transmission": 0.0,
                           "alphaRef": 0.5, "emissive": [0.0, 0.0, 0.0]},
               "uv": uv, "relief": relief, "hlsl": hlsl, "params": params}
        (out / f"{name}.ptmat").write_text(json.dumps(doc, indent=2))
        print(name, slot, list(tex))
    for f in (HERE / "materials").glob("*.hlsl"):
        shutil.copy2(f, out / f.name)
    lines = ["; Lighthouse remake materials (tools/remake/material_pack.py)",
             "MaterialPath = plugins\\EnhancedSCCT\\Materials;plugins\\EnhancedSCCT\\Remake\\01_Lighthouse\\materials"]
    lines += [f"Material.{g} = {m}" for g, m in BIND.items()]
    (out / "bindings.ini").write_text("\n".join(lines) + "\n")
    print(f"{len(M)} materials, {len(BIND)} bindings -> {out}")


if __name__ == "__main__":
    main()
