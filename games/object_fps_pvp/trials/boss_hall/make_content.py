"""The trial's content: a copy of the game's with an arena more for each size of the hall. The copy is not for the repository: the doll's
files go into it.   make_content.py <assets/object_fps_pvp> <out> <the doll's folder> <boxes of each size>"""
import hashlib
import json
import math
import pathlib
import random
import shutil
import struct
import subprocess
import sys
import wave

HERE = pathlib.Path(__file__).resolve().parent
source, out, doll, *boxes = (pathlib.Path(a) for a in sys.argv[1:])
CELL, UNIT = 0.5, 0.5 / 16
CHUNK = 256
SKY = "boss_hall"

if out.exists():
    shutil.rmtree(out)
out.parent.mkdir(parents=True, exist_ok=True)
subprocess.run(["cp", "-cR", str(source), str(out)], check=True)

def change(path, edit):
    data = json.loads((out / path).read_text())
    edit(data)
    (out / path).write_text(json.dumps(data, ensure_ascii=False))

def one(boxes):
    first, way, rooms, *loose = [line.split() for line in boxes.read_text().splitlines()]  # heap_main.cpp
    loose = [[float(v) for v in line] for line in loose]
    ID, hall = first[0], [float(v) for v in first[1:]]
    MIDDLE, RADIUS, DOLL, DOLL_HIGH = hall[:2], *hall[2:]
    WIDE, LONG = 64, 104
    HALF, ROOM_HALF, PANEL, HIGH = map(float, way)  # numbers.hpp
    ROOMS, (DEEP, HEAP, START) = int(rooms[0]), map(float, rooms[1:])
    WALL = MIDDLE[1] - RADIUS
    walls = []  # x0, y0, z0, x1, y1, z1 in units
    def box(x0, y0, z0, x1, y1, z1):
        walls.append([round(v / UNIT) for v in (x0, y0, z0, x1, y1, z1)])

    # The heap's foot: what is nearer than it is free to walk.
    FOOT, STEP = RADIUS - 1.8, 0.25
    assert WALL - HEAP - ROOMS * DEEP > 1 and MIDDLE[0] + FOOT + 3.5 < WIDE and MIDDLE[1] + FOOT + 3.5 < LONG
    for row in range(int(LONG / STEP)):
        z = row * STEP
        run = None
        for column in range(int(WIDE / STEP) + 1):
            x = column * STEP
            dx, dz = x + STEP / 2 - MIDDLE[0], z + STEP / 2 - MIDDLE[1]
            far = math.hypot(dx, dz)
            solid = column < int(WIDE / STEP) and FOOT < far < FOOT + 3.5 and not (abs(dx) < 2.1 and dz < 0)
            if solid and run is None:
                run = x
            if not solid and run is not None:
                box(run, 0, z, x, 8, z + STEP)
                run = None
    # The rooms in a row, each door's middle open: what shuts behind a player is put in as it does (hall.hpp).
    LAST = WALL - HEAP
    FIRST = LAST - ROOMS * DEEP
    for side in (-1, 1):
        def beside(a, z0, b, z1, low=0, high=8):
            box(MIDDLE[0] + min(side * a, side * b), low, z0, MIDDLE[0] + max(side * a, side * b), high, z1)
        beside(ROOM_HALF, FIRST - 0.5, ROOM_HALF + 0.5, LAST)
        beside(HALF, LAST, ROOM_HALF + 0.5, WALL + 2)
        for i in range(1, ROOMS + 1):
            beside(PANEL, FIRST + i * DEEP - 0.0625, ROOM_HALF, FIRST + i * DEEP + 0.0625)
            beside(2.125, FIRST + i * DEEP - 0.4375, 2.4375, FIRST + i * DEEP - 0.1875, high=0.75)  # a lantern (kLantern)
    box(MIDDLE[0] - 2.0, 0, LAST + 0.1875, MIDDLE[0] - 1.6875, 1, LAST + 0.5)  # the lanterns past the last door (kMouth)
    box(MIDDLE[0] + 1.6875, 0, LAST + 0.1875, MIDDLE[0] + 2.0, 1, LAST + 0.5)
    for i in range(1, ROOMS + 1):
        box(MIDDLE[0] - PANEL, HIGH, FIRST + i * DEEP - 0.0625, MIDDLE[0] + PANEL, 8, FIRST + i * DEEP + 0.0625)
    box(MIDDLE[0] - ROOM_HALF, 0, FIRST - 0.5, MIDDLE[0] + ROOM_HALF, 8, FIRST + 0.0625)
    box(MIDDLE[0] - DOLL, 0, MIDDLE[1] - DOLL, MIDDLE[0] + DOLL, DOLL_HIGH, MIDDLE[1] + DOLL)
    for x, z, wide, deep, height in loose:
        box(MIDDLE[0] + x - wide, 0, MIDDLE[1] + z - deep, MIDDLE[0] + x + wide, height, MIDDLE[1] + z + deep)

    chunks = []
    for cz in range(LONG // 8):
        for cx in range(8):
            low, here = (cx * CHUNK, 0, cz * CHUNK), set()
            for b in walls:
                a = [max(b[i] - low[i], 0) for i in range(3)]
                c = [min(b[i + 3] - low[i], CHUNK) for i in range(3)]
                if all(a[i] < c[i] for i in range(3)):
                    here.add((tuple(a), tuple(c)))
            chunks.append({"at": [cx, 0, cz], "quads": [[0, 0, 0, 2, CHUNK, CHUNK, 0]],
                           "colliders": [{"min": list(a), "max": list(c)} for a, c in sorted(here)]})
    regions, entries = [], []
    for rz in range(2):
        region = json.dumps({"schema": "gyo.voxel_region", "version": 1, "at": [0, rz], "chunks": sorted((c for c in chunks if c["at"][2] // 8 == rz), key=lambda c: c["at"])})
        sha = hashlib.sha256(region.encode()).hexdigest()
        file = f"regions/r_0_{rz}_{sha[:16]}.json"
        (out / "maps" / ID / "regions").mkdir(parents=True, exist_ok=True)
        (out / "maps" / ID / file).write_text(region)
        regions.append({"at": [0, rz], "file": file, "sha256": sha})
        entries.append({"id": f"object_fps_pvp.map.{ID}.r_0_{rz}", "type": "voxel_region", "path": f"maps/{ID}/{file}"})
    (out / "maps" / ID / "map.json").write_text(json.dumps({
        "schema": "gyo.voxel_map", "version": 1, "source_sha256": regions[0]["sha256"], "build_version": "boss_hall trial", "origin": [0, 0, 0], "cell_size": CELL,
        "chunk_size": 16, "region_size": 8, "bounds": {"min": [0, 0, 0], "max": [WIDE // 8 - 1, 0, LONG // 8 - 1]},
        "palette": [{"name": "floor", "faces": [[9, 8, 8, 255]] * 6}], "regions": regions}))

    (out / f"maps/{ID}.json").write_text(json.dumps({
        "version": 5, "id": ID, "width": WIDE, "depth": LONG, "map": f"object_fps_pvp.map.{ID}", "sky": SKY, "floor": 0, "kill_height": -10,
        "spawns": [{"position": [MIDDLE[0] + dx, 0, FIRST + START + dz], "yaw": 0} for dx, dz in ((0, 0), (0.5, 0), (-0.5, 0), (0, 0.7))]}))
    (out / f"expeditions/{ID}.json").write_text(json.dumps({
        "version": 4, "id": ID, "name": f"ボス部屋（試作 {ID[-2:]} m）", "legs": [{"arena": ID, "stage": "field"}], "after_last": "leave", "after_failure": "leave"}, ensure_ascii=False))
    change("maps/arenas.json", lambda d: d["arenas"].append(f"{ID}.json"))
    change("expeditions/expeditions.json", lambda d: d["expeditions"].append(f"{ID}.json"))
    entries += [
        {"id": f"object_fps_pvp.map.{ID}", "type": "voxel_map", "path": f"maps/{ID}/map.json"},
        {"id": f"object_fps_pvp.arena.{ID}", "type": "text", "path": f"maps/{ID}.json"},
        {"id": f"object_fps_pvp.expedition.{ID}", "type": "text", "path": f"expeditions/{ID}.json"}]
    change("asset_catalog.json", lambda d: d["assets"].extend(entries))
    print(f"{ID}: a player begins at {MIDDLE[0]}, {FIRST + START:.2f}")
    print(ID, len(walls), "boxes", sum(len(c["colliders"]) for c in chunks), "in chunks")

for each in boxes:
    one(each)

def sounds():
    # The trial's two, made here: a door of paper and thin wood slides, and slams. Nothing recorded.
    rng = random.Random(20270101)
    def write(name, samples):
        peak = max(abs(v) for v in samples)
        with wave.open(str(out / "audio" / name), "wb") as f:
            f.setnchannels(2), f.setsampwidth(2), f.setframerate(48000)
            f.writeframes(b"".join(struct.pack("<hh", v, v) for v in (round(s / peak * 0.8 * 32767) for s in samples)))
    def low(samples, k):  # a low pass
        was, all = 0.0, []
        for v in samples:
            was += k * (v - was)
            all.append(was)
        return all
    def hit(t, tones, dies, rough):
        if t < 0:
            return 0.0
        return sum(a * math.sin(2 * math.pi * f * t) * math.exp(-t * d) for f, a, d in tones) * dies + rough * rng.uniform(-1, 1) * math.exp(-t * 140)
    def each(seconds, of):
        return [of(i / 48000) for i in range(int(seconds * 48000))]
    wood = ((118, 1.0, 22), (247, 0.55, 34), (431, 0.3, 48), (905, 0.12, 80))
    rub = low(each(0.5, lambda t: rng.uniform(-1, 1) * math.sin(math.pi * t / 0.5) ** 0.7 * (0.75 + 0.25 * math.sin(2 * math.pi * 31 * t))), 0.16)
    write("trial_slide.wav", [r + 0.5 * hit(i / 48000 - 0.43, wood, 1.0, 0.5) for i, r in enumerate(rub)])
    write("trial_slam.wav", each(0.55, lambda t: hit(t, ((74, 1.2, 13), *wood), 1.0, 0.9) + 0.35 * hit(t - 0.07, wood, 1.0, 0.4)))
    change("asset_catalog.json", lambda d: d["assets"].extend(
        {"id": f"object_fps_pvp.trial.boss_hall.{name}", "type": "sound", "path": f"audio/trial_{name}.wav"} for name in ("slide", "slam")))
    # The cues no one sounds in this arena: no door of the game's (hook.hpp).
    def cues(d):
        for cue, name, volume in (("door_open", "slide", 0.7), ("door_close", "slam", 1.3)):
            d["cues"][cue] = {"clip": f"object_fps_pvp.trial.boss_hall.{name}", "volume": volume, "maximum_distance": 60.0, "group": "effects"}
    change("audio/sfx.json", cues)
sounds()

def dim(d):
    # No window in the hall: the sky only lights the weapon in the hand, faintly.
    mist = json.loads(json.dumps(d["skies"][0]))
    mist["id"] = SKY
    mist["brightness"] = 1
    mist["light"]["intensity"] = 90
    d["skies"].append(mist)
change("skies/skies.json", dim)

shutil.copy(HERE / "boss_hall.hlsl", out / "shaders/boss_hall.hlsl")
shutil.copy(HERE / "words.json", out / "ui/trial_boss_hall.json")
mine = out / "trial_doll"
mine.mkdir()
shutil.copy(doll / "Hina_Death.fbx", mine)
shutil.copy(doll / "Hina_Idle.fbx", mine)
# The Engine reads no jpeg.
subprocess.run(["sips", "-s", "format", "png", str(doll / "Textures/hina_doll_3d_model_basecolor.jpg"), "--out", str(mine / "skin.png")], check=True, stdout=subprocess.DEVNULL)
change("asset_catalog.json", lambda d: d["assets"].extend([
    {"id": "object_fps_pvp.trial.boss_hall.shader", "type": "shader", "path": "shaders/boss_hall.hlsl",
     "settings": {"use": "material", "variants": ["encoded", "linear"], "stages": ["vertex", "fragment"]}},
    {"id": "object_fps_pvp.trial.boss_hall.words", "type": "ui", "path": "ui/trial_boss_hall.json"},
    {"id": "object_fps_pvp.trial.boss_hall.skin", "type": "image", "path": "trial_doll/skin.png", "settings": {"mipmaps": True}},
    {"id": "object_fps_pvp.trial.boss_hall.death", "type": "model", "path": "trial_doll/Hina_Death.fbx", "settings": {"textures": False}},
    {"id": "object_fps_pvp.trial.boss_hall.idle", "type": "model", "path": "trial_doll/Hina_Idle.fbx", "settings": {"meshes": False, "textures": False}},
]))
