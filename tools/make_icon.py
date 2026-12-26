"""Generates assets/app.ico (pure Python, no third-party dependencies)."""
import math
import struct
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "assets" / "app.ico"


def clamp(x, lo=0.0, hi=1.0):
    return lo if x < lo else hi if x > hi else x


def mix(a, b, t):
    return a + (b - a) * t


def smoothstep(e0, e1, x):
    t = clamp((x - e0) / (e1 - e0))
    return t * t * (3 - 2 * t)


def rounded_rect_sdf(x, y, cx, cy, hw, hh, r):
    dx = abs(x - cx) - (hw - r)
    dy = abs(y - cy) - (hh - r)
    ax = max(dx, 0.0)
    ay = max(dy, 0.0)
    return math.hypot(ax, ay) + min(max(dx, dy), 0.0) - r


def sample(u, v):
    """Returns straight RGBA (r,g,b,a) in 0..1 for a point in unit square."""
    # outer rounded-square mask
    sd_outer = rounded_rect_sdf(u, v, 0.5, 0.5, 0.47, 0.47, 0.215)
    if sd_outer > 0.0:
        return (0.0, 0.0, 0.0, 0.0)

    # background gradient (#213E6D -> #0A152B), slightly diagonal
    t = clamp(0.62 * v + 0.38 * (1.0 - u * 0.35))
    r = mix(0x23 / 255, 0x0A / 255, t)
    g = mix(0x41 / 255, 0x16 / 255, t)
    b = mix(0x72 / 255, 0x2D / 255, t)

    # soft light in the upper-left, cyan glow in the upper-right
    d = math.hypot(u - 0.26, v - 0.2)
    k = max(0.0, 1.0 - d / 0.62) ** 2 * 0.20
    r, g, b = r + k * 0.35, g + k * 0.55, b + k * 0.9
    d = math.hypot(u - 0.80, v - 0.26)
    k = max(0.0, 1.0 - d / 0.48) ** 2 * 0.22
    r, g, b = r + k * 0.08, g + k * 0.55, b + k * 0.75

    # warm orange glow behind the equals sign
    d = math.hypot((u - 0.5) * 1.05, v - 0.52)
    k = max(0.0, 1.0 - d / 0.42) ** 2 * 0.20
    r, g, b = r + k * 0.95, g + k * 0.38, b + k * 0.16

    # inner border highlight
    edge = smoothstep(-0.050, -0.010, sd_outer)
    r, g, b = mix(r, 0.62, edge * 0.34), mix(g, 0.74, edge * 0.34), mix(b, 0.92, edge * 0.34)

    # shared shadow under the two bars
    bar_w, bar_h, bar_r = 0.48, 0.080, 0.040
    for cy in (0.405, 0.595):
        sd_sh = rounded_rect_sdf(u, v, 0.5, cy + 0.022, bar_w * 0.5, bar_h * 0.5, bar_r)
        sh = (1.0 - smoothstep(-0.02, 0.045, sd_sh)) * 0.42
        r, g, b = r * (1 - sh), g * (1 - sh), b * (1 - sh)

    # two gradient bars (#FFD28C -> #FF7D57)
    for cy in (0.405, 0.595):
        sd = rounded_rect_sdf(u, v, 0.5, cy, bar_w * 0.5, bar_h * 0.5, bar_r)
        if sd <= 0.002:
            cov = 1.0 - smoothstep(-0.0035, 0.0035, sd)
            ty = clamp((v - (cy - bar_h * 0.5)) / bar_h)
            # slightly brighter toward the top, warmer toward the left
            tx = clamp((u - (0.5 - bar_w * 0.5)) / bar_w)
            br = mix(0xFF, 0xFF, ty) / 255
            bg = mix(0xD2 / 255, 0x74 / 255, ty)
            bb = mix(0x8E / 255, 0x4F / 255, ty)
            # small highlight along the top edge
            if ty < 0.30:
                hl = (1.0 - ty / 0.30) * 0.24
                br, bg, bb = mix(br, 1.0, hl), mix(bg, 0.95, hl), mix(bb, 0.82, hl)
            # subtle warm shading at bottom
            if ty > 0.72:
                sb = (ty - 0.72) / 0.28 * 0.12
                br, bg, bb = br * (1 - sb), bg * (1 - sb * 1.2), bb * (1 - sb * 1.4)
            r = mix(r, br, cov)
            g = mix(g, bg, cov)
            b = mix(b, bb, cov)

    # tiny specular dot near the top-left corner
    d = math.hypot(u - 0.5, v - 0.14)
    if d < 0.045:
        k = (1 - d / 0.045) * 0.20
        r, g, b = mix(r, 0.85, k), mix(g, 0.93, k), mix(b, 1.0, k)

    return (clamp(r), clamp(g), clamp(b), 1.0)


def render(size, ss=4):
    out = bytearray()
    inv = 1.0 / size
    for py in range(size):
        row = bytearray([0])
        for px in range(size):
            ar = ag = ab = aa = 0.0
            for sy in range(ss):
                for sx in range(ss):
                    u = (px + (sx + 0.5) / ss) * inv
                    v = (py + (sy + 0.5) / ss) * inv
                    r, g, b, a = sample(u, v)
                    ar += r * a
                    ag += g * a
                    ab += b * a
                    aa += a
            n = ss * ss
            a = aa / n
            if aa > 0:
                r, g, b = ar / aa, ag / aa, ab / aa
            else:
                r = g = b = 0.0
            row += bytes((
                int(round(clamp(r) * 255)),
                int(round(clamp(g) * 255)),
                int(round(clamp(b) * 255)),
                int(round(clamp(a) * 255)),
            ))
        out += row
    return bytes(out)


def png_encode(size, raw):
    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    ihdr = struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")


def main():
    sizes = [16, 24, 32, 48, 64, 128, 256]
    images = []
    for s in sizes:
        ss = 2 if s >= 128 else 4
        png = png_encode(s, render(s, ss))
        images.append((s, png))
    header = struct.pack("<HHH", 0, 1, len(images))
    offset = 6 + 16 * len(images)
    entries = bytearray()
    data = bytearray()
    for s, png in images:
        entries += struct.pack("<BBBBHHII", 0 if s == 256 else s, 0 if s == 256 else s, 0, 0, 1, 32, len(png), offset)
        data += png
        offset += len(png)
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_bytes(header + entries + data)
    print(f"wrote {OUT} ({OUT.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
