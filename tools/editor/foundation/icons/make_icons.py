#!/usr/bin/env python3
"""Writes icons.json next to this file: the editor's icons as lines, their curves already cut into points.

Every shape is written here by hand on a 22 x 22 grid; none comes from an icon library. A filled one goes round
clockwise, as Dear ImGui's anti-aliased fill needs.
"""
import json, math, pathlib, re

GRID, STROKE = 22, 1.6
# name: (an SVG path, filled)
ICONS = {
    # things to place
    "chest": ("M3 8h16v10H3zM3 8l2-4h12l2 4M9 8v4h4V8", 0),
    "door": ("M6 3h10v16H6zM13 11h.5", 0),
    "switch": ("M5 13h12v5H5zM11 13L15 4", 0),
    "condition": ("M4 6h6M4 16h6M10 6c5 0 5 10 0 10M14 11h5", 0),
    "monster": ("M5 19V9a6 6 0 0112 0v10l-3-2-3 2-3-2zM9 10h.5M13 10h.5", 0),
    "pickup": ("M11 3v9M7 9l4 4 4-4M4 18h14", 0),
    "extract": ("M4 4h9v14H4M10 11h9M16 8l3 3-3 3", 0),
    "spawn": ("M11 3a3 3 0 010 6 3 3 0 010-6M6 19c0-6 10-6 10 0", 0),
    "prop": ("M4 18V9l7-5 7 5v9zM11 4v14", 0),
    "target": ("M11 3.5a7.5 7.5 0 010 15 7.5 7.5 0 010-15M11 7.7a3.3 3.3 0 010 6.6 3.3 3.3 0 010-6.6M10.75 11h.5", 0),
    "merchant": ("M4 9h14l-1-5H5zM5 9v9h12V9M5 13h12", 0),
    "stash": ("M5 3h12v16H5zM5 8.3h12M5 13.6h12M10 5.7h2M10 11h2M10 16.3h2", 0),
    "deploy": ("M5 4h12v15H5zM11 8v7M8 11l3-3 3 3", 0),
    "quest_board": ("M3 4h16v11H3zM7 15v4M15 15v4M6 7h4v5H6zM13 8h3M13 11h3", 0),
    "unknown": ("M11 3l7 4v8l-7 4-7-4V7zM4 7l7 4 7-4M11 11v8", 0),
    # the window
    "play": ("M7 4l11 7-11 7z", 1),
    "search": ("M9.5 4a5.5 5.5 0 010 11 5.5 5.5 0 010-11M13.6 13.6L18.5 18.5", 0),
    "back": ("M18 11H4M9.5 5.5L4 11l5.5 5.5", 0),
    "forward": ("M4 11h14M12.5 5.5L18 11l-5.5 5.5", 0),
    "check": ("M4 11.5l5 5L18 6", 0),
    # the seven the fonts lack
    "reset": ("M4.9 7.6A7 7 0 114.2 12.6M4.9 3.4v4.2h4.2", 0),
    "key_option": ("M3 6h5l6 10h5M13 6h6", 0),
    "key_delete": ("M8 5h11v12H8l-5-6zM11 8.5l5 5M16 8.5l-5 5", 0),
    "collapsed": ("M8 5.5l6.5 5.5L8 16.5z", 1),
    "expanded": ("M5.5 8h11L11 14.5z", 1),
    "close": ("M5.5 5.5l11 11M16.5 5.5l-11 11", 0),
    "grip": ("".join(f"M{x-1.3} {y}a1.3 1.3 0 012.6 0 1.3 1.3 0 01-2.6 0z" for y in (5, 11, 17) for x in (8, 14)), 1),
}


def points(path):
    """The polylines of a path: [{"closed": bool, "points": [[x, y], ...]}]."""
    out, pos, start, line = [], (0.0, 0.0), (0.0, 0.0), None

    def finish(closed=False):
        nonlocal line
        if line and len(line) > 1:
            if closed and math.dist(line[0], line[-1]) < 1e-6: line.pop()
            out.append({"closed": closed, "points": [[round(x, 3), round(y, 3)] for x, y in line]})
        line = None

    for letter, body in re.findall(r"([A-Za-z])([^A-Za-z]*)", path):
        kind, rel = letter.upper(), letter.islower()
        if kind == "Z":
            finish(True); pos = start; continue
        size = {"M": 2, "L": 2, "H": 1, "V": 1, "C": 6, "A": 7}[kind]
        nums, at = [], 0
        while True:
            # the two flags of an arc are one digit each, written without a space
            flag = kind == "A" and len(nums) % 7 in (3, 4)
            m = re.compile(r"[\s,]*([01])" if flag else r"[\s,]*(-?(?:\d+\.?\d*|\.\d+))").match(body, at)
            if not m: break
            nums.append(float(m[1])); at = m.end()
        assert not body[at:].strip() and len(nums) % size == 0, (path, letter, body)
        for i in range(0, len(nums), size):
            n = nums[i:i + size]; ox, oy = pos if rel else (0.0, 0.0)
            if kind == "M" and i == 0:
                finish(); pos = start = (ox + n[0], oy + n[1]); line = [pos]; continue
            if line is None: line = [pos]
            if kind in "ML": new = [(ox + n[0], oy + n[1])]
            elif kind == "H": new = [(ox + n[0], pos[1])]
            elif kind == "V": new = [(pos[0], oy + n[0])]
            elif kind == "C":
                p = [pos] + [(ox + n[j], oy + n[j + 1]) for j in (0, 2, 4)]
                new = [tuple((1-t)**3*p[0][k] + 3*(1-t)**2*t*p[1][k] + 3*(1-t)*t*t*p[2][k] + t**3*p[3][k] for k in (0, 1))
                       for t in (j / 16 for j in range(1, 17))]
            else: new = arc(pos, n[0], n[3], n[4], (ox + n[5], oy + n[6]))
            line += new; pos = new[-1]
    finish()
    return out


def arc(a, r, large, sweep, b):
    """Points of a circle's arc, one for each 15 degrees at most."""
    d = math.dist(a, b); r = max(r, d / 2)
    h = math.sqrt(max(r * r - d * d / 4, 0)) * (1 if large == sweep else -1)
    cx = (a[0] + b[0]) / 2 + h * (b[1] - a[1]) / d * 1
    cy = (a[1] + b[1]) / 2 - h * (b[0] - a[0]) / d * 1
    # SVG: with sweep the angle grows (clockwise on screen); pick the centre that gives the asked size
    for x, y in ((cx, cy), (a[0] + b[0] - cx, a[1] + b[1] - cy)):
        t0 = math.atan2(a[1] - y, a[0] - x); t = math.atan2(b[1] - y, b[0] - x) - t0
        t = t % (2 * math.pi) if sweep else -(-t % (2 * math.pi))
        if d >= 2 * r - 1e-9 or (abs(t) > math.pi) == bool(large): break
    n = max(2, math.ceil(abs(t) / math.radians(15)))
    return [(x + r * math.cos(t0 + t * j / n), y + r * math.sin(t0 + t * j / n)) for j in range(1, n)] + [b]


def main():
    rows = []
    for name, (path, filled) in ICONS.items():
        lines = points(path)
        assert all(0 <= c <= GRID for l in lines for p in l["points"] for c in p), name
        rows.append(f'  {json.dumps(name)}: {json.dumps({"filled": bool(filled), "lines": lines})}')
    text = f'{{"schema": "gyo.editor_icons", "version": 1, "grid": {GRID}, "stroke": {STROKE}, "icons": {{\n' + ",\n".join(rows) + "\n}}\n"
    pathlib.Path(__file__).with_name("icons.json").write_text(text, encoding="utf-8")


main()
