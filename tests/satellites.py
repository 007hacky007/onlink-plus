"""The same arithmetic as in the game, read from its own numbers: where a satellite is, and when it passes."""

import math
import re

from modtools.inputs import workspace

SRC = workspace() / "private/uplink/uplink/src"
WIDTH = 594
GOLDEN = 0.618034


def number(name):
    """A constant of the game."""
    text = (SRC / "game/data/satellitedata.h").read_text("latin-1")
    return float(re.search(rf"#define\s+{name}\s+(-?[\d.]+)", text).group(1))


def table(name):
    """The rows of a table of the game, as texts and numbers."""
    text = (SRC / "game/data/satellitedata.cpp").read_text("latin-1")
    body = re.search(rf"\b{name} \[[^\]]*\] = \{{(.*?)\n\}};", text, re.S).group(1)
    rows = re.findall(r"\{([^{}]*)\}", re.sub(r"//.*", "", body))
    cells = [[c.strip() for c in row.split(",") if c.strip()] for row in rows]
    return [[c.strip('"') if '"' in c else float(c.rstrip("f")) for c in row] for row in cells]


def position(slot, seconds):
    period, direction, middle, height, offset = table("SATELLITE_ORBITS")[slot]
    u = seconds / period + offset
    x = WIDTH * (u % 1)
    return (x if direction > 0 else (WIDTH - x) % WIDTH), middle + height * math.sin(2 * math.pi * (GOLDEN * u + 3 * offset))
