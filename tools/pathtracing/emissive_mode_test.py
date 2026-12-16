"""Offline check: LightingMode = emissive never falls back to the game's placed lights.

Run: python tools/pathtracing/emissive_mode_test.py  (exit 0 = pass)

Guards the fix of "Emissive still uses placed lighting": the renderer's emissive switch went through the traced light
level's hooks, so when they were not in (path tracing off at the game's start, then turned on in game, or a pattern miss)
the frame was lit by the placed lights again. Placed mode must stay as it was.
"""
import re
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[2]
src = root / "src" / "features"
failures = []


def read(rel):
    return (src / rel).read_text(encoding="utf-8")


def body(text, signature):
    start = text.index(signature)
    open_at = text.index("{", start)
    depth = 0
    for i in range(open_at, len(text)):
        depth += {"{": 1, "}": -1}.get(text[i], 0)
        if depth == 0:
            return text[open_at:i + 1]
    raise ValueError(signature)


def check(ok, what):
    print(("PASS " if ok else "FAIL ") + what)
    if not ok:
        failures.append(what)


lights = read("pathtracing/pt_lights.cpp")
emissive = body(lights, "bool pt::Lights::EmissiveLighting()")
decision = re.search(r"const bool on = ([^;]+);", emissive)
check(decision is not None and decision.group(1).strip() == "PathTracing_LightingEmissiveAtStart()",
      "EmissiveLighting follows the mode the game started with, nothing else")
check("SetLightingEmissive" not in emissive, "EmissiveLighting does not change the mode")
check('Config::String sPtLightingMode("PathTracing", "LightingMode", "placed")' in lights,
      "placed stays the default mode")

level = read("pathtracing/pt_light_level.cpp")
wanted = body(level, "bool Wanted()")
check(wanted.index("PathTracing_LightingEmissiveAtStart") < wanted.index("bPtLightLevel"),
      "the start mode is read first in PreInit (not short-circuited by TracedLightLevel)")
pre = body(level, "FEATURE(PreInit, PathTracingLightLevel)")
check("!PathTracing_Setting() && !PathTracing_LightingEmissiveAtStart()" in pre,
      "emissive installs the light level hooks even when path tracing starts off")

scene = read("pathtracing/pt_backend_scene.cpp")
check("out.emitLighting = Lights::EmissiveLighting();" in scene, "the scene's emissive flag is the mode's")
check(re.search(r"if \(out\.emitSurfaceLights\)\s*SurfaceLights\(frame, count\);\s*else if \(out\.emitLighting\)\s*"
                r"frameLights\.clear\(\);", scene) is not None,
      "emissive replaces or clears the placed lights before WriteLights")
surface = body(scene, "void SurfaceLights(const Frame& frame, uint32_t count)")
check(surface.lstrip("{ \r\n\t").startswith("frameLights.clear();"), "SurfaceLights starts from an empty light list")

render = read("pathtracing/pt_backend_render.cpp")
check(re.search(r"!scene\.emitLighting \? directPSO", render) is not None,
      "the placed-lights direct variant runs only outside emissive")
check(re.search(r"scene\.emitLighting \? 2u : 0u", render) is not None, "EMIT_LIGHTING bit follows the scene flag")
check("if (!scene.emitLighting && GameLightLists()" in render, "the game's light lists stay off in emissive")

menu = read("enhanced_pathtracing.cpp")
check("(g_shown.lighting == 1) != PathTracing_LightingEmissiveAtStart();" in menu,
      "the menu's restart hint compares with the running mode only")

shader = (root / "tools" / "pathtracing" / "common.hlsli").read_text(encoding="utf-8")
check(re.search(r"#if defined\(PT_EMIT_LIGHTING\) \|\| defined\(PT_EMIT_SURFACE_LIGHTS\)\s*return true;", shader)
      is not None, "the emissive shader variants hard-wire EmitLighting()")

print("FAILED" if failures else "OK")
sys.exit(1 if failures else 0)
