"""Check that a new map has independent navigation after SCCTEd reload."""

import argparse

from bundle import actors, object_path


def check_template(source, saved):
    level = actors(saved)
    services = {
        "ELambert",
        "EMusic",
        "ESpeechDispatcher",
        "E3DMapSystem",
        "ESwingingDoor",
    }
    original = {name for cls, name, _ in actors(source) if cls in services}
    reused = {name for _, name, _ in level if name in original}
    if reused:
        raise ValueError(f"source actors in new map: {sorted(reused)}")
    nav = [p for cls, _, p in level if cls == "NavMeshActor"]
    if not nav or not all(
        p.get("Tag", "").strip('"').startswith("GP_Nav")
        and p.get("NavMesh", "").startswith("ENavMesh'MyLevel.")
        and "EnhancedEdits.EE_Nav_" in p.get("StaticMesh", "")
        for p in nav
    ):
        raise ValueError("missing or inherited navigation")
    doors = {name: props for cls, name, props in level if cls == "ESwingingDoor"}
    brushes = {name for cls, name, _ in level if cls == "Brush"}
    for door, props in doors.items():
        portal = props.get("Portal", "None")
        if portal != "None" and object_path(portal).split(".")[-1] not in brushes:
            raise ValueError(f"{door} refers to deleted portal {portal}")
    print(f"{len(nav)} new navigation meshes, no dangling portals")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", help="source level.t3d")
    parser.add_argument("saved", help="apply_edits.ps1 -After output")
    args = parser.parse_args()
    check_template(args.source, args.saved)
