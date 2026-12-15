"""Compare named guard paths in two fresh Lighthouse TraceAI logs, in game units."""

import argparse
import math
import re
from collections import defaultdict
from itertools import pairwise
from pathlib import Path

SAMPLE = re.compile(
    r"TraceAI: pawn \d+ follows a path \((\d+) steps\) at (\S+) (\S+) (\S+) actor=(\S+)"
)


def checked_log(path, remake):
    text = path.read_text(encoding="utf-8", errors="replace")
    redirected = re.search(
        r"MapRemake: .* -> .*\\Maps\\Remake\\01_Lighthouse\.scl", text, re.IGNORECASE
    )
    if (
        bool(redirected) != remake
        or f"(enabled={int(remake)}, folder=Remake)" not in text
    ):
        raise ValueError(f"{path}: unexpected or missing map redirect evidence")
    return text


def read_paths(path, remake):
    text = checked_log(path, remake)
    paths = defaultdict(list)
    for count, x, y, z, actor in SAMPLE.findall(text):
        if actor == "unknown":
            raise ValueError(f"{path}: missing pawn name")
        paths[actor].append((int(count), (float(x), float(y), float(z))))
    if not paths:
        raise ValueError(f"{path}: no named TraceAI samples")
    return paths


def separation(a, b):
    """Discrete Fréchet distance allows different speeds while keeping sample order."""
    previous = [0.0] + [math.inf] * len(b)
    for _, point in a:
        row = [math.inf]
        for j, (_, other) in enumerate(b):
            closest = min(previous[j], previous[j + 1], row[-1])
            row.append(max(closest, math.dist(point, other)))
        previous = row
    return previous[-1]


def shared_prefix(samples, distance):
    """Stop at a fixed distance along the recorded path, interpolating the final segment."""
    result = samples[:1]
    for (_, start), sample in pairwise(samples):
        _, end = sample
        length = math.dist(start, end)
        if length >= distance:
            point = tuple(a + (b - a) * distance / length for a, b in zip(start, end))
            result.append((0, point))
            return result
        result.append(sample)
        distance -= length
    raise ValueError("requested distance exceeds the recorded path")


def path_length(samples):
    return sum(math.dist(a[1], b[1]) for a, b in pairwise(samples))


def common_distance(a, b):
    """Compare equal amounts of travel, trimming only the longer trace."""
    short, long = sorted((a, b), key=path_length)
    length = path_length(short)
    if length < path_length(long):
        long = shared_prefix(long, length)
    return length, separation(short, long)


def describe(samples):
    steps = sum(count for count, _ in samples)
    points = [point for _, point in samples]
    length = path_length(samples)
    print(
        f"{len(points)} samples, {steps} steps, {length:.1f} uu, "
        f"{points[0]} to {points[-1]}"
    )
    if not length:
        raise ValueError("no movement")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stock", type=Path)
    parser.add_argument("ramp", type=Path)
    parser.add_argument(
        "--prefix", type=float, help="also compare the first N game units"
    )
    args = parser.parse_args()
    if args.prefix is not None and not 0 < args.prefix < math.inf:
        parser.error("--prefix needs a positive finite distance")
    stock = read_paths(args.stock, False)
    ramp = read_paths(args.ramp, True)
    if stock.keys() != ramp.keys():
        raise ValueError(f"unmatched pawns: {stock.keys() ^ ramp.keys()}")
    for actor in sorted(stock):
        print(actor)
        print("  stock", end=" ")
        describe(stock[actor])
        print("  ramp ", end=" ")
        describe(ramp[actor])
        print(f"  ordered separation {separation(stock[actor], ramp[actor]):.1f} uu")
        endpoint = math.dist(stock[actor][-1][1], ramp[actor][-1][1])
        length, deviation = common_distance(stock[actor], ramp[actor])
        print(f"  endpoint distance {endpoint:.1f} uu")
        print(f"  shared travel {length:.1f} uu ordered separation {deviation:.1f} uu")
        if args.prefix:
            a = shared_prefix(stock[actor], args.prefix)
            b = shared_prefix(ramp[actor], args.prefix)
            print(
                f"  first {args.prefix:g} uu ordered separation {separation(a, b):.1f} uu"
            )


if __name__ == "__main__":
    main()
