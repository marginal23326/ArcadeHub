#!/usr/bin/env python3
"""Bakes the generated assets. Run only when the font or icon design changes.

    pip install pillow fonttools
    python3 tools/bake_assets.py /path/to/inter-otf-directory

Outputs:
    app/src/main/assets/font.bin          glyph atlas used by the renderer
    app/src/main/res/drawable/app_banner.xml   Android TV launcher banner
    app/src/main/res/drawable/ic_launcher_*.xml   adaptive icon layers
"""
import math
import struct
import sys
from pathlib import Path

from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent / "app/src/main"
ATLAS = 1024
ASCII = [chr(c) for c in range(32, 127)] + ["\u00b7", "\u00d7"]

# Pixel sizes for a 1280x720 framebuffer, in TextStyle order (gfx/font.h).
FACES = [
    ("Inter-SemiBold.otf", 19, ASCII),  # Caption
    ("Inter-SemiBold.otf", 23, ASCII),  # Body
    ("Inter-Bold.otf", 29, ASCII),      # Label
    ("Inter-Bold.otf", 37, ASCII),      # Heading
    ("Inter-Bold.otf", 56, ASCII),      # Title
    ("Inter-Bold.otf", 104, [c for c in ASCII if c <= "Z" or c == "\u00d7"]),  # Display
]


def bake_font(font_dir: Path) -> None:
    atlas = Image.new("L", (ATLAS, ATLAS), 0)
    ImageDraw.Draw(atlas).rectangle([0, 0, 5, 5], fill=255)  # solid texel block
    x, y, row = 8, 0, 8
    faces = []

    for name, size, chars in FACES:
        font = ImageFont.truetype(str(font_dir / name), size)
        cap_height = -font.getbbox("H", anchor="ls")[1]
        glyphs = []
        for ch in chars:
            x0, y0, x1, y1 = font.getbbox(ch, anchor="ls")
            w, h = x1 - x0, y1 - y0
            if ch == " ":
                w = h = 0
            if w and h:
                if x + w + 2 > ATLAS:
                    x, y, row = 0, y + row, 0
                if y + h + 2 > ATLAS:
                    sys.exit("atlas is full")
                cell = Image.new("L", (w, h), 0)
                ImageDraw.Draw(cell).text((-x0, -y0), ch, font=font, fill=255, anchor="ls")
                atlas.paste(cell, (x + 1, y + 1))
                glyphs.append((ord(ch), x + 1, y + 1, w, h, x0, y0, font.getlength(ch)))
                x += w + 2
                row = max(row, h + 2)
            else:
                glyphs.append((ord(ch), 0, 0, 0, 0, 0, 0, font.getlength(ch)))
        faces.append((size, cap_height, sorted(glyphs)))

    out = bytearray(struct.pack("<4sHHHH", b"AHF1", ATLAS, ATLAS, len(faces), 0))
    for size, cap_height, glyphs in faces:
        out += struct.pack("<HHf", size, len(glyphs), cap_height)
        for glyph in glyphs:
            out += struct.pack("<IHHHHhhf", *glyph)
    out += atlas.tobytes()
    (ROOT / "assets/font.bin").write_bytes(out)
    print(f"font.bin: {len(out)} bytes, atlas used up to y={y + row}")


def text_path(font: TTFont, text: str, size: float, left: float, baseline: float):
    """Returns (svg path data list, total advance) for a line of text."""
    glyph_set, cmap = font.getGlyphSet(), font.getBestCmap()
    scale = size / font["head"].unitsPerEm
    paths, pen_x = [], left
    for ch in text:
        glyph = glyph_set[cmap[ord(ch)]]
        pen = SVGPathPen(glyph_set, ntos=lambda v: f"{v:.1f}".rstrip("0").rstrip("."))
        glyph.draw(pen)
        if pen.getCommands():
            paths.append((pen.getCommands(), pen_x, baseline, scale))
        pen_x += glyph.width * scale
    return paths, pen_x - left


# --- The launcher icon and TV banner ---------------------------------------
# A joystick for the hub, with the games in it: a jelly for a ball top, a neon
# snake chasing a spark in orbit round it, and a stacked block for a base.
# Coordinates are those of the 108dp adaptive icon (safe circle: radius 33).

SKY = "#0D0B22"
RING = (54.0, 48.0, 29.0, 10.5, math.radians(-16))  # centre, radii, tilt


def circle(x, y, r, ry=None):
    ry = r if ry is None else ry
    return f"M{x - r:.2f},{y:.2f}a{r},{ry} 0 1 0 {2 * r},0a{r},{ry} 0 1 0 {-2 * r},0z"


def polygon(*points):
    return "M" + "L".join(f"{x:.2f},{y:.2f}" for x, y in points) + "z"


def sparkle(x, y, r):
    q = r * 0.16
    return (f"M{x},{y - r}Q{x + q},{y - q} {x + r},{y}Q{x + q},{y + q} {x},{y + r}"
            f"Q{x - q},{y + q} {x - r},{y}Q{x - q},{y - q} {x},{y - r}z")


def orbit(t):
    cx, cy, rx, ry, tilt = RING
    x, y = rx * math.cos(t), ry * math.sin(t)
    return (cx + x * math.cos(tilt) - y * math.sin(tilt),
            cy + x * math.sin(tilt) + y * math.cos(tilt))


def body(t0, t1, w0, w1, grow=0.0, steps=40):
    """A band along the orbit, tapering from width w0 to w1."""
    left, right = [], []
    for i in range(steps + 1):
        t = t0 + (t1 - t0) * i / steps
        (ax, ay), (bx, by) = orbit(t - 0.01), orbit(t + 0.01)
        length = math.hypot(bx - ax, by - ay)
        nx, ny = (ay - by) / length, (bx - ax) / length
        half = (w0 + (w1 - w0) * i / steps) / 2 + grow * min(1.0, i / steps * 4)
        x, y = orbit(t)
        left.append((x + nx * half, y + ny * half))
        right.append((x - nx * half, y - ny * half))
    return polygon(*left, *reversed(right))


def linear(x0, y0, x1, y1, *colors):
    return ("linear", (x0, y0, x1, y1), colors)


def radial(x, y, r, *colors):
    return ("radial", (x, y, r), colors)


def shape(fill, data, even_odd=False):
    return (fill, data, even_odd)


def backdrop(width=108, height=108, x=54, y=45, r=66):
    stars = [(32, 30, 3.4), (76, 29, 2.4), (83, 65, 2.8), (25, 68, 1.8)]
    return [shape(radial(x, y, r, "#4A3090", "#221A52", SKY), f"M0,0h{width}v{height}h{-width}z")], stars


def emblem():
    head_at = 0.72 * math.pi
    neck = body(0.0, head_at, 4.6, 7.0)
    hx, hy = orbit(head_at)
    ax, ay = orbit(head_at - 0.02)
    length = math.hypot(hx - ax, hy - ay)
    fx, fy = (hx - ax) / length, (hy - ay) / length  # forwards
    sx, sy = -fy, fx
    if sy > 0:
        sx, sy = -sx, -sy  # towards the top of the head
    px, py = orbit(1.02 * math.pi)

    layers = [
        shape(radial(54, 43, 31, "#80FF6FB5", "#00FF6FB5"), circle(54, 43, 31)),
        # The far half of the snake, dimmer, passes behind.
        shape(linear(30, 45, 83, 40, "#176C8E", "#22C7B8"), body(-0.78 * math.pi, 0.0, 1.8, 4.6)),
        # The block it all stands on.
        shape("#F29A38", polygon((32, 70), (54, 79), (54, 87), (32, 78))),
        shape("#C4622C", polygon((54, 79), (76, 70), (76, 78), (54, 87))),
        shape(linear(40, 62, 68, 78, "#FFE08A", "#FFBC48"), polygon((54, 61), (76, 70), (54, 79), (32, 70))),
        shape("#FFF1B8", polygon((32, 70), (54, 79), (76, 70), (76, 71.3), (54, 80.3), (32, 71.3))),
        # Collar and lever.
        shape("#7A3A2E", circle(54, 70, 7.5, 3.2)),
        shape(linear(50.5, 0, 57.5, 0, "#FFFFFF", "#9AA3CF"), "M50.8,56h6.4v13.2q-3.2,2.2 -6.4,0z"),
        # The jelly.
        shape(radial(48, 35.5, 27, "#FFD3E6", "#FF66A8", "#C22A7E"), circle(54, 43, 17)),
        shape("#B3FFFFFF", circle(46.6, 33.6, 4.2, 2.8)),
        shape("#3A0F38", circle(48.6, 42, 2.3, 2.9)),
        shape("#3A0F38", circle(60.4, 42, 2.3, 2.9)),
        shape("#FFFFFF", circle(49.3, 40.9, 0.85)),
        shape("#FFFFFF", circle(61.1, 40.9, 0.85)),
        shape("#3A0F38", "M50.6,47.4q3.9,4.6 7.8,0q-3.9,1.5 -7.8,0z"),
        shape("#80FF2E7E", circle(43.6, 47, 2.6, 1.6)),
        shape("#80FF2E7E", circle(65.4, 47, 2.6, 1.6)),
        # The near half, outlined so it lifts off what is behind it.
        shape(SKY, body(0.0, head_at, 4.6, 7.0, grow=1.3)),
        shape(linear(83, 40, 38, 61, "#22C7B8", "#4ADE80", "#A9F56B"), neck),
        shape("#FF4F6D", polygon(*(
            (hx + fx * along + sx * across, hy + fy * along + sy * across)
            for along, across in ((4.0, 0.7), (7.6, 0.7), (9.8, 2.2), (8.9, 0.0),
                                  (9.8, -2.2), (7.6, -0.7), (4.0, -0.7))))),
        shape(SKY, circle(round(hx, 2), round(hy, 2), 6.6)),
        shape("#A9F56B", circle(round(hx, 2), round(hy, 2), 5.3)),
    ]
    for side in (1.0, -0.55):  # eyes
        ex = hx + fx * 1.4 + sx * side * 2.4
        ey = hy + fy * 1.4 + sy * side * 2.4
        layers.append(shape("#FFFFFF", circle(round(ex, 2), round(ey, 2), 1.75)))
        layers.append(shape(SKY, circle(round(ex + fx * 0.6, 2), round(ey + fy * 0.6, 2), 0.95)))
    layers += [
        # The ember it is after.
        shape(radial(round(px, 2), round(py, 2), 8, "#CCFFB547", "#00FFB547"), circle(round(px, 2), round(py, 2), 8)),
        shape("#FFF4C2", sparkle(round(px, 2), round(py, 2), 4.6)),
    ]
    return layers


def silhouette():
    """For themed icons: the joystick alone, in one colour."""
    face = circle(48.4, 42, 2.6, 3.2) + circle(59.6, 42, 2.6, 3.2) + "M50,48q4,5.5 8,0q-4,1.6 -8,0z"
    return [
        shape("#FFFFFF", circle(54, 43, 17) + face, even_odd=True),
        shape("#FFFFFF", "M50.8,58.5h6.4v11q-3.2,2.2 -6.4,0z"),
        shape("#FFFFFF", "M47,64L32,70L54,79L76,70L61,64L61,69.5C61,74.5 47,74.5 47,69.5z"),
        shape("#FFFFFF", polygon((32, 72), (54, 81), (76, 72), (76, 78), (54, 87), (32, 78))),
    ]


def vector_path(layer, indent):
    fill, data, even_odd = layer
    pad = " " * indent
    rule = f'\n{pad}    android:fillType="evenOdd"' if even_odd else ""
    if isinstance(fill, str):
        return [f'{pad}<path{rule}\n{pad}    android:fillColor="{fill}"\n{pad}    android:pathData="{data}" />']
    kind, at, colors = fill
    where = (f'android:startX="{at[0]}" android:startY="{at[1]}" android:endX="{at[2]}" android:endY="{at[3]}"'
             if kind == "linear" else
             f'android:centerX="{at[0]}" android:centerY="{at[1]}" android:gradientRadius="{at[2]}"')
    out = [f'{pad}<path{rule}\n{pad}    android:pathData="{data}">',
           f'{pad}    <aapt:attr name="android:fillColor">',
           f'{pad}        <gradient android:type="{kind}" {where}>']
    for i, color in enumerate(colors):
        out.append(f'{pad}            <item android:offset="{i / (len(colors) - 1):g}" android:color="{color}" />')
    out += [f'{pad}        </gradient>', f'{pad}    </aapt:attr>', f'{pad}</path>']
    return out


def write_vector(name, width, height, view_width, view_height, body_lines):
    lines = ['<?xml version="1.0" encoding="utf-8"?>',
             "<!-- Generated by tools/bake_assets.py -->",
             '<vector xmlns:android="http://schemas.android.com/apk/res/android"',
             '    xmlns:aapt="http://schemas.android.com/aapt"',
             f'    android:width="{width}dp"',
             f'    android:height="{height}dp"',
             f'    android:viewportWidth="{view_width}"',
             f'    android:viewportHeight="{view_height}">',
             *body_lines,
             "</vector>"]
    (ROOT / f"res/drawable/{name}.xml").write_text("\n".join(lines) + "\n")


def paths(layers, indent=4):
    return [line for layer in layers for line in vector_path(layer, indent)]


def bake_icon() -> None:
    sky, stars = backdrop()
    sky += [shape("#99FFFFFF", sparkle(x, y, r)) for x, y, r in stars]
    write_vector("ic_launcher_background", 108, 108, 108, 108, paths(sky))
    write_vector("ic_launcher_foreground", 108, 108, 108, 108, paths(emblem()))
    write_vector("ic_launcher_monochrome", 108, 108, 108, 108, paths(silhouette()))


def bake_banner(font_dir: Path) -> None:
    font = TTFont(str(font_dir / "Inter-Bold.otf"))
    sky, _ = backdrop(320, 180, 76, 80, 230)
    stars = [(20, 28, 5), (133, 30, 3.5), (298, 36, 4.5), (150, 152, 3), (286, 146, 3.5), (30, 148, 2.5)]
    sky += [shape("#99FFFFFF", sparkle(x, y, r)) for x, y, r in stars]
    lines = paths(sky)
    # The icon's emblem, enlarged, beside the name.
    lines.append('    <group android:translateX="-35.4" android:translateY="-19.4" '
                 'android:scaleX="2.05" android:scaleY="2.05">')
    lines += paths(emblem(), 8)
    lines.append("    </group>")

    for text, baseline, color in (("Arcade", 86, "#F6F4FF"), ("Hub", 128, "#FFC75A")):
        glyphs, _ = text_path(font, text, 42, 148, baseline)
        for data, x, y, scale in glyphs:
            # Font outlines are y-up, vector drawables are y-down.
            lines.append(f'    <group android:translateX="{x:.2f}" android:translateY="{y}" '
                         f'android:scaleX="{scale:.5f}" android:scaleY="{-scale:.5f}">')
            lines += paths([shape(color, data)], 8)
            lines.append("    </group>")
    write_vector("app_banner", 160, 90, 320, 180, lines)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    bake_font(Path(sys.argv[1]))
    bake_banner(Path(sys.argv[1]))
    bake_icon()
