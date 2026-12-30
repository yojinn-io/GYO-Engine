#!/usr/bin/env python3
"""Makes the pictures of a sky with a black hole (v8-product-pvp-black-hole-sky), from the game's own sky and data.

    python3 -B games/object_fps_pvp/skies-src/black_hole_sky.py [sky id]

Reads skies/skies.json (the sky's course), its material file (the numbers the course leaves out) and kiriyu_mist.hdr;
writes, next to them, <sky id>_sky.png (what shaders/black_hole_sky.hlsl draws) and <sky id>_<n>.hdr for the n-th light
of the course, from the first look that has it (what lights the scene: its .ibl recipes bake the diffuse and the specular
map from it).
Standard library only; a few minutes on four cores. Not part of the build: run it when the formulas, or the numbers of a
look, change. The formulas are the shader's (SkyLight), which says what each number is: change both together.
"""
import json, math, pathlib, struct, sys, zlib
from multiprocessing import Pool

SKIES = pathlib.Path(__file__).resolve().parents[3] / 'assets/object_fps_pvp/skies'
BASE = 'kiriyu_mist.hdr'
CLOUD_SIZE = 2.4             # how fine the clouds are: they are drawn into the picture
LIGHT_WIDTH = 256            # of the pictures the light is baked from, each texel the mean of FINER x FINER
FINER = 8
RING_SIDE, RING_SIDE_AT, ARCS_WIND = 0.55, math.radians(250), 1.6
TAU = 2 * math.pi


# ---- Radiance files and PNG

def read_hdr(path):
    data = path.read_bytes()
    at = data.index(b'\n\n') + 2
    end = data.index(b'\n', at)
    _, height, _, width = data[at:end].split()
    width, height, at = int(width), int(height), end + 1
    scale = [0.0] + [math.ldexp(1.0, e - 136) for e in range(1, 256)]
    rows = []
    for _ in range(height):
        at += 4
        planes = bytearray()
        while len(planes) < 4 * width:
            count = data[at]
            if count > 128:
                planes += data[at + 1:at + 2] * (count - 128)
                at += 2
            else:
                planes += data[at + 1:at + 1 + count]
                at += 1 + count
        red, green, blue, exponent = (planes[k * width:(k + 1) * width] for k in range(4))
        rows.append([((r + 0.5) * scale[e], (g + 0.5) * scale[e], (b + 0.5) * scale[e]) for r, g, b, e in zip(red, green, blue, exponent)])
    return rows


def write_hdr(path, rows):
    width, height = len(rows[0]), len(rows)
    out = bytearray(b'#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y %d +X %d\n' % (height, width))
    for row in rows:
        planes = [bytearray(), bytearray(), bytearray(), bytearray()]
        for texel in row:
            most = max(texel)
            fraction, exponent = math.frexp(most) if most > 1e-30 else (0.0, -128)
            for k in range(3):
                planes[k].append(min(255, int(texel[k] * fraction * 256 / most)) if fraction else 0)
            planes[3].append(exponent + 128)
        out += struct.pack('>BBH', 2, 2, width)
        for plane in planes:
            for start in range(0, width, 128):      # literal runs only
                run = plane[start:start + 128]
                out += bytes([len(run)]) + run
    path.write_bytes(out)


def filtered(row, before):
    """A PNG row by the filter whose bytes are the smallest (None, Sub, Up or Paeth), RGBA."""
    left = bytes(4) + row[:-4]
    corner = bytes(4) + before[:-4]
    def paeth(a, b, c):
        pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
        return a if pa <= pb and pa <= pc else b if pb <= pc else c
    tried = [(0, row), (1, bytes((x - a) & 255 for x, a in zip(row, left))), (2, bytes((x - b) & 255 for x, b in zip(row, before))),
             (4, bytes((x - paeth(a, b, c)) & 255 for x, a, b, c in zip(row, left, before, corner)))]
    kind, best = min(tried, key=lambda each: sum(v if v < 128 else 256 - v for v in each[1]))
    return bytes([kind]) + best


def write_png(path, width, rows):
    chunk = lambda kind, body: struct.pack('>I', len(body)) + kind + body + struct.pack('>I', zlib.crc32(kind + body))
    head = struct.pack('>IIBBBBB', width, len(rows), 8, 6, 0, 0, 0)
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', head) + chunk(b'IDAT', zlib.compress(b''.join(rows), 9)) + chunk(b'IEND', b''))


# ---- Noise: the shader's

def hash_at(x, y, z):
    h = (x * 374761393 + y * 668265263 + z * 2147483647) & 0xffffffff
    h = ((h ^ (h >> 13)) * 1274126177) & 0xffffffff
    return (h ^ (h >> 16)) / 4294967295.0


def noise(x, y, z):
    i, j, k = math.floor(x), math.floor(y), math.floor(z)
    x, y, z = x - i, y - j, z - k
    x, y, z = x * x * x * (x * (x * 6 - 15) + 10), y * y * y * (y * (y * 6 - 15) + 10), z * z * z * (z * (z * 6 - 15) + 10)
    def row(b, c):
        low = hash_at(i, j + b, k + c)
        return low + (hash_at(i + 1, j + b, k + c) - low) * x
    near, far = row(0, 0), row(0, 1)
    near += (row(1, 0) - near) * y
    far += (row(1, 1) - far) * y
    return near + (far - near) * z


def fbm(x, y, z, octaves):
    total, weight, sum_of = 0.0, 0.5, 0.0
    for _ in range(octaves):
        total += weight * noise(x, y, z)
        sum_of += weight
        weight *= 0.5
        x, y, z = (x * 0.8 - y * 0.6) * 2.03 + 5.1, (x * 0.6 + y * 0.8) * 2.03 + 11.3, z * 2.03 + 3.7
    return total / sum_of


def smooth(a, b, v):
    v = (v - a) / (b - a)
    return 0.0 if v <= 0 else 1.0 if v >= 1 else v * v * (3 - 2 * v)


def luminance(c):
    return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]


def cloud_at(x, y, z):
    """The clouds' shape along a direction, 0 to 1: a flat layer overhead, none below the horizon."""
    if y <= -0.02: return 0.0
    depth = max(y, 0.0) + 0.16
    return smooth(0.42, 0.66, fbm(x / depth * CLOUD_SIZE, z / depth * CLOUD_SIZE * 2.1, 4.2, 5)) * smooth(-0.02, 0.10, y)


# ---- The picture's rows

def picture_row(y):
    height = len(BASE_ROWS)
    row = BASE_ROWS[y]
    width = len(row)
    theta = math.pi * (y + 0.5) / height
    st, ct = math.sin(theta), math.cos(theta)
    out = bytearray()
    for x, light in enumerate(row):
        angle = TAU * ((x + 0.5) / width - 0.5)
        out += bytes(round(255 * -math.expm1(-v)) for v in light)
        out.append(round(255 * cloud_at(st * math.cos(angle), ct, -st * math.sin(angle))))
    return bytes(out[-4:] + out + out[:4])          # the other side's column on each side


# ---- A look's light: SkyLight, along every direction

def sampled(x, y, z):
    height, width = len(BASE_ROWS), len(BASE_ROWS[0])
    at_x = (0.5 + math.atan2(-z, x) / TAU) * width - 0.5
    at_y = min(max(math.acos(min(max(y, -1.0), 1.0)) / math.pi * height - 0.5, 0.0), height - 1.0)
    x0, y0 = math.floor(at_x), int(at_y)
    tx, ty = at_x - x0, at_y - y0
    top, bottom = BASE_ROWS[y0], BASE_ROWS[min(y0 + 1, height - 1)]
    a, b, c, d = top[x0 % width], top[(x0 + 1) % width], bottom[x0 % width], bottom[(x0 + 1) % width]
    return [(a[k] * (1 - tx) + b[k] * tx) * (1 - ty) + (c[k] * (1 - tx) + d[k] * tx) * ty for k in range(3)]


def light_row(job):
    """A row of LIGHT_WIDTH texels, each the mean of the FINER x FINER directions in it."""
    look, y = job
    p = look
    yaw, elevation = math.radians(p['yaw']), math.radians(p['elevation'])
    hx, hy, hz = math.cos(elevation) * math.sin(yaw), math.sin(elevation), math.cos(elevation) * math.cos(yaw)
    long = math.sqrt(1 - hy * hy)
    ux, uy, uz = -hx * hy / long, (1 - hy * hy) / long, -hz * hy / long
    rx, ry, rz = uy * hz - uz * hy, uz * hx - ux * hz, ux * hy - uy * hx
    width = LIGHT_WIDTH * FINER
    texel_angle = 360.0 / width
    radius, lens2, dark, mid, hot = p['radius'], p['lens'] ** 2, p['ramp_dark'], p['ramp_mid'], p['ramp_hot']
    disc = max(radius, 0.0001)
    row = [[0.0, 0.0, 0.0] for _ in range(LIGHT_WIDTH)]
    for fine in range(y * FINER, (y + 1) * FINER):
        polar = math.pi * (fine + 0.5) / (width // 2)
        st, dy = math.sin(polar), math.cos(polar)
        for x in range(width):
            angle = TAU * ((x + 0.5) / width - 0.5)
            dx, dz = st * math.cos(angle), -st * math.sin(angle)
            theta = math.degrees(math.acos(min(max(dx * hx + dy * hy + dz * hz, -1.0), 1.0)))
            phi = math.atan2(dx * rx + dy * ry + dz * rz, dx * ux + dy * uy + dz * uz)
            sharp, soft = lens2 / max(theta, 0.05), 0.92 * lens2 * theta / max(theta * theta + lens2, 0.0001)
            bend = (sharp + (soft - sharp) * p['lens_soft']) * math.exp(-(theta / p['lens_far']) ** 2)
            source = math.radians(min(max(theta - bend, -170.0), 170.0))
            turned = phi + math.radians(p['swirl']) * math.exp(-(theta / p['swirl_width']) ** 2)
            cs, su, sr = math.cos(source), math.sin(source) * math.cos(turned), math.sin(source) * math.sin(turned)
            fx, fy, fz = hx * cs + ux * su + rx * sr, hy * cs + uy * su + ry * sr, hz * cs + uz * su + rz * sr
            c = sampled(fx, fy, fz)
            gain = min(1.0, p['light_cap'] / max(luminance(c), 0.0001)) * (1 - p['cloud'] * cloud_at(fx, fy, fz))
            in_radii = theta / disc
            if p['arcs'] > 0 and 1 < in_radii < p['arcs_far']:
                r = math.log(in_radii)
                wound = phi + ARCS_WIND * r
                reach = smooth(1.0, 1.15, in_radii) * (1 - smooth(1.6, p['arcs_far'], in_radii))
                gain *= 1 - p['arcs'] * reach * smooth(0.40, 0.62, fbm(math.cos(wound) * 1.6, math.sin(wound) * 1.6, r * 7, 4))
            gain *= p['near_gain'] + (1 - p['near_gain']) * smooth(disc, disc * p['near_far'], theta)
            c = [v * gain for v in c]
            if p['ramp'] > 0:
                level = -math.expm1(-luminance(c) * p['ramp_scale'])
                a, b = smooth(0, 0.55, level), smooth(0.45, 1, level)
                c = [v + (dark[k] + (mid[k] - dark[k]) * a + (hot[k] - mid[k]) * b - v) * p['ramp'] for k, v in enumerate(c)]
            if radius > 0:
                ring_angle, ring = p['ring_at'] * radius, 0.0
                if abs(theta - ring_angle) < 3 * p['ring_width'] + texel_angle:
                    # The ring may be thinner than a texel: its mean over the texel.
                    ring = sum(math.exp(-((theta + (n / 7 - 0.5) * texel_angle - ring_angle) / p['ring_width']) ** 2) for n in range(8)) / 8
                    ring *= p['ring'] * (1 + RING_SIDE * math.cos(phi - RING_SIDE_AT)) / (1 + RING_SIDE)
                glow = p['halo'] * math.exp(-(theta - ring_angle) / p['halo_width']) if theta > ring_angle else 0.0
                if p['rays'] > 0 and radius < theta < radius + 9.6 * p['rays_length']:
                    cx, sx = math.cos(phi), math.sin(phi)
                    beam = 0.6 * noise(cx * 5, sx * 5, 1.7) + 0.4 * noise(cx * 15, sx * 15, 8.3)
                    glow += p['rays'] * smooth(0.48, 0.80, beam) * math.exp(-(theta - radius) / (p['rays_length'] * (0.4 + 1.2 * noise(cx * 3, sx * 3, 5.1))))
                lit = smooth(radius - p['edge'], radius + p['edge'], theta)
                c = [(v + p['halo_color'][k] * glow + p['ring_color'][k] * ring) * lit for k, v in enumerate(c)]
            haze = p['haze'] * math.exp(-max(math.degrees(math.asin(dy)), 0.0) / p['haze_height'])
            into = row[x // FINER]
            for k in range(3):
                into[k] += max(c[k] + (p['haze_color'][k] - c[k]) * haze, 0.0) / FINER ** 2
    return row


def begin(rows):
    global BASE_ROWS
    BASE_ROWS = rows


def main():
    wanted = sys.argv[1] if len(sys.argv) > 1 else 'kiriyu_black_hole'
    sky = next(each for each in json.loads((SKIES / 'skies.json').read_text())['skies'] if each['id'] == wanted)
    same = json.loads((SKIES / f'{wanted}.material.json').read_text())['parameters']
    looks = {}
    for look in sky['course']:
        looks.setdefault(look['light']['diffuse'], {**same, **look['parameters']})
    base = read_hdr(SKIES / BASE)
    with Pool(4, begin, (base,)) as pool:
        rows = pool.map(picture_row, range(len(base)), chunksize=16)
        befores = [bytes(len(rows[0]))] + rows[:-1]
        write_png(SKIES / f'{wanted}_sky.png', len(rows[0]) // 4, pool.starmap(filtered, zip(rows, befores), chunksize=16))
        for n, look in enumerate(looks.values(), 1):
            write_hdr(SKIES / f'{wanted}_{n}.hdr', pool.map(light_row, [(look, y) for y in range(LIGHT_WIDTH // 2)], chunksize=4))


if __name__ == '__main__':
    main()
