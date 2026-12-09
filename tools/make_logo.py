"""Draws the Lake Fighter logo into app/assets/images/logo.png. Needs numpy, scipy and Pillow.

    python tools/make_logo.py              build the logo
    python tools/make_logo.py preview.png  also save a large preview over a lake-coloured background

Letters are drawn as thick strokes along the lines below, slanted, shrunk to game pixels, then given the gradient,
the black outline and a drop behind. The game shows it at twice its size on the title screen before it settles.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "app" / "assets" / "images" / "logo.png"

FINE = 12  # Strokes are drawn this many times larger, then shrunk, for clean edges
SLANT = 0.2
WIDEN = 1.2  # Letters drawn wider than their cells, for a heavier look
COLOURS = [(0.0, (255, 112, 16)), (0.55, (255, 214, 40)), (1.0, (255, 255, 255))]  # Top to bottom
OUTLINE = (12, 8, 16)
DROP = (70, 18, 10)

# Each letter is a cell 10 wide and 14 tall, given as strokes: lists of points, or ("arc", box, start, end)
GLYPHS = {
    "L": (8, [[(2, 1), (2, 12), (8, 12)]]),
    "A": (10, [[(2, 13), (2, 4), (5, 1), (8, 4), (8, 13)], [(2, 8), (8, 8)]]),
    "K": (10, [[(2, 1), (2, 13)], [(8, 1), (3, 7), (8, 13)]]),
    "E": (8, [[(7, 1), (2, 1), (2, 12), (7, 12)], [(2, 6.5), (6, 6.5)]]),
    "F": (8, [[(7, 1), (2, 1), (2, 13)], [(2, 6.5), (6, 6.5)]]),
    "I": (4, [[(2, 1), (2, 13)]]),
    "G": (10, [[(8, 3), (7, 1), (3, 1), (2, 3), (2, 11), (3, 12), (7, 12), (8, 11), (8, 7), (5.5, 7)]]),
    "H": (10, [[(2, 1), (2, 13)], [(8, 1), (8, 13)], [(2, 7), (8, 7)]]),
    "T": (10, [[(1, 1), (9, 1)], [(5, 1), (5, 13)]]),
    "R": (10, [[(2, 13), (2, 1), (7, 1), (8, 2), (8, 5), (7, 6.5), (2, 6.5)], [(5, 6.5), (8, 9.5), (8, 13)]]),
}


def word_mask(text, stroke, height):
    """The word as a filled mask at game pixels, with the letters slanted."""
    scale = height / 14.0 * FINE
    xscale = scale * WIDEN
    width_cells = sum(GLYPHS[c][0] for c in text)
    pad = int(stroke * scale) + int(SLANT * height * FINE) + 4
    w = int(width_cells * xscale) + pad * 2
    h = int(14 * scale) + pad * 2
    img = Image.new("L", (w, h), 0)
    draw = ImageDraw.Draw(img)
    x0 = pad
    for c in text:
        cell, strokes = GLYPHS[c]
        for line in strokes:
            points = [(x0 + x * xscale, pad + y * scale) for x, y in line]
            draw.line(points, fill=255, width=2)
        x0 += cell * xscale
    size = int(stroke * scale)
    mask = ndimage.maximum_filter(np.array(img) > 0, size=size)

    # Slanted so the tops lean right
    rows = np.arange(h)[:, None]
    shift = ((h - rows) * SLANT).astype(int)
    out = np.zeros((h, w + int(h * SLANT) + 1), bool)
    cols = np.arange(w)[None, :] + shift
    out[np.repeat(rows, w, 1), cols] = mask

    small_w = out.shape[1] // FINE
    small_h = out.shape[0] // FINE
    out = out[: small_h * FINE, : small_w * FINE]
    cover = out.reshape(small_h, FINE, small_w, FINE).mean(axis=(1, 3))
    small = cover >= 0.5
    ys, xs = np.nonzero(small)
    return small[ys.min(): ys.max() + 1, xs.min(): xs.max() + 1]


def gradient(height):
    out = np.zeros((height, 3))
    for y in range(height):
        t = y / max(height - 1, 1)
        for (t0, c0), (t1, c1) in zip(COLOURS, COLOURS[1:]):
            if t0 <= t <= t1:
                f = (t - t0) / (t1 - t0)
                out[y] = np.array(c0) * (1 - f) + np.array(c1) * f
                break
    return out


def build():
    lake = word_mask("LAKE", 3.0, 19)
    fighter = word_mask("FIGHTER", 3.0, 31)
    gap = 2
    margin = 4
    w = max(lake.shape[1], fighter.shape[1]) + margin * 2
    h = lake.shape[0] + gap + fighter.shape[0] + margin * 2
    letters = np.zeros((h, w), bool)
    colour = np.zeros((h, w, 3))
    top = margin
    for mask in (lake, fighter):
        left = (w - mask.shape[1]) // 2
        letters[top: top + mask.shape[0], left: left + mask.shape[1]] |= mask
        colour[top: top + mask.shape[0], left: left + mask.shape[1]] = gradient(mask.shape[0])[:, None, :]
        top += mask.shape[0] + gap

    outline = ndimage.binary_dilation(letters, structure=np.ones((3, 3)), iterations=2)
    drop = np.zeros_like(outline)
    drop[2:, 2:] = outline[:-2, :-2]
    drop &= ~outline

    rgba = np.zeros((h, w, 4), np.uint8)
    rgba[drop] = (*DROP, 255)
    rgba[outline] = (*OUTLINE, 255)
    rgba[letters, :3] = colour[letters].astype(np.uint8)
    rgba[letters, 3] = 255
    ys, xs = np.nonzero(rgba[:, :, 3])
    return rgba[: ys.max() + 1, : xs.max() + 1]


def main():
    rgba = build()
    OUT.parent.mkdir(parents=True, exist_ok=True)
    Image.fromarray(rgba).save(OUT)
    print(f"{OUT.relative_to(ROOT)}: {rgba.shape[1]} x {rgba.shape[0]}")
    if len(sys.argv) > 1:
        back = Image.new("RGBA", (rgba.shape[1] + 16, rgba.shape[0] + 16), (40, 90, 140, 255))
        back.alpha_composite(Image.fromarray(rgba), (8, 8))
        back.resize((back.width * 4, back.height * 4), Image.NEAREST).save(sys.argv[1])


if __name__ == "__main__":
    main()
