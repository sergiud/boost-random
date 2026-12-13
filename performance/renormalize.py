#!/usr/bin/env python3
# Copyright Sergiu Deitsch 2025-2026
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# http://www.boost.org/LICENSE_1_0.txt)

"""Adds generators to the speed table of the documentation.

The speeds in ``doc/performance_data.qbk`` were measured on another machine
and are relative to the fastest generator of that run. Rather than
regenerating the whole table with ``generate_table``, this script measures
new generators against a reference generator whose speed the table already
documents, mt19937 by default, and scales them to that documented speed:

    speed(g) = speed(reference) * time(reference) / time(g)

where the times are the ``nsec/loop`` values that ``random_speed`` prints.
The result is truncated to whole percent as ``generate_table`` does.

Usage::

    ./random_speed 10000000 | python3 renormalize.py --data ../doc/performance_data.qbk
"""

import argparse
import re
import sys
from pathlib import Path
from typing import Final, TextIO

GENERATOR_LINE: Final[re.Pattern[str]] = re.compile(
    r"(?:fixed-range )?([^:]+): (\d+(?:\.\d+)?) nsec/loop = \d+(?:\.\d+)? CPU cycles"
)
SPEED_TEMPLATE: Final[re.Pattern[str]] = re.compile(
    r"^\[template (\w+)_speed\[\] (\d+)%\]$", re.MULTILINE
)
# random_speed prints the distributions after the generators, each line
# starting with this prefix.
DISTRIBUTIONS_PREFIX: Final[str] = "counting "
# The loop overhead that random_speed measures under this name.
COUNTING: Final[str] = "counting"
PERCENT: Final[int] = 100


def parse_timings(stream: TextIO) -> dict[str, float]:
    """Return the time per random number of each generator in nanoseconds."""
    timings: dict[str, float] = {}
    for line in stream:
        line = line.rstrip("\n")
        if line.startswith(DISTRIBUTIONS_PREFIX):
            break
        match = GENERATOR_LINE.fullmatch(line)
        if match and match.group(1) != COUNTING:
            timings[match.group(1)] = float(match.group(2))
    return timings


def read_speeds(text: str) -> dict[str, int]:
    """Return the documented speed in percent by template name."""
    return {match.group(1): int(match.group(2)) for match in SPEED_TEMPLATE.finditer(text)}


def template_name(name: str) -> str:
    """Return the template name that generate_table derives from a generator."""
    return re.sub(r"\W", "_", name)


def renormalize(
    timings: dict[str, float], reference: str, reference_speed: int
) -> dict[str, int]:
    """Scale the inverse times to the documented speed of the reference."""
    if reference not in timings:
        raise KeyError(f"no timing of the reference generator {reference}")
    reference_time = timings[reference]
    return {
        name: int(reference_speed * reference_time / time)
        for name, time in timings.items()
    }


def update_speeds(text: str, speeds: dict[str, int]) -> str:
    """Replace the speeds of the named templates and append missing ones."""
    remaining = dict(speeds)

    def replace(match: re.Match[str]) -> str:
        name = match.group(1)
        if name not in remaining:
            return match.group(0)
        return f"[template {name}_speed[] {remaining.pop(name)}%]"

    updated = SPEED_TEMPLATE.sub(replace, text)
    if updated and not updated.endswith("\n"):
        updated += "\n"
    for name, speed in remaining.items():
        updated += f"[template {name}_speed[] {speed}%]\n"
    return updated


def main(argv: list[str], stream: TextIO) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument(
        "--data",
        type=Path,
        default=Path(__file__).resolve().parent.parent / "doc" / "performance_data.qbk",
        help="QuickBook file with the speed templates (default: %(default)s)",
    )
    parser.add_argument(
        "--reference",
        default="mt19937",
        help="generator whose documented speed anchors the scale (default: %(default)s)",
    )
    parser.add_argument(
        "--select",
        default="^(maxeqdist_)?well",
        help="regular expression of the generators to update (default: %(default)s)",
    )
    args = parser.parse_args(argv)

    text = args.data.read_text()
    documented = read_speeds(text)
    reference_template = template_name(args.reference)
    if reference_template not in documented:
        print(f"{args.data} documents no speed of {args.reference}", file=sys.stderr)
        return 1

    timings = parse_timings(stream)
    try:
        speeds = renormalize(timings, args.reference, documented[reference_template])
    except KeyError as error:
        print(error.args[0], file=sys.stderr)
        return 1

    selected = {
        template_name(name): speed
        for name, speed in speeds.items()
        if re.search(args.select, name)
    }
    args.data.write_text(update_speeds(text, selected))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:], sys.stdin))
