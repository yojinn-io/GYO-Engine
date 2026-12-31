#!/usr/bin/env python3
"""Makes the pictures of the eyes that open in the black hole (v8-product-pvp-black-hole-eyes).

    python3 -B games/object_fps_pvp/skies-src/black_hole_eyes.py [sky id]

Drawing an eye stroke by stroke is far too slow for a shader, so shaders/black_hole_sky.hlsl reads them from three
pictures, written next to skies/skies.json:
  <sky id>_eyes.png        eight eyes side by side, each drawn three times over (the shader takes turns: the hand is never
                           still): red the lids and lashes wide open, green the iris and pupil, blue the blood that has run.
                           Each is the root of the light. Below them, in red, the large dim eyes behind, a panorama
  <sky id>_eyes_table.png  a row for each eye: where it is, its size and turn, when it opens, which of the eight it is
  <sky id>_eyes_index.png  a panorama: the one or two eyes a direction may belong to (their rows from 1; 0: none), so a
                           pixel looks at two eyes at most, however many there are
Reads where the hole is and when the surge is at its top (skies.json and the material file). Everything is computed here.
Standard library only; some minutes on four cores. Not part of the build: run it when a number or a formula changes.
"""
import functools, json, math, pathlib, sys
from multiprocessing import Pool

from black_hole_sky import SKIES, filtered, hash_at, smooth, write_png

CELL = (320, 256)            # of the picture of the eight: a column for each, a row for each time it is drawn
AGAIN = 3
BEHIND = (2560, 512)         # the panoramas reach from straight up to LOWEST degrees under the horizon
INDEX = (1024, 512)
LOWEST = 12.0
# What makes the eight differ: four numbers from 0 to 1 (a ring or a blot, a fold over it, a line under it, a corner).
# The first three bleed; what bleeds is drawn at its own turn, for the blood runs down the world.
KINDS = ((.19, .30, .70, .10), (.50, .55, .20, .20), (.81, .80, .90, .30), (.35, .20, .55, .50),
         (.60, .70, .15, .65), (.75, .90, .80, .80), (.15, .45, .25, .95), (.90, .65, .95, .42))
BLEEDING = 3
# How many of them have begun to open, by the seconds from the limit; an eye takes TAKES of it to open.
OPENING = ((-12.4, 0.0), (-11, .13), (-8, .25), (-5, .46), (-2, .76), (0, .92), (1, 1.0))
TAKES = 0.12
# Three grids of eyes, the first the large ones: degrees to a cell, a seed, the grid's turn.
GRIDS = ((21, 100, 0), (10.4, 120, .4545), (7.4, 127, 1.1))
BEHIND_GRID = (17.0, 90, 0.2)

SIZE = 4.5                   # the drawn eye's half width in degrees: how thick a stroke is against it
STROKE = min(max(0.024 * SIZE, 0.070), 0.19)
SOFT = SIZE / 200


# ---- The crayon

@functools.lru_cache(1 << 16)
def rough(x, seed):
    i = math.floor(x)
    f = x - i
    a = hash_at(i, seed, 7)
    return a + (hash_at(i + 1, seed, 7) - a) * f * f * (3 - 2 * f) - 0.5


def noise2(x, y, seed):
    i, j = math.floor(x), math.floor(y)
    x, y = x - i, y - j
    x, y = x * x * (3 - 2 * x), y * y * (3 - 2 * y)
    a, b = hash_at(i, j, seed), hash_at(i, j + 1, seed)
    a += (hash_at(i + 1, j, seed) - a) * x
    b += (hash_at(i + 1, j + 1, seed) - b) * x
    return a + (b - a) * y


def wax(off, half, grain):
    """A stroke: off from its middle, half its width; the grain eats its edge most."""
    edge = half * (0.55 + 0.95 * grain)
    return smooth(edge + 0.6 * SOFT, edge - 0.6 * SOFT - 0.25 * half, abs(off)) * min(1.0, half / (0.55 * SOFT))


def upper(x): return 0.57 * (1 - x * x) * (1 + 0.16 * x)
def lower(x): return -0.40 * (1 - x * x) * (1 - 0.18 * x)


def lids(x, y, grain, seed, again, h):
    """Where a half width is 1 and the eye's middle 0: the lids, a fold, the corner and the lashes."""
    up, low, line = upper(x), lower(x), 0.0
    if abs(x) < 1.10:
        slope, on = 1 / math.sqrt(1 + 1.1 * x * x), smooth(1.10, 1.04, abs(x))
        # The upper lid is gone over more than once, the lower too, never quite in the same place.
        for k in range(4):
            shift = 0.12 * rough(x * 1.9 + 11 * k, seed + k) + 0.035 * rough(x * 7, again + k) + 0.038 * (k - 1.5)
            begin = -1.05 + 0.9 * (k & 1) * hash_at(k, seed, 3)
            end = 1.05 - 0.9 * (k >> 1) * hash_at(k, seed, 4)
            part = on * (smooth(begin, begin + 0.1, x) * smooth(end, end - 0.1, x) if k else 1.0)
            line = max(line, part * wax((y - up - shift) * SIZE * slope, STROKE * (0.85 if k else 1.55), grain))
            if k < 3: line = max(line, part * wax((y - low - shift) * SIZE * slope, STROKE * (0.65 if k else 1.0), grain))
    if h[1] >= 0.62:
        line = max(line, wax((y - up * 1.02 - 0.17 - 0.05 * rough(x * 3, again + 9)) * SIZE, STROKE * 0.55, grain)
                   * smooth(-0.62, -0.45, x) * smooth(0.95, 0.75, x))
    if h[2] >= 0.5:
        line = max(line, wax((y - low + 0.20 - 0.06 * rough(x * 2, again + 8)) * SIZE, STROKE * 0.45, grain) * smooth(0.55, 0.35, abs(x + 0.1)))
    if h[3] >= 0.45: line = max(line, wax((math.hypot(x + 1.02, y - 0.01) - 0.075) * SIZE, STROKE * 0.65, grain))
    # Lashes: a comb laid along each lid, fanned out and bent.
    for under in (0, 1):
        out = low - y if under else y - up
        if not -0.03 <= out <= 0.80: continue
        root = x / (1 + 0.80 * out) - (0.3 if under else 0.75) * out * out * (1 if x > -0.35 else -1)
        dense = 2.7 if under else 3.7
        n = root * dense + 40
        i = math.floor(n)
        a, b = hash_at(i, seed, 21 + under), hash_at(i, seed, 31 + under)
        long = 0.12 + 0.22 * a if under else 0.24 + 0.44 * a * a + 0.10 * b
        if abs(root) > 0.98 or b < (0.30 if under else 0.10): continue
        across = (n - i - 0.5 - 0.75 * (b - 0.5) + 0.8 * (a - 0.5) * out + 0.10 * rough(out * 9, again + i)) / dense
        line = max(line, wax(across * SIZE, STROKE * (0.95 - 0.55 * out / long), grain) * smooth(1.0, 0.93, out / long))
    return line


def iris(x, y, grain, seed, again, h):
    """Round the pupil: the strokes, and the dim red between them."""
    r, turn = math.hypot(x, y), math.atan2(y, x)
    if h[2] > 0.38:                 # a ring gone round three times, and a dot
        line = wax(r * SIZE, max(0.055 * SIZE, STROKE), grain)
        for k in range(3):
            r_k = math.hypot(x + 0.075 * rough(k * 3.7, seed + 40), 0.92 * (y + 0.075 * rough(k * 5.1, seed + 41)))
            off = r_k - 0.275 - 0.034 * (k - 1) - 0.075 * rough(turn * 1.3 + 5, seed + 50 + k) - 0.03 * rough(turn * 3 + 5, again + 53 + k)
            line = max(line, wax(off * SIZE, STROKE * 0.80, grain))
        return line, 0.075 * smooth(0.30, 0.22, r) * (h[1] >= 0.5)
    # a scribbled blot, and a few strokes round it
    line = wax((r + 0.05 * rough(turn * 2 + 5, again + 60)) * SIZE, 0.125 * SIZE, 0.35 + 0.65 * grain)
    if hash_at(math.floor(turn * 2.2 + 9), seed, 62) >= 0.52:
        line = max(line, wax((r - 0.25 - 0.05 * rough(turn * 2, again + 61)) * SIZE, STROKE * 0.45, grain))
    return line, 0.055 * smooth(0.42, 0.10, r)


def blood(x, y, across, height, turn, grain, seed, h):
    """Along the lower lid, then down the world (across, height), thinner, and at last in drops."""
    low = lower(x)
    line = (smooth(low - 0.17 * (0.35 + rough(x * 5, seed + 70) + 0.5), low + 0.02, y) * smooth(low + 0.05, low, y)
            * smooth(0.62, 0.30, abs(x + 0.12)) * (0.6 + 0.4 * grain))
    c, s = math.cos(turn), math.sin(turn)
    for k in range(3):
        a, b = hash_at(k, seed, 71), hash_at(k, seed, 72)
        at = -0.42 + 0.30 * k + 0.26 * (a - 0.3)
        lid = -0.36 * (1 - at * at) - 0.05
        at, lid = c * at - s * lid, s * at + c * lid
        long, down = 1.05 + 0.55 * b if k == int(3 * h[1]) else 0.65 * b, lid - height
        if long < 0.12 or not -0.03 <= down <= long: continue
        t, drop = down / long, math.floor(height * 13)
        middle = 2 * (height * 13 - drop) - 1
        thick = (0.085 * (1 - max(t, 0.0)) ** 4 + 0.022 + 0.016 * hash_at(drop, seed, 78)) * SIZE
        thick *= 1 + (1.25 * math.sqrt(max(1 - middle * middle, 0.0)) - 1) * smooth(0.35, 0.65, t)
        if hash_at(drop, seed, 75 + k) + 0.02 < 0.85 * smooth(0.35, 0.95, t): continue
        line = max(line, wax((across - at - 0.05 * rough(height * 2.5, seed + 73 + k)) * SIZE, thick, 0.3 + 0.7 * grain))
    return line


def drawn(job):
    """One channel of one cell, each texel the mean of four: the frames are the shader's (black_hole_sky.hlsl, EyeLight)."""
    kind, again, channel = job
    h, seed = KINDS[kind], int(KINDS[kind][0] * 9999)
    if channel == 2 and kind >= BLEEDING: return bytes(CELL[0] * CELL[1])
    turn = (h[0] - 0.5) * 0.9 if kind < BLEEDING else 0.0
    c, s = math.cos(turn), math.sin(turn)
    out = bytearray()
    for row in range(CELL[1]):
        for column in range(CELL[0]):
            total = 0.0
            for part in range(4):
                u, v = (column + 0.25 + 0.5 * (part & 1)) / CELL[0], (row + 0.25 + 0.5 * (part >> 1)) / CELL[1]
                if channel == 2:
                    across, height = 2 * u - 1, 0.2 - 2.4 * v
                    x, y = c * across + s * height, -s * across + c * height
                else:
                    x, y = (3.2 * u - 1.6, 1.45 - 2.4 * v) if channel == 0 else (u - 0.5, 0.5 - v)
                    across, height = c * x - s * y, s * x + c * y
                gx, gy = across * SIZE + 40 * kind, height * SIZE + 40 * again
                grain = 0.62 * noise2(gx * 5.2, gy * 5.2, 85) + 0.38 * noise2(gx * 11, gy * 11, 86)
                waxed, dim = 0.30 + 0.70 * smooth(0.22, 0.50, grain), 0.0
                if channel == 0: line = lids(x, y, grain, seed, seed + 13 * again, h)
                elif channel == 1: line, dim = iris(x, y, grain, seed, seed + 13 * again, h)
                else: line = blood(x, y, across, height, turn, grain, seed, h)
                total += math.sqrt(min(line * waxed + dim / 1.75, 1.0))
            out.append(round(255 * total / 4))
    return bytes(out)


# ---- Where the eyes are. The sky as two planes laid on it, one at the hole and one behind the viewer; degrees.

dot = lambda a, b: a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
cross = lambda a, b: (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def unit(a):
    long = math.sqrt(dot(a, a))
    return tuple(v / long for v in a)


class Planes:
    def __init__(self, yaw, elevation):
        yaw, elevation = math.radians(yaw), math.radians(elevation)
        self.hole = (math.cos(elevation) * math.sin(yaw), math.sin(elevation), math.cos(elevation) * math.cos(yaw))
        self.up = unit(tuple((k == 1) - self.hole[k] * self.hole[1] for k in range(3)))
        self.right = cross(self.up, self.hole)

    def toward(self, p, behind):
        far = max(math.hypot(*p), 1e-4)
        side, s = -1 if behind else 1, math.sin(math.radians(far)) / far
        return tuple(side * math.cos(math.radians(far)) * self.hole[k] + s * (p[0] * self.right[k] + side * p[1] * self.up[k]) for k in range(3))

    def up_at(self, p, behind):
        """The world's up on the plane there: the eyes stand on it, and the blood runs down."""
        d = self.toward(p, behind)
        x = [a - b for a, b in zip(self.toward((p[0] + 0.5, p[1]), behind), d)]
        y = [a - b for a, b in zip(self.toward((p[0], p[1] + 0.5), behind), d)]
        way = x[1] / dot(x, x), y[1] / dot(y, y) + 1e-5
        return way[0] / math.hypot(*way), way[1] / math.hypot(*way)


def cell_of(p, grid):
    size, seed, turned = grid
    c, s = math.cos(turned), math.sin(turned)
    row = math.floor((s * p[0] + c * p[1]) / size)
    return math.floor((c * p[0] - s * p[1]) / size + 0.5 * (abs(row) % 2) + 0.4 * hash_at(row, 5, seed)), row


def eye_in(cell, grid, planes, behind):
    """The one eye of a grid's cell, wholly within it."""
    size, seed, turned = grid
    c, s = math.cos(turned), math.sin(turned)
    back = lambda m: (c * m[0] + s * m[1], -s * m[0] + c * m[1])
    h = [hash_at(*cell, seed + k) for k in range(4)]
    m = (cell[0] + 0.5 - 0.5 * (abs(cell[1]) % 2) - 0.4 * hash_at(cell[1], 5, seed)) * size, (cell[1] + 0.5) * size
    up, bleeds = planes.up_at(back(m), behind), h[3] < 0.36
    half = 0.23 + 0.09 * h[1] if bleeds else 0.20 + 0.17 * h[1] ** 2 + 0.03 * h[2]
    room = 0.49 - 1.12 * half, max(0.49 - half, 0.0)
    # What bleeds is at the top of its cell: the blood has the rest.
    off = ((room[1] * (c * up[0] - s * up[1]), room[1] * (s * up[0] + c * up[1])) if bleeds
           else ((h[2] - 0.5) * 2 * room[0], (h[0] * 31 % 1 - 0.5) * 2 * room[1]))
    return {'at': back((m[0] + off[0] * size, m[1] + off[1] * size)), 'size': half * size, 'h': h, 'bleeds': bleeds, 'up': up,
            'turn': (h[0] - 0.5) * (0.9 if bleeds else 2.7)}


def clear_of(e, other):
    away = [(e['at'][k] - other['at'][k]) / (other['size'] * 1.22 + e['size']) for k in (0, 1)]
    down = away[0] * other['up'][0] + away[1] * other['up'][1]
    if other['bleeds'] and down < 0: away = [away[k] - 0.38 * down * other['up'][k] for k in (0, 1)]
    return math.hypot(*away) > 1


def eyes_of(planes):
    eyes = []
    for behind in (0, 1):
        grids = [(size, seed + 100 * behind, turned) for size, seed, turned in GRIDS]
        for n, grid in enumerate(grids):
            reach = int(135 / grid[0])
            for cell in ((x, y) for y in range(-reach, reach + 1) for x in range(-reach, reach + 1)):
                e = eye_in(cell, grid, planes, behind)
                if math.hypot(*e['at']) + 1.1 * e['size'] > 88: continue
                if not all(clear_of(e, eye_in(cell_of(e['at'], over), over, planes, behind)) for over in grids[:n]): continue
                q = e['at']         # moved a little, so that no row of them is straight
                for _ in range(8): q = (e['at'][0] - 0.9 * math.sin(q[1] * 0.19 + 1), e['at'][1] - 0.9 * math.sin(q[0] * 0.17))
                e['way'] = planes.toward(q, behind)
                e['share'] = min(0.8 * ((e['h'][2] * 17 + e['h'][0]) % 1) + (0.08 if n else 0), 1)
                if math.degrees(math.asin(e['way'][1])) > -LOWEST - e['size']: eyes.append(e)
    for e in eyes:
        h, e['flip'] = e['h'], e['h'][1] * 7 % 1 > 0.5
        ring = h[2] > 0.38
        if e['bleeds']:
            e['kind'] = 1 if not ring else 0 if e['turn'] * (-1 if e['flip'] else 1) < 0 else 2
            e['turn'] = (KINDS[e['kind']][0] - 0.5) * 0.9
        else:
            e['kind'] = (3, 5, 7)[int(h[0] * 2.999)] if ring else (4, 6)[int(h[0] * 1.999)]
            e['turn'] *= -1 if e['flip'] else 1
    return eyes


def seconds_at(share):
    """When so many have begun, in seconds from the limit."""
    for (a, low), (b, high) in zip(OPENING, OPENING[1:]):
        if share <= high: return a + (b - a) * (share - low) / (high - low)
    return OPENING[-1][0]


def two(v):
    if not 0 <= v <= 1: raise ValueError(f'{v} does not fit the table: another scale for it, here and in the shader')
    return bytes(divmod(round(v * 65535), 256))


def table_row(e, top, doubles):
    """Four texels. The moments are how often the surge has still to double: the shader's clock is the surge itself."""
    begins, open_at = ((top - seconds_at(share / (1 + TAKES))) / doubles for share in (e['share'], e['share'] + TAKES))
    return (b''.join(two(v / 2 + 0.5) for v in e['way']) + two(e['size'] / 16) + two((e['turn'] + 4) / 8) + two(begins / 10)
            + bytes([round((begins - open_at) / 2 * 255), e['kind'] + 8 * e['flip'], round(e['h'][0] * 255), round(e['h'][1] * 255)]))


def index_rows(eyes):
    width, height = INDEX
    owners = [[] for _ in range(width * height)]
    down = 90 + LOWEST
    for n, e in enumerate(eyes):
        w = e['way']
        right = unit((w[2], 0, -w[0]))
        up = cross(w, right)
        c, s = math.cos(e['turn']), math.sin(e['turn'])
        above, round_at = math.degrees(math.asin(w[1])), math.degrees(math.atan2(w[0], w[2]))
        reach, more = 2.4 * e['size'] + 1, 0.35 / e['size']
        for y in range(max(0, int((90 - above - reach) / down * height)), min(height, int((90 - above + reach) / down * height) + 2)):
            here = 90 - (y + 0.5) / height * down
            wide = 180 if abs(here) + reach > 89 else math.degrees(math.asin(min(1, math.sin(math.radians(reach)) / math.cos(math.radians(here)))))
            first, last = math.floor((round_at - wide) / 360 * width + width / 2), math.ceil((round_at + wide) / 360 * width + width / 2)
            if last - first >= width: first, last = 0, width - 1
            level, sine = math.cos(math.radians(here)), math.sin(math.radians(here))
            for x in range(first, last + 1):
                angle = ((x + 0.5) / width - 0.5) * 2 * math.pi
                d = level * math.sin(angle), sine, level * math.cos(angle)
                if dot(d, w) < 0.5: continue
                across, over = math.degrees(dot(d, right)) / e['size'] * (-1 if e['flip'] else 1), math.degrees(dot(d, up)) / e['size']
                q = c * across + s * over, -s * across + c * over
                if (abs(q[0]) < 1.5 + more and -0.85 - more < q[1] < 1.2 + more) or (e['bleeds'] and abs(across) < 0.7 + more and -2.05 - more < over < 0):
                    owners[y * width + x % width].append((math.hypot(*q), n))
    rows = []
    for y in range(height):
        row = bytearray()
        for own in owners[y * width:(y + 1) * width]:
            own = sorted(own)[:2]       # more than two: the ones it is nearest the middle of, so that no eye has a hole in it
            row += b''.join(bytes(divmod(n + 1, 256)) for _, n in own) + bytes(4 - 2 * len(own))
        rows.append(bytes(row))
    return rows


# ---- Behind them: large, dim and smeared, no lashes

def behind_row(job):
    y, planes = job
    width, height = BEHIND
    out = bytearray()
    level = unit((planes.hole[0], 0, planes.hole[2]))
    for x in range(width):
        total = 0.0
        for part in range(4):
            azimuth = ((x + 0.25 + 0.5 * (part & 1)) / width - 0.5) * 2 * math.pi
            above = 90 - (y + 0.25 + 0.5 * (part >> 1)) / height * (90 + LOWEST)
            flat = math.cos(math.radians(above))
            d = flat * math.sin(azimuth), math.sin(math.radians(above)), flat * math.cos(azimuth)
            along = dot(d, planes.hole)
            behind = along < 0
            across, up = dot(d, planes.right), dot(d, planes.up)
            far = math.degrees(math.acos(min(abs(along), 1.0))) / max(math.hypot(across, up), 1e-5)
            p = across * far, up * far * (-1 if behind else 1)
            b = p[0] + 1.6 * rough(p[1] * 0.35, 81), p[1] + 1.6 * rough(p[0] * 0.35, 82)
            grid = BEHIND_GRID[0], BEHIND_GRID[1] + 100 * behind, BEHIND_GRID[2]
            e = behind_eye(cell_of(b, grid), grid, planes, behind)
            light = 0.0
            if e['h'][1] >= 0.30 and math.hypot(*e['at']) + e['size'] <= 88:
                v = (b[0] - e['at'][0]) / e['size'], (b[1] - e['at'][1]) / e['size']
                v = e['up'][1] * v[0] - e['up'][0] * v[1], e['up'][0] * v[0] + e['up'][1] * v[1]
                c, s = math.cos(e['turn']), math.sin(e['turn'])
                v = c * v[0] + s * v[1], -s * v[0] + c * v[1]
                bow, r = 1 - v[0] ** 2, math.hypot(*v)
                if abs(v[0]) <= 1.05: light = max(smooth(0.19, 0.09, abs(v[1] - 0.5 * bow)), smooth(0.17, 0.07, abs(v[1] + 0.42 * bow)))
                light = max(light, smooth(0.18, 0.08, abs(r - 0.27)), smooth(0.12, 0.04, r))
            around = math.degrees(math.atan2(across, dot(d, level)))
            smear = (smooth(0.60, 0.72, noise2(around * 0.19, above * 0.075, 83)) * smooth(0.25, 0.60, noise2(around * 1.5, above * 0.16, 84))
                     * smooth(80, 60, above) * smooth(180, 172, abs(around)))
            total += math.sqrt(max(light * 0.95, smear * 0.75))
        out.append(round(255 * total / 4))
    return bytes(out)


@functools.lru_cache(1 << 12)
def behind_eye(cell, grid, planes, behind): return eye_in(cell, grid, planes, behind)


# ---- All of it

def write(path, width, rows):
    write_png(path, width, [filtered(row, before) for row, before in zip(rows, [bytes(4 * width)] + rows[:-1])])


def main():
    wanted = sys.argv[1] if len(sys.argv) > 1 else 'kiriyu_black_hole'
    sky = next(each for each in json.loads((SKIES / 'skies.json').read_text())['skies'] if each['id'] == wanted)
    same = json.loads((SKIES / f'{wanted}.material.json').read_text())['parameters']
    after = sky['after_limit']
    same.update(sky['course'][-1]['parameters'])        # where the hole is as they open
    planes = Planes(same['yaw'], same['elevation'])
    eyes = eyes_of(planes)
    print(len(eyes), 'eyes')
    # When the shader's clock is 1: its number goes on past it, so that what comes after may last longer.
    surge = after['surge']
    top = round(after['seconds'] * after['course'][-1]['at'] - surge['doubles_seconds'] * math.log2(surge['parameters']['eyes']), 3)
    write(SKIES / f'{wanted}_eyes_table.png', 4, [table_row(e, top, surge['doubles_seconds']) for e in eyes])
    write(SKIES / f'{wanted}_eyes_index.png', INDEX[0], index_rows(eyes))
    with Pool(4) as pool:
        cells = pool.map(drawn, [(kind, again, channel) for again in range(AGAIN) for kind in range(len(KINDS)) for channel in range(3)], chunksize=1)
        behind = pool.map(behind_row, [(y, planes) for y in range(BEHIND[1])], chunksize=4)
    rows, width = [], CELL[0] * len(KINDS)
    for y in range(CELL[1] * AGAIN):
        row, first = bytearray(b'\xff' * (4 * width)), y // CELL[1] * len(KINDS) * 3
        for channel in range(3):
            at = y % CELL[1] * CELL[0]
            row[channel::4] = b''.join(cells[first + kind * 3 + channel][at:at + CELL[0]] for kind in range(len(KINDS)))
        rows.append(bytes(row))
    rows += [bytes(v for light in row for v in (light, 0, 0, 255)) for row in behind]
    write(SKIES / f'{wanted}_eyes.png', width, rows)


if __name__ == '__main__':
    main()
