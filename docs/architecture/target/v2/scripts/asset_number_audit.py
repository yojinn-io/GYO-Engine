#!/usr/bin/env python3
"""The numbers of Object_PvP's models (research/asset-number-audit.zh-Hant.md): measures them, and judges reworked files.

  python3 asset_number_audit.py summary                 every FBX: unit, size, scales, front, clips, paths left in it
  python3 asset_number_audit.py numbers                 what the JSON says beside what the models say
  python3 asset_number_audit.py hits NEW_ROOT           the 18 hit shapes on the reworked player, clip by clip
  python3 asset_number_audit.py check NEW_ROOT [FILE]   the reworked files against the present ones; exit 1 on a fault
  python3 asset_number_audit.py apart ROOT              any folder: no clip in a model, no mesh in a clip, no texture inside
  python3 asset_number_audit.py prove                   files mixed on purpose are found by it
  python3 asset_number_audit.py monster NEW_ROOT NAME HEIGHT --old ROOT   a monster made real size, against its source
  python3 asset_number_audit.py hold NEW_ROOT FOLDER [--old CLIPS]   one set of the player's motions (rifle, pistol): its weapon_r
  python3 asset_number_audit.py reader                  the reading proposed (fronts come out as +Z) against the present one

NEW_ROOT holds the reworked files under the same relative paths as assets/object_fps_pvp. --old ROOT: compare with
another root than the checkout's. --turned: the reworked files face Blender +Y instead of -Y. --ufbx DIR: the ufbx
source (else the build's own _deps/ufbx-src, else $UFBX). Needs clang or cc; no Python package. Nothing is written into the
repository. Files are read with the options of the engine's loader, so model space here is the game's.
"""
import argparse, concurrent.futures, glob, hashlib, json, math, os, re, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, *[".."] * 5))
ASSETS = os.path.join(REPO, "assets", "object_fps_pvp")
PLAYER = "characters/player/models/Player_V20.fbx"
UAL = "animations/ual_mannequin/UAL1_Standard.fbx"
UAL2 = "animations/ual_mannequin/UAL2_Standard.fbx"
BOX = "characters/player/animations/boxing_guard.fbx"
BODY_HEIGHT = 1.8  # character.json, body.height

# --- reading ---------------------------------------------------------------------------------------------------------

def tool(ufbx, *flags):
    """Builds asset_audit_dump.c once per source, in the temporary directory."""
    found = [ufbx, os.environ.get("UFBX")]
    top = subprocess.run(["git", "-C", REPO, "worktree", "list", "--porcelain"], capture_output=True, text=True).stdout
    for tree in re.findall(r"^worktree (.+)$", top, re.M)[:1] + [REPO]:
        found += glob.glob(os.path.join(tree, "build", "target", "_build", "*", "_deps", "ufbx-src"))
    source = next((d for d in found if d and os.path.exists(os.path.join(d, "ufbx.c"))), None)
    if not source: sys.exit("no ufbx source: give --ufbx DIR")
    text = open(os.path.join(HERE, "asset_audit_dump.c"), "rb").read()
    out = os.path.join(tempfile.gettempdir(), "gyo_asset_audit_" + hashlib.sha256(text + source.encode() + " ".join(flags).encode()).hexdigest()[:12])
    if not os.path.exists(out):
        made = f"{out}.{os.getpid()}"  # several checks may start at once
        subprocess.run(["cc", "-O2", *flags, "-I", source, os.path.join(HERE, "asset_audit_dump.c"), os.path.join(source, "ufbx.c"), "-lm", "-o", made], check=True)
        os.replace(made, out)
    return out

TOOL = None
def load(path, *what):
    return json.loads(subprocess.run([TOOL, path, *what], capture_output=True, check=True).stdout)

def texts(data):
    """The strings of a binary FBX file, the raw blocks too. Its arrays are numbers, often compressed: their bytes can
    look like a path."""
    at, wide = 27, int.from_bytes(data[23:27], "little") >= 7500
    head, size = (25, 8) if wide else (13, 4)
    whole = lambda i, n: int.from_bytes(data[i:i + n], "little")
    ends = [len(data)]
    while at + head <= len(data):
        while ends and at >= ends[-1]: ends.pop()
        end, count, name = whole(at, size), whole(at + size, size), data[at + head - 1]
        if end == 0:
            at += head
            if len(ends) < 2: return  # the end of the top level: what follows is a fixed footer
            continue
        at += head + name
        for _ in range(count):
            kind = chr(data[at]); at += 1
            if kind in "SR": n = whole(at, 4); yield data[at + 4:at + 4 + n]; at += 4 + n
            elif kind in "fdlib": at += 12 + whole(at + 8, 4)
            elif kind in "CBYIFDL": at += {"C": 1, "B": 1, "Y": 2, "I": 4, "F": 4, "D": 8, "L": 8}[kind]
            else: raise ValueError(f"an FBX property of kind {kind!r}")
        ends.append(end)

def strings_left(path):
    """Paths of somebody's machine in the file."""
    data = open(path, "rb").read()
    of = texts(data) if data.startswith(b"Kaydara FBX Binary  ") else [data]
    found = [f for t in of for f in re.findall(rb"(?:/Users/|/home/|/private/|[A-Z]:[\\/](?=[A-Za-z_]{3}))[ -~]{3,90}", t)]
    return sorted({f.decode("ascii", "replace") for f in found})

# --- matrices: twelve numbers, column by column, as ufbx has them ------------------------------------------------------

def qrot(q, v):
    x, y, z, w = q
    t = (2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]), 2 * (x * v[1] - y * v[0]))
    return (v[0] + w * t[0] + y * t[2] - z * t[1], v[1] + w * t[1] + z * t[0] - x * t[2], v[2] + w * t[2] + x * t[1] - y * t[0])
def mat(t, q, s):
    return [*qrot(q, (s[0], 0, 0)), *qrot(q, (0, s[1], 0)), *qrot(q, (0, 0, s[2])), *t]
def mul(a, b):
    out = []
    for c in range(4):
        x, y, z = b[c * 3:c * 3 + 3]
        out += [a[i] * x + a[3 + i] * y + a[6 + i] * z + (a[9 + i] if c == 3 else 0.0) for i in range(3)]
    return out
def point(m, p): return [m[i] * p[0] + m[3 + i] * p[1] + m[6 + i] * p[2] + m[9 + i] for i in range(3)]
def unit(v):
    n = math.sqrt(sum(x * x for x in v)) or 1.0
    return [x / n for x in v]
def turn(m): return [*unit(m[0:3]), *unit(m[3:6]), *unit(m[6:9]), 0, 0, 0]
def flip(m): return [m[0], m[3], m[6], m[1], m[4], m[7], m[2], m[5], m[8], 0, 0, 0]
def inverse(m):
    """Of a similarity."""
    s2 = sum(x * x for x in m[0:3])
    r = [x / s2 for x in flip(m)[:9]] + [0, 0, 0]
    return r[:9] + [-x for x in point(r, m[9:])]
def far(a, b): return math.dist(a, b)
def angle(a, b):
    """Degrees between two rotations."""
    d = math.sqrt(sum((x - y) ** 2 for x, y in zip(turn(a)[:9], turn(b)[:9])))
    return math.degrees(2 * math.asin(min(1.0, d / math.sqrt(8))))
def rows(*r): return [r[j][i] for i in range(4) for j in range(3)]
SWAP = rows([1, 0, 0, 0], [0, 0, 1, 0], [0, 1, 0, 0])
def engine(m): return mul(mul(SWAP, m), SWAP)  # a Blender motion of the whole as the engine's model space has it now
def in_blender(w):
    """A node's world matrix in Blender, from the engine's: the reading mirrors a node's own Z axis."""
    return mul(mul(SWAP, w), rows([1, 0, 0, 0], [0, 1, 0, 0], [0, 0, -1, 0]))
def about_z(degrees, scale=1.0, lift=0.0):
    c, s = (round(f(math.radians(degrees)), 12) * scale for f in (math.cos, math.sin))
    return rows([c, -s, 0, 0], [s, c, 0, 0], [0, 0, scale, lift])

def rest(d):
    out = []
    for n in d["nodes"]:
        l = n["local"]
        m = mat(l["t"], l["r"], l["s"])
        out.append(m if n["parent"] < 0 else mul(out[n["parent"]], m))
    return out
def named(d): return {n["name"]: n["id"] for n in d["nodes"]}
def box(d):
    return [min(m["lo"][a] for m in d["meshes"]) for a in range(3)], [max(m["hi"][a] for m in d["meshes"]) for a in range(3)]
def text(v, n=4): return "(" + ", ".join(f"{x:.{n}f}" for x in v) + ")"

# --- the engine's Retarget (engine/modules/model/src/Retarget.cpp) -----------------------------------------------------

class Body:
    """A player's model with the numbers that make it 1.8 m: scale and floor (1 and 0 once the file is of real size)."""
    def __init__(self, root):
        self.d = load(os.path.join(root, PLAYER)); self.w = rest(self.d); self.n = named(self.d)
        lo, hi = box(self.d)
        self.height, self.floor = hi[1] - lo[1], lo[1]
        self.scale = BODY_HEIGHT / self.height

class Clips:
    def __init__(self, root, names):
        self.of = {}
        for lib in {l for l, _ in names}:
            d = load(os.path.join(root, lib), "--keys")
            self.of[lib] = (d, rest(d), named(d), {c["name"]: c["frames"] for c in d["clips"]})

def retarget(body, clips, lib, clip, k, step):
    d, source, names, frames = clips.of[lib]
    plan = []
    for n in body.d["nodes"]:
        l, p = n["local"], n["parent"]
        L = mat(l["t"], l["r"], l["s"])
        j = names.get(n["name"])
        if p < 0 or j is None or n["kind"] == "mesh": plan.append((p, L, None)); continue
        q = d["nodes"][j]["parent"]
        across = mul(flip(turn(body.w[p])), turn(source[q]))
        still = mul(inverse(source[q]), source[j])
        plan.append((p, L, (j, q, across, still, mul(mul(flip(turn(still)), flip(across)), turn(L)))))
    out = []
    for F in frames[clip][::step]:
        w = []
        for p, L, moved in plan:
            if moved:
                j, q, across, still, after = moved
                now = mul(inverse(F[q]), F[j])
                R = mul(mul(across, turn(now)), after)
                t = point(across, [a - b for a, b in zip(now[9:], still[9:])])
                s = [math.sqrt(sum(x * x for x in L[c * 3:c * 3 + 3])) for c in range(3)]
                L = [R[c * 3 + e] * s[c] for c in range(3) for e in range(3)] + [a + k * b for a, b in zip(L[9:], t)]
            w.append(L if p < 0 else mul(w[p], L))
        out.append(w)
    return out

def used():
    """The clips the player's animation profile names."""
    found = set()
    def walk(o):
        if isinstance(o, dict):
            if "library" in o: found.add((UAL if "ual1" in o["library"] else BOX, o["clip"]))
            for v in o.values(): walk(v)
        elif isinstance(o, list):
            for v in o: walk(v)
    walk(json.load(open(os.path.join(ASSETS, "characters/player/animation_profile.json"))))
    return sorted(found)

SHAPES = json.load(open(os.path.join(ASSETS, "characters/player/hitbox.json")))["shapes"]
def shape_ends(body, w, grow):
    """Both ends of the hit shapes in metres, from the feet (PlaceHitShapes). grow: the offsets' factor in the file's units."""
    out = []
    for h in SHAPES:
        for bone, offset in (("from", "offset"), ("to", "offset_to")):
            p = point(w[body.n[h[bone]]], [x * grow for x in h[offset]])
            out.append([body.scale * p[0], body.scale * (p[1] - body.floor), body.scale * p[2]])
    return out

def pelvis_ratio(body, clips, lib=UAL):
    """Of the player's skeleton to that of the clips' file: each file has its own (1 where it is the player's)."""
    _, source, names, _ = clips.of[lib]
    return body.scale * (body.w[body.n["pelvis"]][10] - body.floor) / source[names["pelvis"]][10]

# --- commands ----------------------------------------------------------------------------------------------------------

def summary(old):
    for f in sorted(glob.glob(os.path.join(old, "**", "*.fbx"), recursive=True)):
        d = load(f)
        print(os.path.relpath(f, old))
        odd = [f"{n['name']} {n['local']['s'][0]:.4g}" for n in d["nodes"] if max(abs(s - 1) for s in n["local"]["s"]) > 1e-4]
        print(f"  unit {d['raw']['unit_metres']:g} m, bones {sum(n['kind'] == 'bone' for n in d['nodes'])}, scales other than 1: {', '.join(odd) or 'none'}")
        if d["meshes"]:
            lo, hi = box(d)
            print(f"  meshes {len(d['meshes'])}, size x y z {text([h - l for h, l in zip(hi, lo)])} m, lowest {lo[1]:.4f}")
        w, n = rest(d), named(d)
        if "ball_l" in n and "foot_l" in n:
            print("  toes toward engine", "+Z" if w[n["ball_l"]][11] > w[n["foot_l"]][11] else "-Z")
        if d["clips"]: print(f"  clips {len(d['clips'])}")
        # counted, not shown: what they say is somebody's
        print(f"  machine paths {len(strings_left(f))}")

def numbers(old):
    body, clips = Body(old), Clips(old, used())
    p = json.load(open(os.path.join(ASSETS, "characters/player/presentation.json")))
    print(f"player: {body.height:.5f} high, lowest {body.floor:.4f}; drawn times {body.scale:.6f}")
    eye = [m for m in body.d["meshes"] if body.d["nodes"][m["node"]]["name"].startswith("Face pupil")]
    print("eyes at", ", ".join(f"{body.scale * ((m['lo'][1] + m['hi'][1]) / 2 - body.floor):.4f} m" for m in eye))
    print(f"translation scale in metres: now {0.3125 * body.scale:.5f}, by the pelvis' height {pelvis_ratio(body, clips):.5f}")
    # On the player, in metres. Only a foot on the ground tells the speed: a jog is in the air most of the time, and there
    # the lower foot moves as it likes. On the ground: the ball within `near` of the lowest it gets in the clip.
    for key, clip in (("walk", "Armature|Walk_Loop"), ("jog", "Armature|Jog_Fwd_Loop")):
        F, found = retarget(body, clips, UAL, clip, 0.3125, 1), []
        at = lambda w, foot: [body.scale * x for x in w[body.n[foot]][9:]]
        steps = [(*min((at(a, foot)[1], foot) for foot in ("ball_l", "ball_r")), a, b) for a, b in zip(F, F[1:])]
        low = min(x[0] for x in steps)
        for near in (0.02, 0.05, 0.08):
            v = sorted(abs(at(b, foot)[2] - at(a, foot)[2]) * 60 for h, foot, a, b in steps if h < low + near)
            found.append(f"{v[len(v) // 2]:.2f} ({len(v)} of {len(steps)} frames, within {near * 1000:.0f} mm)")
        print(f"{key}: the foot on the ground goes back at {', '.join(found)} m/s; the JSON says {p['locomotion'][key]['native_speed']}")
    grip = json.load(open(os.path.join(ASSETS, "weapons/patchwood_ak/world/character.json")))["grip"]
    for name, clip in (("up", "Armature|Pistol_Aim_Up"), ("down", "Armature|Pistol_Aim_Down")):
        w = retarget(body, clips, UAL, clip, 0.3125, 10 ** 6)[0]
        barrel = unit(mul(w[body.n["hand_r"]], mat(grip["translation"], grip["rotation_xyzw"], (1, 1, 1)))[0:3])
        print(f"aim {name}: the barrel is at {math.degrees(math.asin(barrel[1])):.2f} degrees; the JSON says {math.degrees(p['aim'][name + '_pitch_radians']):.2f}")

def hit_errors(a_root, b_root, factor_of):
    names = used()
    old, was = Body(a_root), Clips(a_root, names)
    new, now = (old, was) if a_root == b_root else (Body(b_root), Clips(b_root, names))
    k = {lib: factor_of(new, now, lib) for lib in {l for l, _ in names}}
    around = rows([-1, 0, 0, 0], [0, 1, 0, 0], [0, 0, -1, 0])
    # the reworked files may face the other way in today's model space: the shapes are compared in the body's own front
    way = lambda b: b.w[b.n["ball_l"]][11] > b.w[b.n["foot_l"]][11]
    same = way(old) == way(new)
    worst = {}
    for lib, clip in names:
        a, b = retarget(old, was, lib, clip, 0.3125, 2), retarget(new, now, lib, clip, k[lib] / new.scale, 2)
        e = 0.0
        for x, y in zip(a, b):
            for p, q in zip(shape_ends(old, x, 1.0), shape_ends(new, y, old.scale / new.scale)):
                e = max(e, far(p, q if same else point(around, q)))
        worst[clip.split("|")[1]] = e * 1000
    return k, worst

def hits(old, new):
    fine = False
    kept = 0.3125 * Body(old).scale
    for name, factor in (("the present factor", lambda b, c, l: kept), ("by the pelvis' height", pelvis_ratio), ("1", lambda b, c, l: 1.0)):
        k, worst = hit_errors(old, new, factor)
        order = sorted(worst.items(), key=lambda x: -x[1])
        print(f"translation scale {', '.join(f'{x:.5f}' for x in k.values())} ({name}): worst {order[0][1]:.3f} mm;", ", ".join(f"{c} {e:.2f}" for c, e in order[:5]))
        if name == "by the pelvis' height": fine = order[0][1] <= 0.1
    return fine

# What each reworked file is, from the present one: the map in Blender coordinates, and the points it gains
# (parent, position, ahead, up; None: reported, not judged).
AK_CLIPS = rows([0.1961628, 0.9802870, -0.0236112, -0.3040930], [-0.9732623, 0.1975786, 0.1171458, -0.3162100], [0.1195015, 0.0000003, 0.9928340, -0.2853690])
MARK_CLIPS = rows([1, 0, 0, -0.0694761], [0, 0.9897476, 0.1428276, -0.7157580], [0, -0.1428276, 0.9897476, -1.6636505])
SAME = about_z(0)
FRONT, RIGHT, UP = (0, -1, 0), (1, 0, 0), (0, 0, 1)
HAND = rows([-0.021719, 0.982384, -0.185608, -0.745938], [0.04675, -0.18445, -0.981729, 0.082466], [-0.99867, -0.03, -0.04192, 1.380357])
def orders():
    v = "weapons/{}/viewmodel/animations/{}.fbx"
    out = {
        "weapons/patchwood_ak/world/models/Patchwood_AK_TPS.fbx": (about_z(-90), {"grip": ("Patchwood AK", (0, 0, -0.055), FRONT, UP), "grip_l": ("Patchwood AK", (0, -0.285, 0.015), FRONT, UP), "muzzle": ("Patchwood AK", (0, -0.6341, 0.0997), FRONT, UP)}),
        "weapons/nailer_v2/world/models/Nailer_TPS.fbx": (about_z(0, 0.34881249), {"grip": ("Nailer2_World_LOD0", (0.0072, 0.0934, 0.1387), FRONT, UP), "muzzle": ("Nailer2_World_LOD0", (0, -0.156, 0.269), FRONT, UP)}),
        "weapons/patchwood_ak/viewmodel/models/Patchwood_AK_FPS.fbx": (SAME, {"grip": ("Patchwood AK", (-0.0175, 0, -0.045), RIGHT, UP), "muzzle": ("Patchwood AK", (0.6341, 0, 0.0997), RIGHT, UP)}),
        "weapons/nailer_v2/viewmodel/models/Nailer_FPS.fbx": (SAME, {"grip": ("main_j", None, None, None), "muzzle": ("main_j", None, None, None)}),
        "characters/player/arms/models/Arms.fbx": (SAME, {}),
        "characters/player/arms/models/Punch_Arms_FPS.fbx": (SAME, {}),
        PLAYER: (None, {"weapon_r": ("hand_r", tuple(HAND[9:]), tuple(-x for x in HAND[3:6]), tuple(HAND[6:9]))}),
        BOX: (None, {}), UAL: (None, {}), UAL2: (None, {}),
    }
    for f in glob.glob(os.path.join(ASSETS, "weapons", "*", "viewmodel", "animations", "*.fbx")):
        out[os.path.relpath(f, ASSETS).replace(os.sep, "/")] = (AK_CLIPS if "patchwood_ak" in f else MARK_CLIPS, {})
    return out

def judge(old_root, new_root, f, turned, height=None):
    """height: of a monster in metres. Its move is found from its model, and a leap's way forward may be gone."""
    move, gains = (None, {}) if height else orders()[f]
    if f in (BOX, UAL, UAL2): return judge_baked(old_root, new_root, f, turned)
    is_clip = "/animations/" in "/" + f
    a, b = (load(os.path.join(r, f), "--keys" if is_clip else "--vertices") for r in (old_root, new_root))
    faults, notes = [], []
    def limit(what, value, most, how="mm"):
        (faults if not value <= most else notes).append(f"{what}: {value:.4f} {how} (at most {most:g})")
    if move is None:
        tall, who = height or BODY_HEIGHT, f.split("/")[0]
        lo, hi = box(load(os.path.join(old_root, who, "model", who + ".fbx")) if height else a); k = tall / (hi[1] - lo[1]); move = about_z(180, k, -lo[1] * k)
        if not is_clip:
            l, h = box(b)
            limit(f"height from {tall:g} m", abs(h[1] - l[1] - tall) * 1000, 1); limit("lowest point from 0", abs(l[1]) * 1000, 1)
    # A viewmodel's part files stay as they are whichever way a file faces; everything with a front of its own turns.
    if turned and move is not SAME: move = mul(about_z(180), move)
    T = engine(move)

    if abs(b["raw"]["unit_metres"] - 1) > 1e-6: faults.append(f"unit {b['raw']['unit_metres']:g} m, not 1")
    for kind, nodes in (("", b["nodes"]), ("written ", b["raw"]["nodes"])):
        odd = [n["name"] for n in nodes if max(abs(s - 1) for s in n["local"]["s"]) > 1e-4]
        if odd: faults.append(f"{kind}scale other than 1: {odd[:6]}")
    parent = lambda d: {n["name"]: d["nodes"][n["parent"]]["name"] if n["parent"] >= 0 else None for n in d["nodes"]}
    pa, pb = parent(a), parent(b)
    meshes = {n["name"] for n in a["nodes"] if n["kind"] == "mesh"}
    lost = [n for n in pa if n not in pb and not (is_clip and n in meshes)]
    if lost: faults.append(f"nodes gone: {lost[:6]}")
    more = [n for n in pb if n not in pa and n not in gains]
    if more: faults.append(f"nodes nobody asked for: {more[:6]}")
    moved = [n for n in pa if n in pb and pa[n] != pb[n]]
    if moved: faults.append(f"other parents: {moved[:6]}")
    if [n["name"] for n in a["nodes"] if n["kind"] == "bone"] != [n["name"] for n in b["nodes"] if n["kind"] == "bone"]: faults.append("the bones' order changed")
    faults += mixed(b, f)
    if height and not is_clip:
        wrong, seen = pictures(b, os.path.join(new_root, f)); faults += wrong; notes += seen
    elif not is_clip and sorted(t["relative"] for t in a["textures"]) != sorted(t["relative"] for t in b["textures"]): faults.append(f"textures: {[t['relative'] for t in b['textures']]}")
    left = strings_left(os.path.join(new_root, f))
    if left: faults.append(f"{len(left)} machine paths left")

    na, nb, wa, wb = named(a), named(b), rest(a), rest(b)
    holders = {n["parent"] for n in a["nodes"] if n["kind"] == "bone" and a["nodes"][n["parent"]]["kind"] != "bone"}
    kept = [(na[n], nb[n]) for n in na if n in nb and n not in meshes and na[n] not in holders and pa[n] is not None]
    if kept:
        want = {i: mul(T, wa[i]) for i, _ in kept}
        limit("bones and points at rest", max(far(want[i][9:], wb[j][9:]) for i, j in kept) * 1000, 0.1)
        by = max(angle(want[i], wb[j]) for i, j in kept)
        if is_clip or any(n["kind"] == "bone" for n in a["nodes"]) or move is SAME: limit("... turned", by, 0.05, "degrees")
    if not is_clip:
        ma, mb = ({d["nodes"][m["node"]]["name"]: m for m in d["meshes"]} for d in (a, b))
        if set(ma) != set(mb): faults.append(f"meshes: {sorted(set(ma) ^ set(mb))[:6]}")
        worst = turned_by = uv = share = 0.0
        name_of = lambda d, held: {d["nodes"][j]["name"]: w for j, w in held if j >= 0}
        for n in set(ma) & set(mb):
            x, y = ma[n], mb[n]
            if x["materials"] != y["materials"]: faults.append(f"{n}: materials {y['materials']}")
            if (x["vertices"], len(x["corners"])) != (y["vertices"], len(y["corners"])):
                faults.append(f"{n}: {x['vertices']} vertices became {y['vertices']}"); continue
            for p, q in zip(x["points"], y["points"]):
                worst = max(worst, far(point(T, p[:3]), q[:3]))
                g, h = name_of(a, p[4]), name_of(b, q[4])
                share = max([share] + [abs(g.get(j, 0) - h.get(j, 0)) for j in {*g, *h}])
            for p, q in zip(x["corners"], y["corners"]):
                uv = max(uv, abs(p[1] - q[1]), abs(p[2] - q[2]))
                turned_by = max(turned_by, far(unit(point(turn(T), p[3:6])), q[3:6]))
        limit("vertices", worst * 1000, 0.1); limit("weights", share, 0.002, ""); limit("texture coordinates", uv, 1e-4, "")
        limit("normals", math.degrees(turned_by), 1, "degrees")
    ca, cb = ({c["name"]: c for c in d["clips"]} for d in (a, b))
    if set(ca) != set(cb): faults.append(f"clips: {sorted(set(ca) ^ set(cb))[:6]}")
    if is_clip:
        at = by = length = 0.0; where = ""
        for c in set(ca) & set(cb):
            length = max(length, abs(ca[c]["seconds"] - cb[c]["seconds"]))
            gone, why = leap(T, ca[c], cb[c], kept) if height and c in LEAPS else (None, None)
            if why: (notes if gone else faults).append(why)
            for k, (F, G) in enumerate(zip(ca[c]["frames"], cb[c]["frames"])):
                for i, j in kept:
                    m = mul(T, F[i]); e = far([x + y for x, y in zip(m[9:], gone[k])] if gone else m[9:], G[j][9:])
                    if e > at: at, where = e, f" ({c}, frame {k}, {a['nodes'][i]['name']})"
                    by = max(by, angle(m, G[j]))
        limit("clip length", length, 1e-3, "s"); limit("every frame" + where, at * 1000, 0.1); limit("... turned", by, 0.05, "degrees")
    for n, (under, where, ahead, up) in gains.items():
        if n not in nb: faults.append(f"no {n}"); continue
        if pb[n] != under: faults.append(f"{n} under {pb[n]}, not {under}")
        m = in_blender(wb[nb[n]])
        here, front, top = m[9:], [-x for x in unit(m[3:6])], unit(m[6:9])
        if where is None: notes.append(f"{n} at {text(here)}, ahead {text(front)}, up {text(top)}"); continue
        if turned and move is not SAME:
            half = about_z(180); where, ahead, up = (point(half, v) for v in (where, ahead, up))
        limit(f"{n} at {text(here)}", far(here, where) * 1000, 1)
        limit(f"{n}'s axes", max(math.degrees(far(front, unit(ahead))), math.degrees(far(top, unit(up)))), 0.1, "degrees")
    return faults, notes

FPS = 60  # the frames of asset_audit_dump.c
LEAPS = {"jump_attack", "mutant_jump_attack"}  # the game carries the body: what the clip itself went forward is taken out
def leap(T, a, b, kept):
    """How far a leap was moved back, frame by frame, and what it says: none before the feet leave the ground, all of it
    from the landing on, evenly between; the hips end above where they began."""
    i, j = kept[0]
    gone = [[y - x for x, y in zip(mul(T, F[i])[9:], G[j][9:])] for F, G in zip(a["frames"], b["frames"])]
    whole = math.hypot(gone[-1][0], gone[-1][2])
    if whole < 0.01: return None, "still goes forward"
    share = [math.hypot(g[0], g[2]) / whole for g in gone]
    first = max((k for k, s in enumerate(share) if s < 1e-3), default=0); last = next(k for k, s in enumerate(share) if s > 1 - 1e-3)
    even = max(abs(share[k] - min(1, max(0, (k - first) / max(1, last - first)))) for k in range(len(gone)))
    hips = [G[j][9:] for G in b["frames"]]; end = math.hypot(hips[-1][0] - hips[0][0], hips[-1][2] - hips[0][2])
    says = f"{whole:.3f} m forward taken out between {first / FPS:.2f} s and {last / FPS:.2f} s"
    if end > 0.002: return None, says + f", but the hips end {end * 1000:.1f} mm from where they began"
    if even * whole > 0.05 or max(abs(g[1]) for g in gone) > 1e-3: return None, says + ", but not evenly along the ground"
    return gone, says

def judge_baked(old_root, new_root, f, turned):
    """A library's clips baked onto the reworked player's skeleton: every bone where the game puts it today."""
    global TOOL
    faults, notes = [], []
    def limit(what, value, most, how="mm"):
        (faults if not value <= most else notes).append(f"{what}: {value:.4f} {how} (at most {most:g})")
    path = os.path.join(new_root, f)
    old, b = Body(old_root), load(path, "--keys")
    clips = Clips(old_root, [(f, None)])
    a, _, theirs, frames = clips.of[f]
    if abs(b["raw"]["unit_metres"] - 1) > 1e-6: faults.append(f"unit {b['raw']['unit_metres']:g} m, not 1")
    odd = [n["name"] for d in (b["nodes"], b["raw"]["nodes"]) for n in d if max(abs(s - 1) for s in n["local"]["s"]) > 1e-4]
    if odd: faults.append(f"scale other than 1: {odd[:6]}")
    faults += mixed(b, f)
    left = strings_left(path)
    if left: faults.append(f"{len(left)} machine paths left")
    nb, wb = named(b), rest(b)
    bones = [n["name"] for n in old.d["nodes"] if n["kind"] == "bone"]
    if [n["name"] for n in b["nodes"] if n["kind"] == "bone"] != bones: faults.append("not the player's bones in the player's order"); return faults, notes
    above = lambda d, n: d["nodes"][d["nodes"][named(d)[n]]["parent"]]["name"]
    if any(above(old.d, n) != above(b, n) for n in bones): faults.append("other parents")
    k = old.scale
    T = engine(mul(about_z(180) if turned else SAME, about_z(180, k, -old.floor * k)))
    limit("the pose at rest is the player's", max(far(point(T, old.w[old.n[n]][9:]), wb[nb[n]][9:]) for n in bones) * 1000, 0.1)
    limit("... turned", max(angle(mul(T, old.w[old.n[n]]), wb[nb[n]]) for n in bones), 0.05, "degrees")
    ca, cb = ({c["name"]: c for c in d["clips"]} for d in (a, b))
    if set(ca) != set(cb): faults.append(f"clips: {sorted(set(ca) ^ set(cb))[:6]}")
    names = sorted(set(ca) & set(cb))
    if names: limit("clip length", max(abs(ca[c]["seconds"] - cb[c]["seconds"]) for c in names), 1e-3, "s")
    # As strict as AnimationBaselineTests (0.05 mm, 0.01 degrees), which also samples between the 60ths of a second.
    def compare(what, clips, cb):
        at = by = 0.0; where = ""
        for c in names:
            for i, w in enumerate(retarget(old, clips, f, c, 0.3125, 1)):
                if i >= len(cb[c]["frames"]): break
                G = cb[c]["frames"][i]
                for n in bones:
                    m = mul(T, w[old.n[n]]); e = far(m[9:], G[nb[n]][9:])
                    if e > at: at, where = e, f" ({c}, frame {i}, {n})"
                    by = max(by, angle(m, G[nb[n]]))
        limit(what + where, at * 1000, 0.05); limit("... turned", by, 0.01, "degrees")
    compare("every frame", clips, cb)
    whole = TOOL
    try:
        TOOL = tool(None, "-DBETWEEN=0.37")
        compare("between the frames", Clips(old_root, [(f, None)]), {c["name"]: c for c in load(path, "--keys")["clips"]})
    finally:
        TOOL = whole
    return faults, notes

def reader(old, ufbx):
    """The proposed reading is the present one turned half round, and nothing else: no left for right, no face turned over."""
    global TOOL
    now, ahead = TOOL, tool(ufbx, "-DFRONT_AHEAD")
    half = rows([-1, 0, 0, 0], [0, 1, 0, 0], [0, 0, -1, 0])
    own = half  # what it does to a node's own axes
    fine = True
    for f in sorted(glob.glob(os.path.join(old, "**", "*.fbx"), recursive=True)):
        TOOL = now; a = load(f, "--vertices"); TOOL = ahead; b = load(f, "--vertices")
        TOOL = now
        wa, wb = rest(a), rest(b)
        place = max(far(point(half, p[9:]), q[9:]) for p, q in zip(wa, wb)) * 1000
        axes = max(angle(mul(mul(half, p), own), q) for p, q in zip(wa, wb))
        vertex = normal = uv = 0.0; faces = over = differ = 0
        for x, y in zip(a["meshes"], b["meshes"]):
            P, Q = x["points"], y["points"]
            vertex = max([vertex] + [far(point(half, p[:3]), q[:3]) * 1000 for p, q in zip(P, Q)])
            for p, q in zip(x["corners"], y["corners"]):
                normal = max(normal, far(point(half, p[3:6]), q[3:6])); uv = max(uv, abs(p[1] - q[1]), abs(p[2] - q[2])); differ += p[0] != q[0]
            at = 0
            for size in x["faces"]:
                side = []
                for M, C in ((P, x["corners"]), (Q, y["corners"])):
                    c = C[at:at + size]; u, v, w = (M[c[i][0]][:3] for i in range(3))
                    g, h = [s - t for s, t in zip(v, u)], [s - t for s, t in zip(w, u)]
                    cross = [g[1] * h[2] - g[2] * h[1], g[2] * h[0] - g[0] * h[2], g[0] * h[1] - g[1] * h[0]]
                    side.append(sum(s * t for s, t in zip(cross, c[0][3:6])))
                at += size; faces += 1; over += (side[0] > 0) != (side[1] > 0) and max(map(abs, side)) > 1e-9
        good = place < 0.01 and axes < 0.01 and vertex < 0.01 and normal < 1e-3 and uv < 1e-6 and not over and not differ
        fine = fine and good
        print(f"{'OK' if good else 'NG'}  {os.path.relpath(f, old)}: nodes {place:.4f} mm, their axes {axes:.4f} degrees, vertices {vertex:.4f} mm, normals {normal:.5f}, "
              f"texture coordinates {uv:.6f}; of {faces} faces {over} turned over")
    return fine

def mixed(d, f):
    """What does not belong in the file: a model, its clips and its textures are kept apart. The folder says which it is."""
    faults, of_clips = [], "animations" in f.replace(os.sep, "/").split("/")[:-1]
    if of_clips and d["meshes"]: faults.append(f"{len(d['meshes'])} meshes in a file of clips")
    if of_clips and not d["clips"]: faults.append("no clip in a file of clips")
    if not of_clips and d["clips"]: faults.append(f"{len(d['clips'])} clips in a model")
    if not of_clips and not d["meshes"]: faults.append("no mesh in a model")
    inside = max(d["pictures_inside"], sum(t["embedded"] > 0 for t in d["textures"]))
    if inside: faults.append(f"{inside} textures inside the file")
    return faults

def pictures(d, path):
    """The game reads PNG only, and of a material only its base colour: what else the model names, and what is not there."""
    faults, notes = [], []
    used, named_ = {t for _, t in d["base_colors"] if t}, {t["relative"] or t["file"] for t in d["textures"]}
    bare = [m for m, t in d["base_colors"] if not t]
    if not used: faults.append("no base colour picture at all")
    elif bare: notes.append(f"plain colour, no picture: {bare[:6]}")
    if named_ - used: faults.append(f"pictures the game never reads: {sorted(named_ - used)[:6]}")
    for t in sorted(used):
        if not t.startswith("../textures/") or not t.endswith(".png"): 
            faults.append(f"not ../textures/*.png: {t}"); continue
        at = os.path.normpath(os.path.join(os.path.dirname(path), t))
        head = open(at, "rb").read(24) if os.path.isfile(at) else None
        if head is None: faults.append(f"picture not there: {t}")
        elif head[:8] != b"\x89PNG\r\n\x1a\n": faults.append(f"not a PNG inside: {t}")
        else: notes.append(f"picture {t}: {int.from_bytes(head[16:20], 'big')} x {int.from_bytes(head[20:24], 'big')}")
    return faults, notes

def apart(root):
    files = sorted(os.path.relpath(f, root) for f in glob.glob(os.path.join(root, "**", "*.fbx"), recursive=True))
    if not files: sys.exit(f"no .fbx under {root}")
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        found = list(pool.map(lambda f: mixed(load(os.path.join(root, f)), f), files))
    for f, faults in zip(files, found):
        if faults: print("NG  " + f, *faults, sep="\n    NG ")
    print(f"{sum(not x for x in found)} of {len(files)} files keep the model, the clips and the textures apart")
    return not any(found)

def small_fbx(mesh, clip, picture):
    """The smallest file with the parts asked for, to see that `mixed` finds them."""
    objects, links = ['Model: 1, "Model::part", "%s" { Version: 232 }' % ("Mesh" if mesh else "Null")], ['C: "OO",1,0']
    if mesh:
        objects.append('Geometry: 2, "Geometry::part", "Mesh" { Vertices: *9 { a: 0,0,0,1,0,0,0,1,0 } PolygonVertexIndex: *3 { a: 0,1,-3 } GeometryVersion: 124 }')
        links.append('C: "OO",2,1')
    if clip:
        times = "KeyTime: *2 { a: 0,46186158000 } KeyValueFloat: *2 { a: 0,1 } KeyAttrFlags: *1 { a: 24836 } KeyAttrDataFloat: *4 { a: 0,0,0,0 } KeyAttrRefCount: *1 { a: 2 }"
        objects += ['AnimationStack: 3, "AnimStack::move", "" { Properties70: { P: "LocalStop", "KTime", "Time", "",46186158000 } }', 'AnimationLayer: 4, "AnimLayer::move", "" { }',
                    'AnimationCurveNode: 5, "AnimCurveNode::T", "" { Properties70: { P: "d|X", "Number", "", "A",0 } }', 'AnimationCurve: 6, "AnimCurve::", "" { Default: 0 KeyVer: 4008 %s }' % times]
        links += ['C: "OO",4,3', 'C: "OO",5,4', 'C: "OP",5,1, "Lcl Translation"', 'C: "OP",6,5, "d|X"']
    if picture: objects.append('Video: 7, "Video::skin", "Clip" { Type: "Clip" RelativeFilename: "skin.png" Content: , "iVBORw0KGgo=" }')
    line = lambda x: re.sub(r" (?=[A-Za-z0-9]+: )", "\n", x.replace("{ ", "{\n").replace(" }", "\n}"))
    return "; FBX 7.4.0 project file\nFBXHeaderExtension: {\nFBXVersion: 7400\n}\nObjects: {\n" + "\n".join(map(line, objects)) + "\n}\nConnections: {\n" + "\n".join(links) + "\n}\n"

def prove():
    """Files mixed on purpose are found, and the same files kept apart are not."""
    fine = True
    with tempfile.TemporaryDirectory() as root:
        for name, folder, parts, faulty in (("a model", "models", (1, 0, 0), False), ("a model with a clip", "models", (1, 1, 0), True), ("a model with a picture inside", "models", (1, 0, 1), True),
                                            ("a clip", "animations", (0, 1, 0), False), ("a clip with a mesh", "animations", (1, 1, 0), True), ("a clip with a picture inside", "animations", (0, 1, 1), True)):
            path = os.path.join(root, "part.fbx")
            with open(path, "w") as out: out.write(small_fbx(*parts))
            found = mixed(load(path), folder + "/part.fbx")
            right = len(found) == 1 if faulty else not found
            fine = fine and right
            print("OK " if right else "NG ", f"{name}: {found[0] if found else 'nothing'}")
        os.makedirs(os.path.join(root, "textures")); model = os.path.join(root, "models", "part.fbx")
        for name, data in (("good.png", b"\x89PNG\r\n\x1a\n" + bytes(8) + (1024).to_bytes(4, "big") * 2), ("fake.png", b"\xff\xd8\xff" + bytes(30)), ("skin.jpg", b"\xff\xd8\xff" + bytes(30))):
            with open(os.path.join(root, "textures", name), "wb") as out: out.write(data)
        for name, base, more, faulty in (("a PNG base colour", "good.png", [], False), ("a JPG base colour", "skin.jpg", [], True), ("a JPG called PNG", "fake.png", [], True), ("a picture that is not there", "gone.png", [], True),
                                         ("a normal map beside the base colour", "good.png", ["good_normal.png"], True), ("no picture", None, [], True)):
            of = lambda t: {"relative": "../textures/" + t, "file": "", "embedded": 0}
            found = pictures({"base_colors": [["skin", base and "../textures/" + base]], "textures": [of(t) for t in [base] * bool(base) + more]}, model)[0]
            right = len(found) == 1 if faulty else not found
            fine = fine and right
            print("OK " if right else "NG ", f"{name}: {found[0] if found else 'nothing'}")
    return fine

def monster(old, new, who, height):
    """A monster's model and clips against the ones it was made from, made `height` metres tall and turned to the front."""
    of = lambda root: sorted(os.path.relpath(f, root) for f in glob.glob(os.path.join(root, who, "*", "*.fbx")))
    files, wanted = of(new), of(old)
    if not files: sys.exit(f"no {who} under {new}")
    fine = set(files) <= set(wanted)
    for f in sorted(set(files) - set(wanted)): print("NG  " + f, "    NG nobody asked for it", sep="\n")
    files = [f for f in files if f in wanted]
    with concurrent.futures.ProcessPoolExecutor(max_workers=4) as pool:
        for f, (faults, notes) in zip(files, pool.map(judge, *zip(*[(old, new, f, False, height) for f in files]))):
            print(("NG  " if faults else "OK  ") + f, *["    NG " + x for x in faults], *["       " + x for x in notes], sep="\n")
            fine = fine and not faults
    missing = [f for f in wanted if f not in files]
    if missing: print("not handed in:", *missing, sep="\n    ")
    return fine

DROPPED = "Blender leaves out what never moves: export again with Bake Animation > Simplify at 0"
def judge_hold(path, body, source):
    """A clip that says itself where its hands hold the weapon (research/weapon-hold-spec.zh-Hant.md): its faults, its
    weapon_r in the hand and which way the weapon points at its first frame."""
    d, player = load(path, "--keys"), load(body)
    n, p, w, wp = named(d), named(player), rest(d), rest(player)
    faults = mixed(d, path)
    if abs(d["raw"]["unit_metres"] - 1) > 1e-6: faults.append(f"unit {d['raw']['unit_metres']:g} m, not 1")
    odd = {x["name"] for x in d["nodes"] + d["raw"]["nodes"] if max(abs(s - 1) for s in x["local"]["s"]) > 1e-4}
    if odd: faults.append(f"scale other than 1: {sorted(odd)[:6]}")
    if strings_left(path): faults.append(f"{len(strings_left(path))} machine paths left")
    if "weapon_r" not in n: return faults + ["no weapon_r in the file. If Blender had it: " + DROPPED], None, None
    if d["nodes"][n["weapon_r"]]["parent"] != n.get("hand_r"): return faults + ["weapon_r is not under hand_r"], None, None
    lost = [c["name"] for c in d["clips"] if n["weapon_r"] not in c["tracks"]]
    if lost: faults.append(f"weapon_r has no keys in {lost[:3]}. " + DROPPED)
    if len(d["clips"]) != 1: return faults + [f"{len(d['clips'])} clips, not 1"], None, None
    both = [x["name"] for x in player["nodes"] if x["name"] in n and x["parent"] >= 0 and player["nodes"][x["parent"]]["parent"] >= 0]
    at, by = max(far(w[n[x]][9:], wp[p[x]][9:]) for x in both) * 1000, max(angle(w[n[x]], wp[p[x]]) for x in both)
    if at > 0.1 or by > 0.05: faults.append(f"rest is not the player's: {at:.3f} mm, {by:.3f} degrees")
    frames = d["clips"][0]["frames"]; held = [mul(inverse(F[n["hand_r"]]), F[n["weapon_r"]]) for F in frames]
    at, by = max(far(x[9:], held[0][9:]) for x in held) * 1000, max(angle(x, held[0]) for x in held)
    if at > 0.05 or by > 0.01: faults.append(f"weapon_r moves in the hand: {at:.3f} mm, {by:.3f} degrees")
    if source:
        a, old = load(source, "--keys"), Body(ASSETS); T = engine(about_z(180, old.scale, -old.floor * old.scale)); m = named(a)
        bones = [x["name"] for x in a["nodes"] if x["kind"] == "bone"]
        if bones != [x["name"] for x in d["nodes"] if x["kind"] == "bone"]: faults.append("other bones than the source's")
        elif len(a["clips"][0]["frames"]) != len(frames) or a["clips"][0]["name"] != d["clips"][0]["name"]: faults.append("another length or name than the source's")
        else:
            worst = [(far(point(T, F[m[x]][9:]), G[n[x]][9:]) * 1000, angle(mul(T, F[m[x]]), G[n[x]])) for F, G in zip(a["clips"][0]["frames"], frames) for x in bones]
            at, by = (max(x[k] for x in worst) for k in (0, 1))
            if at > 0.05 or by > 0.01: faults.append(f"bones away from the source's: {at:.3f} mm, {by:.3f} degrees")
    m = in_blender(frames[0][n["weapon_r"]]); ahead, up = [-x for x in unit(m[3:6])], unit(m[6:9])
    return faults, held[0], (math.degrees(math.asin(max(-1, min(1, ahead[2])))), math.degrees(math.atan2(ahead[0], -ahead[1])), math.degrees(math.atan2(up[0], up[2])))

def hold(new, folder, source):
    """One set of motions, one hold: every clip under `folder` of the player's animations has the same weapon_r."""
    here = os.path.join("characters", "player", "animations", folder)
    files = sorted(glob.glob(os.path.join(new, here, "*.fbx")))
    if not files: sys.exit(f"no clips under {os.path.join(new, here)}")
    body = next((b for b in (os.path.join(r, PLAYER) for r in (new, ASSETS)) if os.path.exists(b)), None)
    if "weapon_r" not in named(load(body)): sys.exit("the player's model has no weapon_r: put the reworked one under " + new)
    of = lambda f: os.path.join(source, os.path.basename(f)) if source else None
    with concurrent.futures.ProcessPoolExecutor(max_workers=4) as pool:
        found = list(pool.map(judge_hold, files, [body] * len(files), map(of, files)))
    first, fine = next((h for _, h, _ in found if h), None), True
    for f, (faults, held, aims) in zip(files, found):
        if held and (far(held[9:], first[9:]) > 5e-5 or angle(held, first) > 0.01): faults.append(f"another hold than the first clip's: {angle(held, first):.2f} degrees")
        print(("NG  " if faults else "OK  ") + os.path.basename(f) + ("  weapon up %.1f, left %.1f, lean %.1f degrees" % aims if aims else ""), *["    NG " + x for x in faults], sep="\n")
        fine = fine and not faults
    missing = sorted({os.path.basename(f) for f in glob.glob(os.path.join(source, "*.fbx"))} - {os.path.basename(f) for f in files}) if source else []
    if missing: print("not handed in:", *missing, sep="\n    ")
    return fine

def check(old, new, only, turned):
    files = [f for f in orders() if (not only or only in f) and os.path.exists(os.path.join(new, f))]
    if not files: sys.exit(f"none of the files asked for is under {new}")
    fine = True
    with concurrent.futures.ProcessPoolExecutor(max_workers=4) as pool:
        for f, (faults, notes) in zip(files, pool.map(judge, *zip(*[(old, new, f, turned) for f in files]))):
            print(("NG  " if faults else "OK  ") + f)
            for x in faults: print("    NG", x)
            for x in notes: print("      ", x)
            fine = fine and not faults
    missing = [f for f in orders() if f not in files]
    if missing and not only: print("not handed in:", *missing, sep="\n    ")
    return fine

def main():
    global TOOL
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("command", choices=["summary", "numbers", "hits", "check", "reader", "apart", "prove", "monster", "hold"])
    p.add_argument("new", nargs="?"); p.add_argument("only", nargs="?"); p.add_argument("height", nargs="?", type=float)
    p.add_argument("--old", default=ASSETS); p.add_argument("--ufbx"); p.add_argument("--turned", action="store_true")
    a = p.parse_args()
    if a.ufbx: os.environ["UFBX"] = a.ufbx  # for the worker processes too
    TOOL = os.environ["GYO_ASSET_AUDIT_TOOL"] = tool(None)
    if a.command in ("hits", "check", "apart", "monster", "hold") and not a.new: p.error("needs NEW_ROOT")
    if a.command == "summary": summary(a.old)
    elif a.command == "numbers": numbers(a.old)
    elif a.command == "reader": return 0 if reader(a.old, a.ufbx) else 1
    elif a.command == "apart": return 0 if apart(a.new) else 1
    elif a.command == "prove": return 0 if prove() else 1
    elif a.command == "hold":
        if not a.only: p.error("hold NEW_ROOT FOLDER")
        return 0 if hold(a.new, a.only, None if a.old == ASSETS else a.old) else 1
    elif a.command == "monster":
        if not a.height or a.old == ASSETS: p.error("monster NEW_ROOT NAME HEIGHT --old ROOT")
        return 0 if monster(a.old, a.new, a.only, a.height) else 1
    elif a.command == "hits": return 0 if hits(a.old, a.new) else 1
    else: return 0 if check(a.old, a.new, a.only, a.turned) else 1
    return 0

TOOL = os.environ.get("GYO_ASSET_AUDIT_TOOL")  # a worker process starts with it
if __name__ == "__main__": sys.exit(main())
