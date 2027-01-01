"""The trial's content: a copy of the game's with one arena more, the hall. The copy is not for the repository: the doll's
files go into it.   make_content.py <assets/object_fps_pvp> <out> <boxes.txt> <the doll's folder>"""
import hashlib
import json
import math
import pathlib
import shutil
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
source, out, boxes, doll = (pathlib.Path(a) for a in sys.argv[1:5])
MIDDLE = (24.0, 28.0)  # hall.hpp's kMiddle
CELL, UNIT = 0.5, 0.5 / 16
CHUNK = 256
ID = "boss_hall"

if out.exists():
    shutil.rmtree(out)
out.parent.mkdir(parents=True, exist_ok=True)
subprocess.run(["cp", "-cR", str(source), str(out)], check=True)

walls = []  # x0, y0, z0, x1, y1, z1 in units
def box(x0, y0, z0, x1, y1, z1):
    walls.append([round(v / UNIT) for v in (x0, y0, z0, x1, y1, z1)])

# The heap's foot: what is nearer than it is free to walk.
FOOT, STEP = 15.2, 0.25
for row in range(int(56 / STEP)):
    z = row * STEP
    run = None
    for column in range(int(48 / STEP) + 1):
        x = column * STEP
        dx, dz = x + STEP / 2 - MIDDLE[0], z + STEP / 2 - MIDDLE[1]
        far = math.hypot(dx, dz)
        solid = column < int(48 / STEP) and FOOT < far < FOOT + 3.5 and not (abs(dx) < 2.1 and dz < 0)
        if solid and run is None:
            run = x
        if not solid and run is not None:
            box(run, 0, z, x, 8, z + STEP)
            run = None
# The way in, and the doll's foot.
box(MIDDLE[0] - 2.6, 0, 1.5, MIDDLE[0] - 2.1, 8, 13)
box(MIDDLE[0] + 2.1, 0, 1.5, MIDDLE[0] + 2.6, 8, 13)
box(MIDDLE[0] - 2.6, 0, 1.5, MIDDLE[0] + 2.6, 8, 2.5)
box(MIDDLE[0] - 1.5, 0, MIDDLE[1] - 1.5, MIDDLE[0] + 1.5, 5, MIDDLE[1] + 1.5)
for line in boxes.read_text().splitlines():
    x, z, wide, deep, height = map(float, line.split())
    box(MIDDLE[0] + x - wide, 0, MIDDLE[1] + z - deep, MIDDLE[0] + x + wide, height, MIDDLE[1] + z + deep)

chunks = []
for cz in range(7):
    for cx in range(6):
        low, here = (cx * CHUNK, 0, cz * CHUNK), set()
        for b in walls:
            a = [max(b[i] - low[i], 0) for i in range(3)]
            c = [min(b[i + 3] - low[i], CHUNK) for i in range(3)]
            if all(a[i] < c[i] for i in range(3)):
                here.add((tuple(a), tuple(c)))
        chunks.append({"at": [cx, 0, cz], "quads": [[0, 0, 0, 2, CHUNK, CHUNK, 0]],
                       "colliders": [{"min": list(a), "max": list(c)} for a, c in sorted(here)]})
region = json.dumps({"schema": "gyo.voxel_region", "version": 1, "at": [0, 0], "chunks": sorted(chunks, key=lambda c: c["at"])})
sha = hashlib.sha256(region.encode()).hexdigest()
file = f"regions/r_0_0_{sha[:16]}.json"
folder = out / "maps" / ID
(folder / "regions").mkdir(parents=True)
(folder / file).write_text(region)
(folder / "map.json").write_text(json.dumps({
    "schema": "gyo.voxel_map", "version": 1, "source_sha256": sha, "build_version": "boss_hall trial", "origin": [0, 0, 0], "cell_size": CELL,
    "chunk_size": 16, "region_size": 8, "bounds": {"min": [0, 0, 0], "max": [5, 0, 6]},
    "palette": [{"name": "floor", "faces": [[9, 8, 8, 255]] * 6}], "regions": [{"at": [0, 0], "file": file, "sha256": sha}]}))

def change(path, edit):
    data = json.loads((out / path).read_text())
    edit(data)
    (out / path).write_text(json.dumps(data, ensure_ascii=False))

(out / f"maps/{ID}.json").write_text(json.dumps({
    "version": 5, "id": ID, "width": 48, "depth": 56, "map": f"object_fps_pvp.map.{ID}", "sky": ID, "floor": 0, "kill_height": -10,
    "spawns": [{"position": [MIDDLE[0] + dx, 0, 4 + dz], "yaw": 0} for dx, dz in ((0, 0), (1, 0), (-1, 0), (0, 1))]}))
(out / f"expeditions/{ID}.json").write_text(json.dumps({
    "version": 4, "id": ID, "name": "ボス部屋（試作）", "legs": [{"arena": ID, "stage": "field"}], "after_last": "leave", "after_failure": "leave"}, ensure_ascii=False))
change("maps/arenas.json", lambda d: d["arenas"].append(f"{ID}.json"))
change("expeditions/expeditions.json", lambda d: d["expeditions"].append(f"{ID}.json"))

def dim(d):
    # No window in the hall: the sky only lights the weapon in the hand, faintly.
    mist = json.loads(json.dumps(d["skies"][0]))
    mist["id"] = ID
    mist["brightness"] = 1
    mist["light"]["intensity"] = 90
    d["skies"].append(mist)
change("skies/skies.json", dim)

shutil.copy(HERE / "boss_hall.hlsl", out / "shaders/boss_hall.hlsl")
mine = out / "trial_doll"
mine.mkdir()
shutil.copy(doll / "Hina_Death.fbx", mine)
shutil.copy(doll / "Hina_Idle.fbx", mine)
# The Engine reads no jpeg.
subprocess.run(["sips", "-s", "format", "png", str(doll / "Textures/hina_doll_3d_model_basecolor.jpg"), "--out", str(mine / "skin.png")], check=True, stdout=subprocess.DEVNULL)
change("asset_catalog.json", lambda d: d["assets"].extend([
    {"id": f"object_fps_pvp.map.{ID}", "type": "voxel_map", "path": f"maps/{ID}/map.json"},
    {"id": f"object_fps_pvp.map.{ID}.r_0_0", "type": "voxel_region", "path": f"maps/{ID}/{file}"},
    {"id": f"object_fps_pvp.arena.{ID}", "type": "text", "path": f"maps/{ID}.json"},
    {"id": f"object_fps_pvp.expedition.{ID}", "type": "text", "path": f"expeditions/{ID}.json"},
    {"id": f"object_fps_pvp.trial.{ID}.shader", "type": "shader", "path": "shaders/boss_hall.hlsl",
     "settings": {"use": "material", "variants": ["encoded", "linear"], "stages": ["vertex", "fragment"]}},
    {"id": f"object_fps_pvp.trial.{ID}.skin", "type": "image", "path": "trial_doll/skin.png", "settings": {"mipmaps": True}},
    {"id": f"object_fps_pvp.trial.{ID}.death", "type": "model", "path": "trial_doll/Hina_Death.fbx", "settings": {"textures": False}},
    {"id": f"object_fps_pvp.trial.{ID}.idle", "type": "model", "path": "trial_doll/Hina_Idle.fbx", "settings": {"meshes": False, "textures": False}},
]))
print(len(walls), "boxes", sum(len(c["colliders"]) for c in chunks), "in chunks")
