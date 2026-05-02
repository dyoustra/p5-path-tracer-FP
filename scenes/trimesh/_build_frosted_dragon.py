#!/usr/bin/env python3
# Builds frosted_dragon.json from dragon.json by swapping the material to a
# rough dielectric and dropping the dragon into a small lit room.
import json, os

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "dragon.json")
DST = os.path.join(HERE, "frosted_dragon.json")

with open(SRC) as f:
    dragon = json.load(f)

# Dragon mesh bbox (computed): x [-0.108, 0.097], y [0.052, 0.197], z [-0.050, 0.042]
# Center ~ (-0.006, 0.124, -0.004), size ~ (0.205, 0.145, 0.092).

mesh = dragon[2]["tri_mesh"]
mesh["material"] = {
    "ambient":      {"constant": [0.0, 0.0, 0.0]},
    "diffuse":      {"constant": [0.0, 0.0, 0.0]},
    "reflective":   {"constant": [0.04, 0.04, 0.04]},
    "transmissive": {"constant": [0.88, 0.93, 0.98]},
    "index": 1.5,
    "roughness": 0.18
}
mesh["gennormals"] = True

# Camera: slight 3/4 angle, looking at the dragon centroid.
camera = {"camera": {
    "position": [0.18, 0.20, 0.35],
    "viewdir":  [-0.448, -0.199, -0.872],
    "updir":    [0.0, 1.0, 0.0],
    "aspectratio": 1.0,
    "fov": 38.0
}}

def square(translate, rotate_axis, rotate_angle, scale, material):
    """Helper: emit a transformed square primitive."""
    return {"translate": [translate, [{
        "rotate": [rotate_axis, rotate_angle, [{
            "scale": [scale, [{"square": {"material": material}}]]
        }]]
    }]]}

# Floor: horizontal square at y = 0.05 (just under the dragon's base).
# Default square is in xy-plane (+z normal); rotate -pi/2 about x to flatten.
floor = square(
    translate=[0.0, 0.05, -0.05],
    rotate_axis=[1, 0, 0], rotate_angle=-1.5707963,
    scale=[1.2, 1.2, 1],
    material={
        "ambient": {"constant": [0.05, 0.05, 0.05]},
        "diffuse": {"constant": [0.78, 0.78, 0.78]}
    }
)

# Back wall: vertical square at z = -0.25, normal toward camera (+z).
back_wall = {"translate": [[0.0, 0.4, -0.25], [{
    "scale": [[1.2, 1.0, 1], [{
        "square": {"material": {
            "ambient": {"constant": [0.05, 0.05, 0.05]},
            "diffuse": {"constant": [0.85, 0.85, 0.88]}
        }}
    }]]
}]]}

# Big overhead area light: large square at y = 0.55, facing -y (downward).
# Subtends a wide solid angle from the dragon -> soft shadows.
key_light = square(
    translate=[0.04, 0.55, 0.05],
    rotate_axis=[1, 0, 0], rotate_angle=1.5707963,
    scale=[0.32, 0.32, 1],
    material={
        "diffuse":  {"constant": [0.0, 0.0, 0.0]},
        "emissive": {"constant": [22.0, 21.0, 19.0]}
    }
)

# Small warm fill light from camera-right, gives a second soft shadow direction.
fill_light = square(
    translate=[0.45, 0.20, 0.18],
    rotate_axis=[0, 1, 0], rotate_angle=-1.5707963,
    scale=[0.18, 0.18, 1],
    material={
        "diffuse":  {"constant": [0.0, 0.0, 0.0]},
        "emissive": {"constant": [6.0, 4.5, 3.0]}
    }
)

scene = [camera, floor, back_wall, key_light, fill_light, dragon[2]]

with open(DST, "w") as f:
    json.dump(scene, f, indent=2)
print(f"wrote {DST} ({os.path.getsize(DST)} bytes)")
