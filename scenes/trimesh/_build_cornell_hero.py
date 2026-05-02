#!/usr/bin/env python3
# Builds cornell_hero.json: the report hero shot.
# Cornell box (red/green) with three feature objects, each picking a different
# BxDF lobe to showcase:
#   - Diffuse dragon       -> Lambertian + GI color bleed
#   - Mirror sphere        -> SpecularBRDF (pure delta reflection)
#   - Rough copper pillar  -> ConductorBRDF (GGX microfacet glossy)
import json, os

HERE = os.path.dirname(os.path.abspath(__file__))
SRC  = os.path.join(HERE, "dragon.json")
DST  = os.path.join(HERE, "cornell_hero.json")

with open(SRC) as f:
    dragon = json.load(f)

PI = 3.14159265358979

# Dragon native bbox: x [-0.108, 0.097], y [0.052, 0.197], z [-0.050, 0.042].
# Scale 4.0 leaves room for the sphere and pillar without crowding.
SCALE = 4.0
# Native base y = 0.052 -> after scale = 0.208. Cornell floor is y = -1, so
# translate y = -1 - 0.208 = -1.208.

mesh = dragon[2]["tri_mesh"]
mesh["material"] = {
    "ambient": {"constant": [0.0, 0.0, 0.0]},
    "diffuse": {"constant": [0.85, 0.85, 0.85]}   # near-white -> readily tinted by walls
}
mesh["gennormals"] = True

# Cornell box scaffolding ------------------------------------------------------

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

floor   = wall([0, -1, 0], [1, 0, 0], -PI/2, [2, 2, 1], [0.73, 0.73, 0.73])
ceiling = wall([0,  1, 0], [1, 0, 0],  PI/2, [2, 2, 1], [0.73, 0.73, 0.73])
back    = wall([0,  0, 1], [0, 1, 0],  PI,   [2, 2, 1], [0.73, 0.73, 0.73])
left    = wall([-1, 0, 0], [0, 1, 0],  PI/2, [2, 2, 1], [0.65, 0.05, 0.05])
right   = wall([ 1, 0, 0], [0, 1, 0], -PI/2, [2, 2, 1], [0.05, 0.65, 0.05])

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

# Feature objects --------------------------------------------------------------

# Diffuse dragon, slightly left of center, facing the camera.
dragon_xform = {"translate": [[-0.15, -1.208, -0.05], [{
    "rotate": [[0, 1, 0], PI, [{
        "scale": [[SCALE, SCALE, SCALE], [
            {"tri_mesh": mesh}
        ]]
    }]]
}]]}

# Pure mirror sphere on the floor, front-right.
mirror_sphere = {"translate": [[0.50, -0.65, -0.10], [{
    "scale": [[0.35, 0.35, 0.35], [{
        "sphere": {"material": {
            "ambient":    {"constant": [0.0, 0.0, 0.0]},
            "diffuse":    {"constant": [0.0, 0.0, 0.0]},
            "reflective": {"constant": [0.95, 0.95, 0.95]}
            # no roughness key -> pure SpecularBRDF (delta lobe)
        }}
    }]]
}]]}

# Rough copper pillar back-left: tall thin vertical element.
# Scale (0.15, 1.2, 0.15) on a default box (-0.5..0.5) gives a 0.30 x 2.4 x 0.30
# pillar; translate y = -0.4 places it from y=-1 (floor) to y=0.2.
pillar = {"translate": [[-0.65, -0.4, 0.55], [{
    "scale": [[0.15, 1.2, 0.15], [{
        "box": {"material": {
            "ambient":    {"constant": [0.0, 0.0, 0.0]},
            "diffuse":    {"constant": [0.0, 0.0, 0.0]},
            "reflective": {"constant": [0.95, 0.65, 0.40]},  # copper F0
            "roughness":  0.18
        }}
    }]]
}]]}

scene = [camera,
         floor, ceiling, back, left, right, light,
         dragon_xform, mirror_sphere, pillar]

with open(DST, "w") as f:
    json.dump(scene, f, indent=2)
print(f"wrote {DST} ({os.path.getsize(DST)} bytes)")
