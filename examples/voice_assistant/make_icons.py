"""Rasterize the face icons (icons/*.svg) into rotated INDEX8 frames for face.c.

Index 0 is transparent, 1..15 are coverage levels. Writes icons.bin next to this script.
"""
import math, re, sys
from pathlib import Path
from PIL import Image, ImageChops, ImageDraw

SS = 4  # supersampling


def parse(d):
    toks = re.findall(r'[MmLlHhVvCcSsQqTtZz]|-?(?:\d+\.?\d*|\.\d+)(?:e-?\d+)?', d)
    subs, cur, i = [], [], 0
    x = y = sx = sy = 0.0
    cmd = None
    last_c = last_q = None

    def num():
        nonlocal i
        v = float(toks[i]); i += 1
        return v

    def bez(pts, n=16):
        out = []
        for k in range(1, n + 1):
            t = k / n
            if len(pts) == 3:
                (x0, y0), (x1, y1), (x2, y2) = pts
                out.append(((1-t)**2*x0+2*(1-t)*t*x1+t*t*x2, (1-t)**2*y0+2*(1-t)*t*y1+t*t*y2))
            else:
                (x0, y0), (x1, y1), (x2, y2), (x3, y3) = pts
                a, b, c, e = (1-t)**3, 3*(1-t)**2*t, 3*(1-t)*t*t, t**3
                out.append((a*x0+b*x1+c*x2+e*x3, a*y0+b*y1+c*y2+e*y3))
        return out

    while i < len(toks):
        if re.match(r'[A-Za-z]', toks[i]):
            cmd = toks[i]; i += 1
        rel = cmd.islower()
        C = cmd.upper()
        ox, oy = (x, y) if rel else (0.0, 0.0)
        if C == 'Z':
            if cur: subs.append(cur)
            cur = []; x, y = sx, sy; last_c = last_q = None
            continue
        if C == 'M':
            if cur: subs.append(cur)
            x, y = ox + num(), oy + num(); sx, sy = x, y; cur = [(x, y)]
            cmd = 'l' if rel else 'L'; last_c = last_q = None
            continue
        if C == 'L':
            x, y = ox + num(), oy + num(); cur.append((x, y)); last_c = last_q = None
        elif C == 'H':
            x = ox + num(); cur.append((x, y)); last_c = last_q = None
        elif C == 'V':
            y = oy + num(); cur.append((x, y)); last_c = last_q = None
        elif C == 'C':
            p1 = (ox + num(), oy + num()); p2 = (ox + num(), oy + num()); p3 = (ox + num(), oy + num())
            cur += bez([(x, y), p1, p2, p3]); last_c = p2; last_q = None; x, y = p3
        elif C == 'S':
            p1 = (2*x - last_c[0], 2*y - last_c[1]) if last_c else (x, y)
            p2 = (ox + num(), oy + num()); p3 = (ox + num(), oy + num())
            cur += bez([(x, y), p1, p2, p3]); last_c = p2; last_q = None; x, y = p3
        elif C == 'Q':
            p1 = (ox + num(), oy + num()); p2 = (ox + num(), oy + num())
            cur += bez([(x, y), p1, p2]); last_q = p1; last_c = None; x, y = p2
        elif C == 'T':
            p1 = (2*x - last_q[0], 2*y - last_q[1]) if last_q else (x, y)
            p2 = (ox + num(), oy + num())
            cur += bez([(x, y), p1, p2]); last_q = p1; last_c = None; x, y = p2
        else:
            raise ValueError(cmd)
    if cur: subs.append(cur)
    return subs


def load(svg):
    text = Path(svg).read_text(encoding='utf-8')
    subs = []
    for d in re.findall(r'\sd="([^"]+)"', text):
        subs += parse(d)
    return subs


def render(subs, w, h, scale, angle_deg):
    """Icon space 1024x1024 centred on (512,512) -> w x h frame, rotated clockwise."""
    a = math.radians(angle_deg)
    ca, sa = math.cos(a), math.sin(a)
    bw, bh = w * SS, h * SS
    acc = Image.new('1', (bw, bh), 0)
    for poly in subs:
        pts = []
        for px, py in poly:
            u, v = (px - 512) * scale, (py - 512) * scale
            pts.append((bw / 2 + (u * ca - v * sa) * SS, bh / 2 + (u * sa + v * ca) * SS))
        m = Image.new('1', (bw, bh), 0)
        if len(pts) > 2: ImageDraw.Draw(m).polygon(pts, fill=1)
        acc = ImageChops.logical_xor(acc, m)
    cov = acc.convert('L').resize((w, h), Image.BOX)
    return [round(c * 15 / 255) for c in list(cov.tobytes())]


# Frames are stored back to back in this order; sizes, angles and order must match face.c.
# Angles follow LVGL (clockwise positive). Scale: Echo 60 px icon x 1.4 = 84 px.
ICONS = [  # svg, frame w, h, scale, angles
    ('hand.svg', 100, 100, 84 / 1024, range(-25, -14, 2)),
    ('think.svg', 100, 100, 84 / 1024, range(-10, 11, 2)),
    ('question.svg', 64, 96, 76 / 1024, range(-10, 11, 2)),
]

if __name__ == '__main__':
    root = Path(__file__).resolve().parent
    data = bytearray()
    for svg, w, h, scale, angles in ICONS:
        subs = load(root / 'icons' / svg)
        for ang in angles:
            data += bytes(render(subs, w, h, scale, ang))
    (root / 'icons.bin').write_bytes(data)
    print(len(data), 'bytes')
