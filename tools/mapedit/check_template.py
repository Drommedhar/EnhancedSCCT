"""Check the door links that survive a template apply and SCCTEd reload."""

import argparse

from bundle import actors, object_path


def check_template(source, saved):
    expected = {name for cls, name, _ in actors(source) if cls == "ESwingingDoor"}
    level = actors(saved)
    doors = {name: props for cls, name, props in level if cls == "ESwingingDoor"}
    if not expected.issubset(doors):
        raise ValueError(f"navmesh doors changed: {expected ^ doors.keys()}")
    brushes = {name for cls, name, _ in level if cls == "Brush"}
    for door, props in doors.items():
        portal = props.get("Portal", "None")
        if portal != "None" and object_path(portal).split(".")[-1] not in brushes:
            raise ValueError(f"{door} refers to deleted portal {portal}")
    print(f"{len(expected)} source doors retained, no dangling portals")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", help="source level.t3d")
    parser.add_argument("saved", help="apply_edits.ps1 -After output")
    args = parser.parse_args()
    check_template(args.source, args.saved)
