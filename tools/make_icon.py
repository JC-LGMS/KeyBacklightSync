# SPDX-FileCopyrightText: 2026 Jean-Cyril Poiraud <jclgms@gmail.com>
# SPDX-License-Identifier: GPL-3.0-or-later
"""Génère assets/appicon.png et src/KeyBacklightSync.ico (aucune dépendance hors Pillow)."""
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
SIZES = [16, 20, 24, 32, 40, 48, 64, 128, 256]


def gradient(size):
    grad = Image.new("RGB", (size, size))
    px = grad.load()
    for y in range(size):
        for x in range(size):
            t = (x + y) / (2 * size - 2)
            px[x, y] = (
                round(22 + (14 - 22) * t),
                round(46 + (116 - 46) * t),
                round(86 + (198 - 86) * t),
            )
    return grad


def render(size, preview=False):
    """Dessine l'icône à 'size' px (coordonnées normalisées sur 1024)."""
    work = size * 4
    k = work / 1024
    grad = gradient(work)
    mask = Image.new("L", (work, work), 0)
    ImageDraw.Draw(mask).rounded_rectangle(
        (0, 0, work - 1, work - 1), radius=round(220 * k), fill=255
    )
    img = Image.new("RGBA", (work, work), (0, 0, 0, 0))
    img.paste(grad, (0, 0), mask)
    d = ImageDraw.Draw(img)

    def pt(x, y):
        return (round(x * k), round(y * k))

    small = size <= 24

    # Soleil (luminosité de l'écran) au centre supérieur.
    cx, cy = 512, 352
    sun_r = 112
    d.ellipse(
        (round((cx - sun_r) * k), round((cy - sun_r) * k),
         round((cx + sun_r) * k), round((cy + sun_r) * k)),
        fill=(255, 255, 255, 255),
    )
    import math

    ray_inner, ray_outer = 156, 214
    ray_w = 30 if not small else 40
    for i in range(8):
        ang = i * math.pi / 4
        x1, y1 = pt(cx + ray_inner * math.cos(ang), cy + ray_inner * math.sin(ang))
        x2, y2 = pt(cx + ray_outer * math.cos(ang), cy + ray_outer * math.sin(ang))
        w = max(2, round(ray_w * k))
        d.line([(x1, y1), (x2, y2)], fill=(255, 255, 255, 255), width=w)
        r = w // 2
        for x, y in ((x1, y1), (x2, y2)):
            d.ellipse((x - r, y - r, x + r, y + r), fill=(255, 255, 255, 255))

    # Clavier en bas : plateau blanc arrondi + touches creusées.
    kb = (188, 596, 836, 800)
    kb_radius = 46 if not small else 60
    d.rounded_rectangle(
        (round(kb[0] * k), round(kb[1] * k), round(kb[2] * k), round(kb[3] * k)),
        radius=round(kb_radius * k),
        fill=(255, 255, 255, 255),
    )

    key_color = (30, 72, 132, 255)
    rows = 2 if small else 3
    cols = 3 if small else 5
    pad_x = 44
    pad_y = 38
    gap = 26
    inner_w = (kb[2] - kb[0]) - 2 * pad_x
    inner_h = (kb[3] - kb[1]) - 2 * pad_y
    key_w = (inner_w - (cols - 1) * gap) / cols
    key_h = (inner_h - (rows - 1) * gap) / rows
    for r in range(rows):
        for c in range(cols):
            # Dernière rangée : espace centrale (touches fusionnées) si 3 rangées.
            if rows == 3 and r == 2 and c == 2:
                x0 = kb[0] + pad_x + c * (key_w + gap)
                d.rounded_rectangle(
                    (round(x0 * k), round((kb[1] + pad_y + r * (key_h + gap)) * k),
                     round((x0 + key_w) * k),
                     round((kb[1] + pad_y + r * (key_h + gap) + key_h) * k)),
                    radius=round(10 * k),
                    fill=key_color,
                )
                continue
            x0 = kb[0] + pad_x + c * (key_w + gap)
            y0 = kb[1] + pad_y + r * (key_h + gap)
            d.rounded_rectangle(
                (round(x0 * k), round(y0 * k),
                 round((x0 + key_w) * k), round((y0 + key_h) * k)),
                radius=round(12 * k),
                fill=key_color,
            )

    if preview:
        return img
    return img.resize((size, size), Image.Resampling.LANCZOS)


big = render(1024)
big.save(ROOT / "assets" / "appicon.png")

rendered = [render(s) for s in SIZES]
rendered[-1].save(
    ROOT / "src" / "KeyBacklightSync.ico",
    format="ICO",
    sizes=[(s, s) for s in SIZES],
    append_images=rendered[:-1],
)
print("OK", ROOT / "assets" / "appicon.png", ROOT / "src" / "KeyBacklightSync.ico")
