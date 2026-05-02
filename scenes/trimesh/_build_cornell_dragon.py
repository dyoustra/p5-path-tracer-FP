#!/usr/bin/env python3
# Builds cornell_dragon.json: classic Cornell box (red/green walls, top area
# light) with a diffuse white dragon as the centerpiece. Showcases color
# bleed onto a complex silhouette.
import json, os

HERE = os.path.dirname(os.path.abspath(__file__))
SRC  = os.path.join(HERE, "dragon.json")
DST  = os.path.join(HERE, "cornell_dragon.json")

with open(SRC) as f:
    dragon = json.load(f)

# Dragon native bbox: x [-0.108, 0.097], y [0.052, 0.197], z [-0.050, 0.042].
# In its native frame the dragon's "front" faces +z. Cornell's camera sits at
# z=-3.5 looking +z, so we rotate the dragon pi about y to face the camera.

# Scale: the dragon is ~0.205 wide natively. Cornell room is 2x2x2. Scale 5.5
# gives a dragon ~1.13 wide / 0.80 tall — fills the box without crowding.
SCALE = 5.5
# After scaling, dragon base sits at y = 0.052 * 5.5 = 0.286. Cornell floor
# is at y = -1, so translate y by -(1 + 0.286) = -1.286.

mesh = dragon[2]["tri_mesh"]
mesh["material"] = {
    "ambient": {"constant": [0.0, 0.0, 0.0]},
    "diffuse": {"constant": [0.88, 0.88, 0.88]}   # near-white — picks up wall tint
}
mesh["gennormals"] = True

PI = 3.14159265358979

# Cornell box (matches scenes/theoscars/cornell_basic.json conventions) ---------

camera = {"camera": {
    "position": [0, 0, -3.5],
    "viewdir":  [0, 0, 1],
    "updir":    [0, 1, 0],
    "aspectratio": 1.0,
    "fov": 40
}}

def wall(translate, rotate_axis, rotate_angle, scale, color):
    return {"translate": [translate, [{
        "rotate": [rotate_axis, rotate_angle, [{
            "scale": [scale, [{
                "square": {"material": {"diffuse": {"constant": color}}}
            }]]
        }]]
    }]]}

floor    = wall([0, -1, 0], [1, 0, 0], -PI/2, [2, 2, 1], [0.73, 0.73, 0.73])
ceiling  = wall([0,  1, 0], [1, 0, 0],  PI/2, [2, 2, 1], [0.73, 0.73, 0.73])
back     = wall([0,  0, 1], [0, 1, 0],  PI,   [2, 2, 1], [0.73, 0.73, 0.73])
left     = wall([-1, 0, 0], [0, 1, 0],  PI/2, [2, 2, 1], [0.65, 0.05, 0.05])
right    = wall([ 1, 0, 0], [0, 1, 0], -PI/2, [2, 2, 1], [0.05, 0.65, 0.05])

light = {"translate": [[0, 0.999, 0], [{
    "rotate": [[1, 0, 0], PI/2, [{
        "scale": [[0.6, 0.6, 1], [{
            "square": {"material": {
                "diffuse":  {"constant": [0.0, 0.0, 0.0]},
                "emissive": {"constant": [15.0, 15.0, 15.0]}
            }}
        }]]
    }]]
}]]}

# Dragon, scaled and rotated to face camera, base on the floor -----------------
dragon_xform = {"translate": [[0, -1.286, 0], [{
    "rotate": [[0, 1, 0], PI, [{
        "scale": [[SCALE, SCALE, SCALE], [
            {"tri_mesh": mesh}
        ]]
    }]]
}]]}

scene = [camera, floor, ceiling, back, left, right, light, dragon_xform]
with open(DST, "w") as f:
    json.dump(scene, f, indent=2)
print(f"wrote {DST} ({os.path.getsize(DST)} bytes)")
