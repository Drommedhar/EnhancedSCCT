"""Compare Lighthouse AI in two stock visits and one expanded visit."""

import argparse
import math
import re
from collections import defaultdict
from itertools import pairwise
from pathlib import Path

from compare_ai import SAMPLE, checked_log, common_distance, separation, shared_prefix


def load(path, edited, positions_only=False):
    text = checked_log(path, edited)
    early = defaultdict(list)
    positions = defaultdict(list)
    stops = []
    nearest = []
    for line in text.splitlines():
        if "TraceStop: moved in ghost mode to " in line:
            stops.append(tuple(map(float, line.split(" to ")[-1].split())))
            nearest.append(math.inf)
        if stops and "TraceSam: Sam at " in line:
            xyz = tuple(map(float, line.split("Sam at ")[-1].split()))
            nearest[-1] = min(nearest[-1], math.dist(stops[-1], xyz))
        sample = SAMPLE.search(line)
        if sample and len(stops) <= 1:
            count, x, y, z, actor = sample.groups()
            early[actor].append((int(count), tuple(map(float, (x, y, z)))))
        match = re.search(r"TraceAI: (\S+) actor=(\S+) at (\S+) (\S+) (\S+)", line)
        if match:
            name, actor, *xyz = match.groups()
            positions[name].append((len(stops), actor, tuple(map(float, xyz))))
    if not stops or not positions:
        raise ValueError(f"{path} lacks itinerary samples")
    if any(not math.isfinite(d) for d in nearest):
        raise ValueError(f"{path}: missing player position at a visit")
    if "Stefano" not in positions:
        raise ValueError(f"{path}: missing Stefano")
    print(path.name, len(stops), "visits,", len(positions), "tags")
    print(
        "Closest recorded player distance per visit:", *(round(d, 1) for d in nearest)
    )
    if positions_only:
        track = [(0, xyz) for visit, _, xyz in positions["Stefano"] if visit == 1]
    else:
        track = early[positions["Stefano"][0][1]]
    return stops, positions, track


def distance(points):
    return sum(math.dist(a[2], b[2]) for a, b in pairwise(points))


def stop_deltas(tag, runs):
    last = [{visit: xyz for visit, _, xyz in run if visit} for run in runs]
    common = set.intersection(*(set(samples) for samples in last))
    if not common:
        raise ValueError(f"{tag}: no common visits")
    differences = [
        max(math.dist(last[0][i], samples[i]) for i in common) for samples in last[1:]
    ]
    return f"{len(common)} | {differences[0]:.1f} | {differences[1]:.1f}"


def report(traces):
    stops, stock, _ = traces[0]
    for itinerary, positions, _ in traces[1:]:
        if stops != itinerary:
            raise ValueError("itineraries differ")
        if stock.keys() - positions.keys():
            raise ValueError(f"missing stock actors {stock.keys() - positions.keys()}")
    print(
        "pawn | samples/last visit/travel (stock, repeat, expanded) | initial spread"
        " | common visits | max stock drift | max expanded drift"
    )
    for tag in sorted(stock):
        runs = [positions[tag] for _, positions, _ in traces]
        if any(len({s[1] for s in run}) != 1 for run in runs):
            raise ValueError(f"ambiguous tag {tag}")
        parts = [f"{len(run)}/{run[-1][0]}/{distance(run):.1f}" for run in runs]
        spread = max(math.dist(runs[0][0][2], run[0][2]) for run in runs)
        print(tag, *parts, f"{spread:.1f}", stop_deltas(tag, runs), sep=" | ")


def check_objectives(path):
    """Check Lighthouse's three primary outcomes and subsequent extraction."""
    text = path.read_text(encoding="utf-8", errors="replace")
    outcomes = re.findall(
        r"TraceObjectives: RemoveObjectiveFromMission id 'OBJ_01_P_(\d+)' status=(\d+)",
        text,
    )
    expected = {"10": "1", "20": "2", "30": "1", "40": "1"}
    # The rescue is cancelled when the player discovers Morgenholt.
    if (
        len(outcomes) != len(expected)
        or dict(outcomes) != expected
        or outcomes[-1][0] != "40"
    ):
        raise ValueError(
            f"{path}: incomplete or out-of-order Lighthouse outcomes {outcomes}"
        )
    print(path.name, "primary objectives and extraction verified")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stock", type=Path)
    parser.add_argument("repeat", type=Path)
    parser.add_argument("expanded", type=Path)
    parser.add_argument(
        "--require-extraction",
        action="store_true",
        help="also require all three primary outcomes and extraction in every log",
    )
    parser.add_argument(
        "--positions",
        action="store_true",
        help="compare sampled positions at visit one instead of steering hook samples",
    )
    args = parser.parse_args()
    runs = [(args.stock, False), (args.repeat, False), (args.expanded, True)]
    traces = [load(path, edited, args.positions) for path, edited in runs]
    report(traces)
    if args.require_extraction:
        for path, _ in runs:
            check_objectives(path)
    track, repeat, expanded = (route for _, _, route in traces)
    source = "positions" if args.positions else "steering"
    print(f"Stefano first visit {source}, ordered separation in game units")
    for label, other in (("repeat", repeat), ("expanded", expanded)):
        if not track or not other:
            raise ValueError(f"Missing Stefano {source} samples for {label} comparison")
        print(label, f"{separation(track, other):.1f}", track[-1][1], other[-1][1])
        length, deviation = common_distance(track, other)
        if length == 0:
            raise ValueError(f"No common travel for {label} comparison")
        print(f"shared {length:.1f} units: {deviation:.1f}")
        if length > 500:
            head = [shared_prefix(samples, 500) for samples in (track, other)]
            print("first 500", f"{separation(*head):.1f}")


if __name__ == "__main__":
    main()
