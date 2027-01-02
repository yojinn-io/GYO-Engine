"""Makes the first props, a crate and a table, from nothing: plain shapes for the editor, the tests and the trial of a map to
have something to stand in it, until someone draws better ones.

    Blender --background --factory-startup --python games/object_fps_pvp/props-src/placeholder_props.py

Both stand on the ground with their origin in the middle of it. A model is as large in the game as it is here, in metres.
The pictures are the same bytes every time; an FBX has its date in it.
"""

import os
import random
import shutil
import struct
import tempfile
import zlib

import bpy

PROPS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../assets/object_fps_pvp/props")
SIZE = 128

# Each face of a box from its corners (x, y, z: 0 the least, 1 the most), seen from outside, its picture's lower left first.
FACES = [
    [(0, 0, 0), (1, 0, 0), (1, 0, 1), (0, 0, 1)],
    [(1, 1, 0), (0, 1, 0), (0, 1, 1), (1, 1, 1)],
    [(1, 0, 0), (1, 1, 0), (1, 1, 1), (1, 0, 1)],
    [(0, 1, 0), (0, 0, 0), (0, 0, 1), (0, 1, 1)],
    [(0, 0, 1), (1, 0, 1), (1, 1, 1), (0, 1, 1)],
    [(0, 1, 0), (1, 1, 0), (1, 0, 0), (0, 0, 0)],
]


def png(path, pixel):
    rows = b"".join(b"\0" + bytes(c for x in range(SIZE) for c in pixel(x, y)) for y in range(SIZE))
    chunks = [(b"IHDR", struct.pack(">IIBBBBB", SIZE, SIZE, 8, 2, 0, 0, 0)), (b"IDAT", zlib.compress(rows, 9)), (b"IEND", b"")]
    with open(path, "wb") as file:
        file.write(b"\x89PNG\r\n\x1a\n")
        for name, data in chunks:
            file.write(struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data)))


def planks(color, count, framed):
    """Boards lying across, each a little lighter or darker, with a dark line between them; framed: a border of boards."""
    seeded = random.Random(1)
    shades = [seeded.uniform(0.85, 1.0) for _ in range(count)]
    grain = [seeded.uniform(0.94, 1.0) for _ in range(SIZE)]
    board = SIZE // count
    frame = SIZE // 9

    def pixel(x, y):
        edge = min(x, y, SIZE - 1 - x, SIZE - 1 - y)
        if framed and edge < frame:
            shade = 0.6 if edge == frame - 1 else 1.1
        else:
            shade = 0.55 if y % board == 0 else shades[min(y // board, count - 1)] * grain[(y * 7 + x // 16) % SIZE]
        return [min(255, round(c * shade)) for c in color]

    return pixel


def export(name, boxes, folder):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    vertices, faces, uvs = [], [], []
    for least, most in boxes:
        for face in FACES:
            faces.append(tuple(range(len(vertices), len(vertices) + 4)))
            vertices += [tuple((least, most)[corner[axis]][axis] for axis in range(3)) for corner in face]
            uvs += [(0, 0), (1, 0), (1, 1), (0, 1)]
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vertices, [], faces)
    layer = mesh.uv_layers.new(name="UVMap")
    for index, uv in enumerate(uvs):
        layer.data[index].uv = uv
    image = bpy.data.images.load(os.path.join(folder, "textures", name + ".png"))
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    texture = material.node_tree.nodes.new("ShaderNodeTexImage")
    texture.image = image
    material.node_tree.links.new(texture.outputs["Color"], material.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
    mesh.materials.append(material)
    bpy.context.scene.collection.objects.link(bpy.data.objects.new(name, mesh))
    bpy.ops.export_scene.fbx(filepath=os.path.join(folder, "models", name + ".fbx"), object_types={"MESH"}, apply_scale_options="FBX_SCALE_ALL",
                             axis_forward="-Z", axis_up="Y", add_leaf_bones=False, bake_anim=False, path_mode="RELATIVE")


# The exporter writes where the picture is into the file: from a folder that is no one's own.
made = tempfile.mkdtemp(dir="/tmp", prefix="gyo_props_")
for part in ("models", "textures"):
    os.makedirs(os.path.join(made, part))
png(os.path.join(made, "textures", "crate.png"), planks((168, 124, 78), 5, True))
png(os.path.join(made, "textures", "table.png"), planks((128, 88, 56), 4, False))
export("crate", [((-0.5, -0.5, 0.0), (0.5, 0.5, 1.0))], made)
legs = [((x, y, 0.0), (x + 0.06, y + 0.06, 0.7)) for x in (-0.76, 0.7) for y in (-0.36, 0.3)]
export("table", [((-0.8, -0.4, 0.7), (0.8, 0.4, 0.75))] + legs, made)
shutil.copytree(made, PROPS, dirs_exist_ok=True)
shutil.rmtree(made)
