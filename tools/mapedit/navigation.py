import math
import re


def components(text, keys):
    values = dict(re.findall(r"(\w+)=([-+\d.]+)", text))
    return [float(values.get(key, 0)) for key in keys]


def triangles(folder, props, local=False):
    mesh = re.fullmatch(r"StaticMesh'([\w.]+)'", props.get("StaticMesh", ""))
    if not mesh:
        return
    stem = mesh[1].split(".")[-1] if local else mesh[1]
    file = folder / "meshes" / (stem + ".ase")
    if not file.exists():
        return
    x, y, z = components(props.get("Location", ""), "XYZ")
    pitch, yaw, roll = components(props.get("Rotation", ""), ["Pitch", "Yaw", "Roll"])
    if pitch or roll or "DrawScale3D" in props or "DrawScale" in props:
        return
    c, s = math.cos(yaw * math.tau / 65536), math.sin(yaw * math.tau / 65536)
    vertices = {}
    for line in file.read_text(encoding="latin-1").splitlines():
        fields = line.split()
        if fields and fields[0] == "*MESH_VERTEX":
            u, v, w = map(float, fields[2:5])
            vertices[fields[1]] = (x - c * u - s * v, y - s * u + c * v, z + w)
        elif fields and fields[0] == "*MESH_FACE":
            yield tuple(vertices[fields[i]] for i in (3, 5, 7))


def surface(point, face):
    x, y, z = point
    (a, b, h), (c, d, i), (e, f, j) = face
    area = (d - f) * (a - e) + (e - c) * (b - f)
    if abs(area) < 1e-6:
        return False
    u = ((d - f) * (x - e) + (e - c) * (y - f)) / area
    v = ((f - b) * (x - e) + (a - e) * (y - f)) / area
    if min(u, v, 1 - u - v) < -1e-5:
        return False
    return -20 <= z - (u * h + v * i + (1 - u - v) * j) <= 165


def resolve_patrols(paste, level, routes, read_actors):
    """Match the entire route to one source mesh and write a separate paste for the runner."""
    meshes = {
        name: list(triangles(level.parent, props))
        for cls, name, props in (read_actors(level) if level else [])
        if cls == "NavMeshActor"
    }
    placed = read_actors(paste)
    local = {
        name: list(triangles(paste.parent, props, True))
        for cls, name, props in placed
        if cls == "NavMeshActor"
    }
    meshes.update(local)
    actors = {name: props for _, name, props in placed}
    text = paste.read_text(encoding="utf-8")
    for route in routes:
        guard = route["ID"].removesuffix("_Patrol")
        points = [guard] + [item["Point"] for item in route["Info"]]
        positions = [components(actors[name]["Location"], "XYZ") for name in points]
        goal = actors[guard]["Default"]
        nav = re.search(r"Nav=NavMeshActor'MyLevel\.(\w+)'", goal)
        candidates = [
            name
            for name, mesh in meshes.items()
            if (not nav or nav[1] == name)
            and all(any(surface(point, face) for face in mesh) for point in positions)
        ]
        if len(candidates) != 1:
            raise ValueError(
                f"{guard}: select one navmesh covering all points, found {candidates}"
            )
        if candidates[0] in local:
            route["goalNav"] = candidates[0]
        elif not nav:
            text = text.replace(
                goal, goal[:-1] + f",Nav=NavMeshActor'MyLevel.{candidates[0]}')"
            )
    path = paste.with_name("navigated.t3d")
    path.write_text(text, encoding="utf-8", newline="\r\n")
    return path


def gameplay_commands(folder, edits, actors, object_path):
    """Resolve references after UnrealEd has renamed the pasted actors."""
    bindings = []
    classes = {a["class"] for a in edits["actors"]}
    if (
        edits["mode"] == "new"
        and {"NavMeshActor", "ECustomObjectiveInteraction"} <= classes
    ):
        bindings.append("LevelInfo Patterns Objectives")
    fields = {
        "CurrentEAIZone",
        "AIZone",
        "Members",
        "Portals",
        "AssociatedEAIZone",
        "FrontOpener",
        "AlarmTriggerDev",
    }
    placed = actors(folder / edits["paste"])
    local = {
        name: list(triangles(folder, props, True))
        for cls, name, props in placed
        if cls == "NavMeshActor"
    }
    for cls, name, props in placed:
        if cls == "NavMeshActor":
            bindings.append(f"{name} NavMesh Build")
        if not name.startswith("GP_"):
            continue
        goal = props.get("Default", "")
        if local and "GOAL_Wait" in goal and "Nav=" not in goal:
            location = components(props["Location"], "XYZ")
            surfaces = [
                tag
                for tag, faces in local.items()
                if any(surface(location, face) for face in faces)
            ]
            if len(surfaces) != 1:
                raise ValueError(
                    f"{name}: select one navmesh for idle goal, found {surfaces}"
                )
            bindings.append(f"{name} GoalNav {surfaces[0]}")
        for key, value in props.items():
            field = key.split("(")[0]
            target = object_path(value).removeprefix("MyLevel.")
            if field in fields and target.startswith("GP_"):
                bindings.append(f"{name} {field} {target}")
                if field == "FrontOpener":
                    bindings.append(f"{target} LinkedDoor {name}")
    for route in edits.get("pendingPatrols", []):
        if "goalNav" in route:
            guard = route["ID"].removesuffix("_Patrol")
            bindings.append(f"{guard} GoalNav {route['goalNav']}")
    commands = []
    if bindings:
        path = folder / "bindings.txt"
        path.write_text("\n".join(bindings) + "\n", encoding="ascii")
        commands.append(f'PLUGIN BIND FILE="{path}"')
    for index, route in enumerate(edits.get("pendingPatrols", [])):
        if not route["bCircular"] or len(route["Info"]) < 2:
            raise ValueError(
                f"Expected a circular patrol with two or more points: {route['ID']}"
            )
        path = folder / f"patrol{index}.txt"
        rows = [route["ID"]]
        for point in route["Info"]:
            rows.append(
                f"{point['Point']} {point['SleepTime']} {point['WaitFocus'] or '-'} {point['Anim'] or '-'}"
            )
        path.write_text("\n".join(rows) + "\n", encoding="ascii")
        commands.append(f'PLUGIN PATROL FILE="{path}"')
    return commands
