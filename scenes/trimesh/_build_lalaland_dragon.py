#!/usr/bin/env python3
# Builds lalaland_dragon.json: a chrome dragon + glass sphere on a rough metal
# ground plane, lit ENTIRELY by the LaLaLand dusk cubemap (no explicit lights).
# Renderer must be invoked with `-c scenes/cinema/cubemap/posx.bmp`.
#
# IBL note: this path tracer doesn't NEE-sample the cubemap, only catches it
# when BSDF rays escape. So this scene leans on specular/glossy materials —
# every bounce on the dragon, sphere, or floor lands a sample on the sky.
import json, os

HERE = os.path.dirname(os.path.abspath(__file__))
SRC  = os.path.join(HERE, "dragon.json")
DST  = os.path.join(HERE, "lalaland_dragon.json")

with open(SRC) as f:
    dragon = json.load(f)

PI = 3.14159265358979

# Dragon: chrome / rough conductor — picks up the dusk sky as reflections
mesh = dragon[2]["tri_mesh"]
mesh["material"] = {
    "ambient":    {"constant": [0.0, 0.0, 0.0]},
    "diffuse":    {"constant": [0.0, 0.0, 0.0]},
    "reflective": {"constant": [0.92, 0.88, 0.82]},   # warm chrome F0
    "roughness":  0.05                                # slight haze on the highlights
}
mesh["gennormals"] = True

SCALE = 5.5
# Native base y = 0.052 → after scale = 0.286. Place feet on ground (y=0).
DRAGON_Y = -0.286

camera = {"camera": {
    "position": [0.0, 0.9, 3.8],
    "viewdir":  [-0.04, -0.04, -1.0],
    "updir":    [0.0, 1.0, 0.0],
    "aspectratio": 1.0,
    "fov": 35
}}

# Ground: huge rough mirror plane. F0 dark cool gray + 0.12 roughness =
# wet-asphalt-at-dusk look that catches the sky.
ground = {"translate": [[0, 0, 0], [{
    "rotate": [[1, 0, 0], -PI/2, [{
        "scale": [[40, 40, 1], [{
            "square": {"material": {
                "ambient":    {"constant": [0.0, 0.0, 0.0]},
                "diffuse":    {"constant": [0.0, 0.0, 0.0]},
                "reflective": {"constant": [0.18, 0.16, 0.20]},
                "roughness":  0.12
            }}
        }]]
    }]]
}]]}

# Hero glass sphere on the left — clean dielectric, refracts the sunset.
glass_sphere = {"translate": [[-1.3, 0.50, 2.0], [{
    "scale": [[0.50, 0.50, 0.50], [{
        "sphere": {"material": {
            "ambient":      {"constant": [0.0, 0.0, 0.0]},
            "diffuse":      {"constant": [0.0, 0.0, 0.0]},
            "reflective":   {"constant": [0.04, 0.04, 0.04]},
            "transmissive": {"constant": [0.97, 0.97, 0.99]},
            "index": 1.5
        }}
    }]]
}]]}

# Rough-gold sphere on the right — warm conductor contrasts the cool sky.
gold_sphere = {"translate": [[1.35, 0.45, 1.9], [{
    "scale": [[0.45, 0.45, 0.45], [{
        "sphere": {"material": {
            "ambient":    {"constant": [0.0, 0.0, 0.0]},
            "diffuse":    {"constant": [0.0, 0.0, 0.0]},
            "reflective": {"constant": [1.00, 0.78, 0.42]},
            "roughness":  0.15
        }}
    }]]
}]]}

# Dragon: rotated pi about y to face camera, scaled, sat on the ground.
dragon_xform = {"translate": [[0, DRAGON_Y, 0], [{
    "rotate": [[0, 1, 0], PI, [{
        "scale": [[SCALE, SCALE, SCALE], [
            {"tri_mesh": mesh}
        ]]
    }]]
}]]}

scene = [camera, ground, glass_sphere, gold_sphere, dragon_xform]

with open(DST, "w") as f:
    json.dump(scene, f, indent=2)
print(f"wrote {DST} ({os.path.getsize(DST)} bytes)")
