#!/usr/bin/env python3
"""Generate a 6-face cubemap from the La La Land skyline BMP.

posz.bmp  = main skyline (center-cropped from source)
negz.bmp  = behind camera (deep blue/purple gradient)
posx.bmp  = right side (warm-to-cool gradient)
negx.bmp  = left side (cool purple gradient)
posy.bmp  = sky above (deep blue-purple zenith)
negy.bmp  = ground below (dark warm brown)
"""

import os
from PIL import Image, ImageDraw

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(SCRIPT_DIR, "LaLaLandSkybox.bmp")
OUT_DIR = os.path.join(SCRIPT_DIR, "cubemap")
SIZE = 512


def lerp_color(c1, c2, t):
    """Linearly interpolate between two RGB tuples."""
    return tuple(int(a + (b - a) * t) for a, b in zip(c1, c2))


def make_gradient(size, top_color, bottom_color):
    """Create a vertical gradient image from top_color to bottom_color."""
    img = Image.new("RGB", (size, size))
    draw = ImageDraw.Draw(img)
    for y in range(size):
        t = y / (size - 1)
        color = lerp_color(top_color, bottom_color, t)
        draw.line([(0, y), (size - 1, y)], fill=color)
    return img


def main():
    os.makedirs(OUT_DIR, exist_ok=True)

    # Load source and center-crop to square
    src = Image.open(SOURCE)
    w, h = src.size
    sq = min(w, h)
    left = (w - sq) // 2
    top = (h - sq) // 2
    cropped = src.crop((left, top, left + sq, top + sq))
    cropped = cropped.resize((SIZE, SIZE), Image.LANCZOS)
    cropped.save(os.path.join(OUT_DIR, "posz.bmp"))
    print(f"  posz.bmp  (main skyline face)")

    # Sample edge colors from the source for blending
    # Right edge of cropped image (for posx transition)
    right_edge_top = cropped.getpixel((SIZE - 1, SIZE // 4))
    right_edge_bot = cropped.getpixel((SIZE - 1, 3 * SIZE // 4))
    # Left edge (for negx transition)
    left_edge_top = cropped.getpixel((0, SIZE // 4))
    left_edge_bot = cropped.getpixel((0, 3 * SIZE // 4))
    # Top edge center (for posy transition)
    top_edge = cropped.getpixel((SIZE // 2, 0))

    # Dusk palette
    deep_blue = (15, 10, 45)
    deep_purple = (25, 12, 50)
    zenith = (10, 8, 35)
    dark_brown = (20, 12, 8)
    warm_orange = (60, 30, 15)

    # posx: right side — blend from right edge colors into deeper blue
    posx = make_gradient(SIZE, lerp_color(right_edge_top, deep_blue, 0.4),
                               lerp_color(right_edge_bot, deep_blue, 0.5))
    posx.save(os.path.join(OUT_DIR, "posx.bmp"))
    print(f"  posx.bmp  (right side)")

    # negx: left side — blend from left edge colors into deeper purple
    negx = make_gradient(SIZE, lerp_color(left_edge_top, deep_purple, 0.4),
                               lerp_color(left_edge_bot, deep_purple, 0.5))
    negx.save(os.path.join(OUT_DIR, "negx.bmp"))
    print(f"  negx.bmp  (left side)")

    # posy: sky above — deep blue-purple zenith
    posy = make_gradient(SIZE, zenith,
                               lerp_color(top_edge, zenith, 0.6))
    posy.save(os.path.join(OUT_DIR, "posy.bmp"))
    print(f"  posy.bmp  (sky above)")

    # negy: ground below — very dark warm
    negy = make_gradient(SIZE, dark_brown, lerp_color(dark_brown, (5, 3, 2), 0.5))
    negy.save(os.path.join(OUT_DIR, "negy.bmp"))
    print(f"  negy.bmp  (ground below)")

    # negz: behind camera — deep dark blue/purple
    negz = make_gradient(SIZE, lerp_color(deep_blue, deep_purple, 0.5),
                               lerp_color(warm_orange, deep_blue, 0.7))
    negz.save(os.path.join(OUT_DIR, "negz.bmp"))
    print(f"  negz.bmp  (behind camera)")

    print(f"\nAll 6 cubemap faces saved to {OUT_DIR}/")


if __name__ == "__main__":
    main()
