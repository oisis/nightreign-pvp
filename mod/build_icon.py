"""Target list icons for the "Invasion" entry (blue players, the invader in front red), the "Play as a
summon" entry (orange players, the summon in front blue) and the "Arena" entry (a blue and a red fighter
facing each other, their swords crossed between them).

    python3 build_icon.py <sblytbnd raw> <tpf raw> <out sblytbnd.dcx> <out tpf.dcx> [four more ...]
    python3 build_icon.py --png <out.png>          just draw the icon
    python3 build_icon.py --blocks <out dir>       icon_<id>.bc7: each icon's encoded blocks, row by
                                                   row, for the launcher (which has no encoder); also
                                                   the Arena's map tiles, maptile_m<pack>_<tile>.bc7
    python3 build_icon.py --png-map <out.png>      just draw the Arena's map tiles

Two sizes are added: the list icon and the large one shown in the description panel.

Menu icons are sub-rectangles of big atlas textures; a ".layout" XML file per atlas names them
("MENU_MenuIcon_<id>.png"). We draw into an unused corner of the DLC atlas SB_MenuIcon_DLC01_0 and add
one line to its layout, so no file changes size or structure. The atlas is BC7; our blocks are encoded
here (mode 6 only). Needs Pillow.
"""
import io
import re
import struct
import sys
from functools import lru_cache
from itertools import combinations
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageEnhance, ImageFilter

sys.path.insert(0, str(Path(__file__).parent))
from fsformats import bnd4_read, bnd4_replace, dcx_write_deflate

# id: (side, scheme). The list icon takes the Nightlord icon size, the large one (description panel)
# the Nightlords' large size (41820...); ids after the game's 41800-41812.
ICONS = {41813: (248, "invasion"), 41814: (460, "invasion"),   # "Invasion"
         41815: (248, "summon"), 41816: (460, "summon"),       # "Play as a summon"
         41817: (248, "arena"), 41818: (460, "arena")}         # "Arena"
ATLAS = "SB_MenuIcon_DLC01_0"
DDS_HEADER = 148         # "DDS " + header + DX10 extension


# --- drawing -------------------------------------------------------------------------------------

# Figure colours per icon: (back outline, back glow, back fill), (front outline, front glow, front fill).
SCHEMES = {
    # "Invasion": three blue players behind, the invader in front filled red.
    "invasion": (((95, 155, 235), (40, 110, 255), (8, 16, 40)), ((255, 150, 140), (255, 40, 40), (170, 22, 22))),
    # "Play as a summon": the summon in front filled blue, the host's squad behind in orange.
    "summon": (((245, 160, 70), (255, 120, 20), (8, 16, 40)), ((150, 200, 255), (40, 110, 255), (25, 70, 175))),
}


@lru_cache(maxsize=None)
def draw_master(scheme="invasion"):
    """The icon at 4x the 248-pixel design size: dark blue medallion, four figures, three behind and
    one filled in front (colours from SCHEMES); toned down to sit next to the game's faded Nightlord icons."""
    back, front = SCHEMES[scheme]
    k = 4
    n = 248 * k
    c = n // 2

    def disc(radius, blur=0):
        m = Image.new("L", (n, n), 0)
        ImageDraw.Draw(m).ellipse((c - radius, c - radius, c + radius, c + radius), fill=255)
        return m.filter(ImageFilter.GaussianBlur(blur)) if blur else m

    def flat(colour):
        return Image.new("RGBA", (n, n), colour)

    img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    r = 118 * k
    img.paste(flat((7, 12, 30, 255)), mask=disc(r))                           # medallion
    img.paste(flat((24, 48, 110, 255)), mask=ImageChops.multiply(disc(r), disc(70 * k, 34 * k)))

    def figure(x, y, s):
        """Mask of a hooded bust: head at (x, y), scale s (head radius in icon pixels)."""
        m = Image.new("L", (n, n), 0)
        d = ImageDraw.Draw(m)
        x, y, s = x * k, y * k, s * k
        d.ellipse((x - s, y - s, x + s, y + s), fill=255)
        top, w = y + s * 1.15, s * 2.1
        d.rounded_rectangle((x - w, top, x + w, top + s * 8), radius=s * 1.5, fill=255)
        return m

    # back to front: (x, y, head radius, outline colour, glow colour); the one in front is the invader
    for x, y, s, (colour, halo, fill) in ((124, 62, 15, back), (66, 88, 18, back), (182, 88, 18, back),
                                          (124, 112, 24, front)):
        body = figure(x, y, s)
        edge = ImageChops.subtract(body, body.filter(ImageFilter.MinFilter(4 * k + 1)))
        img.paste(flat(fill + (255,)), mask=body)                             # also hides the ones behind
        glow = edge.filter(ImageFilter.GaussianBlur(3 * k)).point(lambda v: min(255, v * 2))
        img.paste(flat(halo + (255,)), mask=ImageChops.multiply(glow, body.filter(ImageFilter.MaxFilter(8 * k + 1))))
        img.paste(flat(colour + (255,)), mask=edge)

    out = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    out.paste(img, mask=disc(r))                                              # clip to the medallion
    rim = ImageChops.subtract(disc(r), disc(r - 6 * k))
    out.paste(flat((58, 74, 112, 255)), mask=rim)
    inner = ImageChops.subtract(disc(r - 9 * k), disc(r - 11 * k))
    out.paste(flat((40, 80, 170, 255)), mask=inner)
    rgb = ImageEnhance.Brightness(ImageEnhance.Color(out.convert("RGB")).enhance(0.6)).enhance(0.72)
    rgb.putalpha(out.getchannel("A"))
    return rgb


@lru_cache(maxsize=None)
def draw_arena_master():
    """The Arena icon at 4x: the same medallion, a blue fighter on the left and a red one on the right standing
    face to face, each raising a sword so that the two blades cross in the air between them."""
    k = 4
    n = 248 * k
    c = n // 2

    def disc(radius, blur=0):
        m = Image.new("L", (n, n), 0)
        ImageDraw.Draw(m).ellipse((c - radius, c - radius, c + radius, c + radius), fill=255)
        return m.filter(ImageFilter.GaussianBlur(blur)) if blur else m

    def flat(colour):
        return Image.new("RGBA", (n, n), colour)

    def fighter(x, facing):
        """Mask of a standing hooded fighter seen from the side, at icon x, facing +1 (right) or -1 (left)."""
        m = Image.new("L", (n, n), 0)
        d = ImageDraw.Draw(m)
        def P(px, py):
            return ((x + facing * px) * k, py * k)
        d.ellipse((P(-13, 0)[0] if facing > 0 else P(13, 0)[0], 70 * k, (P(13, 0)[0] if facing > 0 else P(-13, 0)[0]), 96 * k), fill=255)  # head
        d.polygon([P(-16, 98), P(14, 98), P(22, 150), P(-22, 150)], fill=255)                                # torso
        d.polygon([P(-20, 148), P(-4, 148), P(-14, 198), P(-28, 198)], fill=255)                             # back leg
        d.polygon([P(0, 148), P(18, 148), P(30, 198), P(14, 198)], fill=255)                                 # front leg
        d.polygon([P(4, 104), P(16, 100), P(38, 84), P(44, 92), P(20, 116)], fill=255)                       # sword arm
        return m

    def sword(x, facing):
        """Mask of a blade held up and forward from the fighter's hand, tip over the medallion's centre."""
        m = Image.new("L", (n, n), 0)
        d = ImageDraw.Draw(m)
        hx, hy = x + facing * 41, 88                       # hand
        tx, ty = c / k + facing * 30, 38                   # tip past the centre: the blades cross
        dx, dy = tx - hx, ty - hy
        ln = (dx * dx + dy * dy) ** 0.5
        nx, ny = -dy / ln, dx / ln
        w = 4.5
        d.polygon([((hx + nx * w) * k, (hy + ny * w) * k), ((tx + nx * 1.5) * k, (ty + ny * 1.5) * k),
                   ((tx - nx * 1.5) * k, (ty - ny * 1.5) * k), ((hx - nx * w) * k, (hy - ny * w) * k)], fill=255)
        gx, gy = hx + dx / ln * 6, hy + dy / ln * 6        # guard across the blade
        d.line(((gx + nx * 12) * k, (gy + ny * 12) * k, (gx - nx * 12) * k, (gy - ny * 12) * k), fill=255, width=6 * k)
        return m

    img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    r = 118 * k
    img.paste(flat((7, 12, 30, 255)), mask=disc(r))                           # medallion
    img.paste(flat((24, 48, 110, 255)), mask=ImageChops.multiply(disc(r), disc(70 * k, 34 * k)))
    blue = ((150, 200, 255), (40, 110, 255), (25, 70, 175))
    red = ((255, 150, 140), (255, 40, 40), (170, 22, 22))
    for x, facing, (colour, halo, fill) in ((62, 1, blue), (186, -1, red)):
        blade = sword(x, facing)
        glow = blade.filter(ImageFilter.MaxFilter(4 * k + 1)).filter(ImageFilter.GaussianBlur(3 * k))
        img.paste(flat(halo + (255,)), mask=glow.point(lambda v: v * 2 // 3))
        img.paste(flat((205, 210, 220, 255)), mask=blade)
        body = fighter(x, facing)
        edge = ImageChops.subtract(body, body.filter(ImageFilter.MinFilter(4 * k + 1)))
        img.paste(flat(fill + (255,)), mask=body)
        glow = edge.filter(ImageFilter.GaussianBlur(3 * k)).point(lambda v: min(255, v * 2))
        img.paste(flat(halo + (255,)), mask=ImageChops.multiply(glow, body.filter(ImageFilter.MaxFilter(8 * k + 1))))
        img.paste(flat(colour + (255,)), mask=edge)

    out = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    out.paste(img, mask=disc(r))                                              # clip to the medallion
    rim = ImageChops.subtract(disc(r), disc(r - 6 * k))
    out.paste(flat((58, 74, 112, 255)), mask=rim)
    inner = ImageChops.subtract(disc(r - 9 * k), disc(r - 11 * k))
    out.paste(flat((40, 80, 170, 255)), mask=inner)
    rgb = ImageEnhance.Brightness(ImageEnhance.Color(out.convert("RGB")).enhance(0.6)).enhance(0.72)
    rgb.putalpha(out.getchannel("A"))
    return rgb


def draw_icon(size, scheme="invasion"):
    return (draw_arena_master() if scheme == "arena" else draw_master(scheme)).resize((size, size), Image.LANCZOS)


CHALLENGE_ICON = 21990   # item icon of "Challenge the Night" (goods 1291), 160 x 160 like the game's item icons


@lru_cache(maxsize=None)
def draw_swords():
    """Item icon: two crossed swords, steel with a dark red glow, on a transparent background (drawn at 4x)."""
    k = 4
    n = 160 * k
    img = Image.new("RGBA", (n, n), (0, 0, 0, 0))

    def sword(angle):
        m = Image.new("L", (n, n), 0)
        d = ImageDraw.Draw(m)
        c = n // 2
        blade = [(c - 7 * k, c + 26 * k), (c - 7 * k, c - 52 * k), (c, c - 66 * k), (c + 7 * k, c - 52 * k), (c + 7 * k, c + 26 * k)]
        d.polygon(blade, fill=255)
        d.rounded_rectangle((c - 24 * k, c + 26 * k, c + 24 * k, c + 33 * k), radius=3 * k, fill=255)   # guard
        d.rectangle((c - 4 * k, c + 33 * k, c + 4 * k, c + 56 * k), fill=255)                          # grip
        d.ellipse((c - 8 * k, c + 54 * k, c + 8 * k, c + 70 * k), fill=255)                            # pommel
        return m.rotate(angle, resample=Image.BICUBIC, center=(c, c))

    for angle in (40, -40):
        body = sword(angle)
        glow = body.filter(ImageFilter.MaxFilter(6 * k + 1)).filter(ImageFilter.GaussianBlur(5 * k))
        img.paste(Image.new("RGBA", (n, n), (150, 20, 20, 255)), mask=glow.point(lambda v: v * 3 // 4))
        img.paste(Image.new("RGBA", (n, n), (40, 34, 30, 255)), mask=body)
        inner = body.filter(ImageFilter.MinFilter(2 * k + 1))
        shade = Image.linear_gradient("L").resize((n, n)).rotate(angle)
        steel = Image.merge("RGB", [shade.point(lambda v: 150 + v * 90 // 255)] * 3).convert("RGBA")
        img.paste(steel, mask=inner)
    return img.resize((160, 160), Image.LANCZOS)


# --- the Arena's map tiles ---------------------------------------------------------------------------
# The Arena's map screen packs (launcher build_arena_map): M12 the 1v1 island (m60_42_39_80), M13 the Team Arena
# (m60_42_39_60). World tile 42_39 lies in MENU_MapTile_L0_01_04 (1 px per metre, x = 128 + local x, y = 128 - local z,
# row 0 north) and in the south-east quarter of L1_00_02 (0.5 px per metre). arena_map_<name>.png: the tile's top
# collision height per metre, from our built MSB's assets (0 none, else (height + 20) * 3), 256 x 256, north up.
# Blocks without land are left out (16 zero bytes: the launcher keeps its sea there); the others are drawn over the
# sea tile's mean colour (its RGB at alpha 51: the map's blue is the page under the tiles).
MAP_SEA = (154, 152, 144, 51)
MAP_TILES = {12: "island", 13: "team"}


def draw_arena_map(name, level):
    src = Image.open(Path(__file__).parent / f"arena_map_{name}.png").load()
    H = [[src[x, y] / 3 - 20 if src[x, y] else None for x in range(256)] for y in range(256)]
    if level == 1:                                        # the highest of each 2 x 2, into the south-east quarter
        half = [[max((v for v in (H[2 * y][2 * x], H[2 * y][2 * x + 1], H[2 * y + 1][2 * x], H[2 * y + 1][2 * x + 1]) if v is not None),
                     default=None) for x in range(128)] for y in range(128)]
        H = [[half[y - 128][x - 128] if x >= 128 and y >= 128 else None for x in range(256)] for y in range(256)]

    def z(x, y):
        v = H[min(max(y, 0), 255)][min(max(x, 0), 255)]
        return -5.0 if v is None else v

    def land(x, y):
        return 0 <= x < 256 and 0 <= y < 256 and H[y][x] is not None and H[y][x] > -1.0   # below: under the sea

    out = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
    px = out.load()
    for y in range(256):
        for x in range(256):
            if not land(x, y):
                continue
            gx, gy = (z(x + 1, y) - z(x - 1, y)) / 2, (z(x, y + 1) - z(x, y - 1)) / 2
            shade = min(max(1.0 + (-gx + gy) * 0.08, 0.7), 1.25)   # light from the north-west
            t = min(max((z(x, y) - 4.0) / 6.0, 0.0), 1.0)          # the forts' stone above 4 m
            rgb = [(g * (1 - t) + st * t) * shade for g, st in zip((150, 134, 96), (178, 172, 156))]
            if abs(gx) + abs(gy) > 2.5:
                rgb = [c * 0.6 for c in rgb]                        # steps and walls
            if not all(land(x + dx, y + dy) for dx in (-1, 0, 1) for dy in (-1, 0, 1)):
                rgb = (78, 62, 42)                                  # the shore
            px[x, y] = tuple(min(255, int(c)) for c in rgb) + (255,)
    return out


def arena_map_blocks(name, level):
    img = draw_arena_map(name, level)
    page = Image.new("RGBA", img.size, MAP_SEA)
    page.alpha_composite(img)
    alpha, px = img.getchannel("A").load(), page.load()
    out = []
    for by in range(64):
        for bx in range(64):
            if not any(alpha[bx * 4 + i % 4, by * 4 + i // 4] for i in range(16)):
                out.append(bytes(16))
            else:
                out.append(bc7_block(tuple(px[bx * 4 + i % 4, by * 4 + i // 4] for i in range(16))))
    return b"".join(out)


# --- BC7 -----------------------------------------------------------------------------------------

_WEIGHTS = (0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64)


@lru_cache(maxsize=None)
def bc7_block(pixels):
    """Encode a tuple of 16 RGBA tuples (row-major 4x4) as a BC7 mode 6 block: two RGBA endpoints, 4-bit indices.
    Endpoints are the pair of the block's own colours that gives the smallest error."""
    # Fully transparent pixels take the colour of the visible ones, so that an edge block is a
    # plain alpha ramp (one line in RGBA space) instead of a detour through black.
    seen = [p for p in pixels if p[3]]
    if seen and len(seen) < 16:
        tint = tuple(sum(p[i] for p in seen) // len(seen) for i in range(3))
        pixels = [p if p[3] else tint + (0,) for p in pixels]
    best = None
    for e0, e1 in combinations(sorted(set(pixels)), 2) if len(set(pixels)) > 1 else [(pixels[0],) * 2]:
        ends = []
        for e in (e0, e1):                     # 7 bits per channel plus one shared low bit
            pbit = e[3] & 1                    # keeps alpha 0 and 255 exact
            hi = [min(127, max(0, (ch - pbit + 1) >> 1)) for ch in e]
            ends.append((hi, pbit, [(h << 1) | pbit for h in hi]))
        a, b = ends[0][2], ends[1][2]
        palette = [[((64 - w) * p + w * q + 32) >> 6 for p, q in zip(a, b)] for w in _WEIGHTS]
        idx, error = [], 0
        for p in pixels:
            errs = [sum((x - y) ** 2 for x, y in zip(p, c)) for c in palette]
            i = min(range(16), key=errs.__getitem__)
            idx.append(i)
            error += errs[i]
        if best is None or error < best[0]:
            best = (error, ends, idx)
    _, ends, idx = best
    if idx[0] >= 8:                            # the first index is stored without its top bit
        ends.reverse()
        idx = [15 - i for i in idx]
    bits, pos = 1 << 6, 7                      # mode 6
    for ch in range(4):
        for hi, _, _ in ends:
            bits |= hi[ch] << pos
            pos += 7
    for _, pbit, _ in ends:
        bits |= pbit << pos
        pos += 1
    bits |= idx[0] << pos
    pos += 3
    for i in idx[1:]:
        bits |= i << pos
        pos += 4
    assert pos == 128
    return bits.to_bytes(16, "little")


# --- atlas ---------------------------------------------------------------------------------------

def tpf_textures(tpf):
    """{name: (offset, size)} of the DDS files in a TPF."""
    out = {}
    for i in range(struct.unpack_from("<I", tpf, 8)[0]):
        off, size, _, name_off = struct.unpack_from("<IIII", tpf, 0x10 + i * 0x14)
        end = name_off
        while tpf[end:end + 2] != b"\0\0":
            end += 2
        out[tpf[name_off:end].decode("utf-16le")] = (off, size)
    return out


def free_spot(used, size, width, height):
    """Top-left corner of an unused size x size square in the atlas, on the 4-pixel block grid.
    used: [(x, width, y, height)]."""
    pad = 4
    for y in range(height - size - pad, pad, -4):
        for x in range(width - size - pad, pad, -4):
            if all(x + size + pad <= ux or ux + uw + pad <= x or y + size + pad <= uy or uy + uh + pad <= y
                   for ux, uw, uy, uh in used):
                return x, y
    raise RuntimeError("no room in the atlas")


def main(bundle_path, tpf_path, out_bundle, out_tpf):
    bundle = Path(bundle_path).read_bytes()
    name, layout = next((n, b.decode()) for n, b in bnd4_read(bundle) if n.endswith(ATLAS + ".layout"))
    width, height = map(int, re.search(r'<TextureAtlas [^>]*width="(\d+)" height="(\d+)"', layout).groups())
    used = [tuple(map(int, m)) for m in
            re.findall(r'<SubTexture [^>]*x="(\d+)" width="(\d+)" y="(\d+)" height="(\d+)"', layout)]

    tpf = bytearray(Path(tpf_path).read_bytes())
    off, size = tpf_textures(tpf)[ATLAS]
    dds = bytes(tpf[off:off + size])
    assert dds[84:88] == b"DX10" and struct.unpack_from("<I", dds, 128)[0] == 98, "expected a BC7 atlas"
    assert struct.unpack_from("<II", dds, 12) == (height, width) and size == DDS_HEADER + width * height

    placed = {}
    for icon_id, (side, scheme) in ICONS.items():
        assert f"_{icon_id}." not in layout
        x, y = placed[icon_id] = free_spot(used, side, width, height)
        used.append((x, side, y, side))
        px = draw_icon(side, scheme).load()
        for by in range(side // 4):
            for bx in range(side // 4):
                block = tuple(px[bx * 4 + i % 4, by * 4 + i // 4] for i in range(16))
                at = off + DDS_HEADER + ((y // 4 + by) * (width // 4) + x // 4 + bx) * 16
                tpf[at:at + 16] = bc7_block(block)
        line = (f'\t<SubTexture name="MENU_MenuIcon_{icon_id}.png" x="{x}" width="{side}" y="{y}" height="{side}"'
                f' originalWidth="{side}" originalHeight="{side}" half="0"/>\r\n')
        layout = layout.replace("</TextureAtlas>", line + "</TextureAtlas>")

    # Check: decode the patched atlas the way a GPU would and compare with what we drew.
    atlas = Image.open(io.BytesIO(bytes(tpf[off:off + size]))).convert("RGBA")
    for icon_id, (x, y) in placed.items():
        side, scheme = ICONS[icon_id]
        black = Image.new("RGBA", (side, side), (0, 0, 0, 255))   # compare as seen on a background
        diff = ImageChops.difference(Image.alpha_composite(black, atlas.crop((x, y, x + side, y + side))),
                                     Image.alpha_composite(black, draw_icon(side, scheme)))
        worst = max(hi for _, hi in diff.getextrema())
        mean = sum(n * v for v, n in enumerate(diff.convert("L").histogram())) / side ** 2
        # single pixels where the red outline crosses a blue one are the weak spot of a one-line fit
        assert mean < 3 and worst < 128, f"BC7 encoding is off: mean {mean:.1f}, worst {worst}"
        print(f"icon {icon_id}: {side}x{side} at ({x}, {y}) in {ATLAS}, mean error {mean:.1f}")

    for path, data in ((out_bundle, bnd4_replace(bundle, {name: layout.encode()})), (out_tpf, bytes(tpf))):
        Path(path).parent.mkdir(parents=True, exist_ok=True)
        Path(path).write_bytes(dcx_write_deflate(data))


if __name__ == "__main__":
    if sys.argv[1] == "--blocks":
        for icon_id, (side, scheme) in ICONS.items():
            px = draw_icon(side, scheme).load()
            data = b"".join(bc7_block(tuple(px[bx * 4 + i % 4, by * 4 + i // 4] for i in range(16)))
                            for by in range(side // 4) for bx in range(side // 4))
            Path(sys.argv[2]).mkdir(parents=True, exist_ok=True)
            Path(sys.argv[2], f"icon_{icon_id}.bc7").write_bytes(data)
        px = draw_swords().load()
        data = b"".join(bc7_block(tuple(px[bx * 4 + i % 4, by * 4 + i // 4] for i in range(16)))
                        for by in range(40) for bx in range(40))
        Path(sys.argv[2], f"icon_{CHALLENGE_ICON}.bc7").write_bytes(data)
        for pack, name in MAP_TILES.items():
            for level, tile in ((0, "L0_01_04"), (1, "L1_00_02")):
                Path(sys.argv[2], f"maptile_m{pack}_{tile}.bc7").write_bytes(arena_map_blocks(name, level))
    elif sys.argv[1] == "--png-map":
        sheet = Image.new("RGBA", (1024, 256), (30, 45, 90, 255))
        for i, (name, level) in enumerate((("island", 0), ("island", 1), ("team", 0), ("team", 1))):
            page = Image.new("RGBA", (256, 256), MAP_SEA)
            page.alpha_composite(draw_arena_map(name, level))
            sheet.alpha_composite(page, (i % 4 * 256, 0))
        sheet.save(sys.argv[2])
    elif sys.argv[1] == "--png-swords":
        draw_swords().save(sys.argv[2])
    elif sys.argv[1] == "--png":
        draw_icon(int(sys.argv[3]) if len(sys.argv) > 3 else 248,
                  sys.argv[4] if len(sys.argv) > 4 else "invasion").save(sys.argv[2])
    else:
        for i in range(1, len(sys.argv), 4):   # one process for all sets: encoded blocks are cached
            main(*sys.argv[i:i + 4])
