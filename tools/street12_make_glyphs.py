#!/usr/bin/env python3
"""street12-nx (2026-12-05, the user's Switch polish): the button prompts FIFA Street draws with Xbox 360 names (LB, RB,
LT, RT, LS, RS, the Back button's arrow), drawn again with the Switch's names (L, R, ZL, ZR, the L / R sticks, -), as
DDS files named after the game texture they replace (texture_tools.cpp's replace_textures, the hash its dump gives).

Every pixel is drawn here (shapes, letters in Roboto Bold, arrows): nothing of the game's art is copied; the controller
diagrams are the user's approved Pro Controller picture (tools/art/pro_controller_approved.jpg). Only the
placement (where each glyph sits in its texture, the sizes, the colours, the arrows' dash positions) was measured on
the game's own textures (the dumps of 2026-12-05, out/polish) and is written below as numbers. The A/B/X/Y glyphs are not
here: in menus they already read as the Switch's letters, and in the match street12_glyphs.cpp shows each one's partner.

  python tools/street12_make_glyphs.py [--out dist/switch/street12-nx/textures/replace] [--preview out/polish/new_glyphs.png]
"""
import argparse
import math
import os
import struct

import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONT = os.path.join(ROOT, 'sdk', 'thirdparty', 'tracy', 'profiler', 'src', 'font', 'Roboto-Bold.ttf')
SS = 4  # supersampling

BODY = (14, 14, 14, 255)       # the black glyphs' body
RING = (205, 205, 205, 255)    # their outline
TEXT = (255, 255, 255, 255)
DISC = (95, 96, 95, 76)        # the trick icons' translucent stick disc
DISC_EDGE = (120, 121, 120, 110)
DISC_TEXT = (215, 216, 215, 255)
GREEN = (52, 170, 80, 255)


def font(px):
    return ImageFont.truetype(FONT, int(px * SS))


def canvas(w, h):
    im = Image.new('RGBA', (w * SS, h * SS), (0, 0, 0, 0))
    return im, ImageDraw.Draw(im)


def S(v):
    return v * SS


def text_centered(d, cx, cy, s, px, fill):
    f = font(px)
    l, t, r, b = d.textbbox((0, 0), s, font=f)
    d.text((S(cx) - (l + r) / 2, S(cy) - (t + b) / 2), s, font=f, fill=fill)


def finish(im, w, h):
    return im.resize((w, h), Image.LANCZOS)


# ---- the black glyphs ------------------------------------------------------------------------------------------------

def black_round(w, h, box, radius, label, px):
    im, d = canvas(w, h)
    x0, y0, x1, y1 = box
    d.rounded_rectangle([S(x0), S(y0), S(x1 + 1) - 1, S(y1 + 1) - 1], radius=S(radius), fill=RING)
    d.rounded_rectangle([S(x0) + SS, S(y0) + SS, S(x1 + 1) - 1 - SS, S(y1 + 1) - 1 - SS], radius=S(radius - 1),
                        fill=BODY)
    if label == '-':
        cx, cy = (x0 + x1 + 1) / 2, (y0 + y1 + 1) / 2
        d.rectangle([S(cx - 4.5), S(cy - 1.2), S(cx + 4.5), S(cy + 1.2)], fill=TEXT)
    else:
        text_centered(d, (x0 + x1 + 1) / 2, (y0 + y1 + 1) / 2 + 0.3, label, px, TEXT)
    return finish(im, w, h)


def black_stick(w, h, box, label, px):
    """A stick: the circle with four small notches, as the 360's glyphs drew it, the Switch's stick letter inside."""
    im, d = canvas(w, h)
    x0, y0, x1, y1 = box
    cx, cy = (x0 + x1 + 1) / 2, (y0 + y1 + 1) / 2
    r = min(x1 - x0 + 1, y1 - y0 + 1) / 2
    d.ellipse([S(cx - r), S(cy - r), S(cx + r), S(cy + r)], fill=RING)
    d.ellipse([S(cx - r + 1), S(cy - r + 1), S(cx + r - 1), S(cy + r - 1)], fill=BODY)
    ri = r - 3.2
    d.ellipse([S(cx - ri), S(cy - ri), S(cx + ri), S(cy + ri)], outline=(90, 90, 90, 255), width=max(1, SS // 2))
    text_centered(d, cx, cy + 0.3, label, px, TEXT)
    return finish(im, w, h)


# ---- the trick icons (translucent stick discs, green dashed arrows) ---------------------------------------------------

def disc(d, cx, cy, r=14.5, label='R'):
    d.ellipse([S(cx - r), S(cy - r), S(cx + r), S(cy + r)], fill=DISC_EDGE)
    d.ellipse([S(cx - r + 1.3), S(cy - r + 1.3), S(cx + r - 1.3), S(cy + r - 1.3)], fill=DISC)
    for a in range(4):  # the notches
        ang = math.pi / 4 + a * math.pi / 2
        nx, ny = cx + math.cos(ang) * (r - 0.5), cy + math.sin(ang) * (r - 0.5)
        d.ellipse([S(nx - 1.6), S(ny - 1.6), S(nx + 1.6), S(ny + 1.6)], fill=(0, 0, 0, 0))
    text_centered(d, cx, cy + 0.4, label, 15, DISC_TEXT)


def dash(d, x0, y0, x1, y1, w=2.6):
    ang = math.atan2(y1 - y0, x1 - x0)
    nx, ny = -math.sin(ang) * w / 2, math.cos(ang) * w / 2
    d.polygon([(S(x0 + nx), S(y0 + ny)), (S(x1 + nx), S(y1 + ny)), (S(x1 - nx), S(y1 - ny)), (S(x0 - nx), S(y0 - ny))],
              fill=GREEN)


def head(d, tx, ty, ang, size=5.5):
    """An arrowhead whose tip is at (tx, ty), pointing at angle ang (radians)."""
    bx, by = tx - math.cos(ang) * size, ty - math.sin(ang) * size
    px, py = -math.sin(ang) * size * 0.75, math.cos(ang) * size * 0.75
    d.polygon([(S(tx), S(ty)), (S(bx + px), S(by + py)), (S(bx - px), S(by - py))], fill=GREEN)


def straight_arrow(d, x0, y0, x1, y1, dashes=3):
    """Dashes from (x0, y0) toward the head at (x1, y1)."""
    ang = math.atan2(y1 - y0, x1 - x0)
    length = math.hypot(x1 - x0, y1 - y0)
    step = (length - 5.5) / dashes
    for i in range(dashes):
        a = i * step
        b = a + step * 0.55
        dash(d, x0 + math.cos(ang) * a, y0 + math.sin(ang) * a, x0 + math.cos(ang) * b, y0 + math.sin(ang) * b)
    head(d, x1, y1, ang)


def arc_arrow(d, cx, cy, r, a0, a1, dashes=4):
    """Dashes along the circle from angle a0 to a1 (degrees, y down), the head at a1."""
    n = dashes
    span = a1 - a0
    for i in range(n):
        t0 = a0 + span * (i / n)
        t1 = a0 + span * (i / n + 0.55 / n)
        p0 = (cx + r * math.cos(math.radians(t0)), cy + r * math.sin(math.radians(t0)))
        p1 = (cx + r * math.cos(math.radians(t1)), cy + r * math.sin(math.radians(t1)))
        dash(d, *p0, *p1)
    t = math.radians(a1)
    tx, ty = cx + r * math.cos(t), cy + r * math.sin(t)
    tangent = t + (math.pi / 2 if span > 0 else -math.pi / 2)
    head(d, tx, ty, tangent)


def trick(fn):
    im, d = canvas(128, 64)
    fn(d)
    return finish(im, 128, 64)


def grey_bumper():
    im, d = canvas(128, 64)
    x0, y0, x1, y1 = 43, 16, 74, 37
    d.rounded_rectangle([S(x0), S(y0), S(x1 + 1), S(y1 + 1)], radius=S(8), fill=DISC_EDGE)
    d.rounded_rectangle([S(x0) + 5, S(y0) + 5, S(x1 + 1) - 5, S(y1 + 1) - 5], radius=S(7), fill=(120, 120, 120, 70))
    text_centered(d, (x0 + x1 + 1) / 2, (y0 + y1 + 1) / 2 + 0.3, 'R', 15, DISC_TEXT)
    return finish(im, 128, 64)


# The replacements: the game texture's hash -> the image. Placement from the dumps (see the module's text).
def glyphs():
    g = {}
    # Back (a circle with a left arrow on the 360's pad) -> the Switch's minus button
    g['f0376435ba8682df'] = black_round(32, 32, (3, 3, 24, 19), 8, '-', 11)
    # LT / RT (two sizes each) -> ZL / ZR
    g['a7e028bcbe995742'] = black_round(32, 32, (3, 2, 26, 25), 6, 'ZR', 11)
    g['e0e8f712575f0913'] = black_round(32, 32, (3, 2, 23, 21), 5, 'ZR', 9.5)
    g['b3d92a744139e054'] = black_round(32, 32, (3, 2, 26, 25), 6, 'ZL', 11)
    g['da898c92e1f9df53'] = black_round(32, 32, (2, 2, 23, 21), 5, 'ZL', 9.5)
    # LS / RS -> the L / R sticks
    g['afb24ee6dbe14d24'] = black_stick(32, 32, (2, 2, 22, 21), 'L', 11)
    g['8d924551ef889211'] = black_stick(32, 32, (2, 2, 22, 21), 'R', 11)
    g['307403f29ed4894f'] = black_round(64, 32, (3, 2, 37, 25), 11, 'L', 14)  # the left stick pressed
    # LB / RB -> L / R
    g['4f9b2aae61500021'] = black_round(64, 32, (2, 2, 29, 19), 6, 'L', 13)
    g['dea8e29993e96098'] = black_round(64, 32, (3, 2, 30, 19), 6, 'R', 13)
    # The trick list's icons: the right stick's gestures (the disc at the measured centres, the arrows at the measured
    # dash positions) and RB.
    g['10a3893af0596a3d'] = grey_bumper()

    def lr(d):  # flick left / flick right
        disc(d, 31, 24.6); straight_arrow(d, 17.5, 24.7, 4.0, 24.7, 1)
        disc(d, 85.5, 24.6); straight_arrow(d, 98.0, 24.7, 111.5, 24.7, 1)
    g['02fa0c63a141e3a5'] = trick(lr)

    def rot(d):  # roll: anticlockwise (up the right side to the top), clockwise (down the right side to the bottom)
        disc(d, 23, 30.5); arc_arrow(d, 23, 30.5, 19.5, 95, -88)
        disc(d, 86, 30.5); arc_arrow(d, 86, 30.5, 19.5, -95, 88)
    g['355704e622d390b1'] = trick(rot)

    def ud(d):  # flick up / flick down
        disc(d, 22.5, 24.6); straight_arrow(d, 37.6, 40.0, 37.6, 6.0, 3)
        disc(d, 89.5, 24.6); straight_arrow(d, 104.6, 7.0, 104.6, 41.0, 3)
    g['3db348f5b8a6244b'] = trick(ud)

    def right(d):  # hold right
        disc(d, 58.5, 24.6); straight_arrow(d, 69.5, 24.7, 103.0, 24.7, 3)
    g['9b5a2adcc85730ce'] = trick(right)

    def left(d):  # hold left (the mirror of the above, as the game draws it)
        disc(d, 58.5, 24.6); straight_arrow(d, 47.5, 24.7, 14.0, 24.7, 3)
    g['75d571da12181bda'] = trick(left)

    def press(d):  # press the stick
        disc(d, 58, 27); head(d, 58, 11.0 + 5.5, math.pi / 2, 6)
    g['e203bfb4c6a04680'] = trick(press)

    def diag(d):  # flick diagonally (down-left, up-left)
        disc(d, 31, 24.6); straight_arrow(d, 17.5, 30.0, 6.0, 41.5, 2)
        disc(d, 85.5, 24.6); straight_arrow(d, 72.0, 19.0, 60.5, 7.5, 2)
    g['ae74cf310b912ee8'] = trick(diag)
    # The controller diagrams (the Controls page and the loading screens' controls cards; a smaller one), Xbox 360 pads
    # in the game: a Pro Controller in the same place.
    # 2026-12-05: the user's approved Pro Controller picture (tools/art/pro_controller_approved.jpg) in place of the
    # drawn one; pro_controller() below stays for reference.
    g['c5c5aa5b2918104c'] = card_diagram()  # the loading cards' callouts
    # The Select Sides screen (the user, 2026-12-05: the front picture there): each player's controller icon and the
    # empty places' silhouettes.
    g['475c92245ee8ea73'] = sides_controller()
    g['49d1a59ed6fe3db0'] = sides_highlight()  # the player's colour strip under it
    g['9d297de2f1e68c6e'] = front_silhouette()
    g['91c12ac7ab9c27f8'] = customise_diagram()  # Customise Controls (its own copy)
    # The In-Game Manual's controls pages show the loading cards' texture with more callouts; the Manual Lob Pass /
    # Manual Tackle marker (Y on the 360 pad's wider face) stops between Y and B here. Its own variant (street12_glyphs.cpp
    # shows it while the manual's footer is drawn) adds a leader from the marker to Y.
    g['c5c5aa5b2918104c.manual'] = manual_diagram()
    g['c5c5aa5b2918104c.advanced'] = advanced_diagram()
    return g


# ---- the controller picture -------------------------------------------------------------------------------------------

PHOTO = os.path.join(ROOT, 'tools', 'art', 'pro_controller_approved.jpg')
PHOTO_FRONT = os.path.join(ROOT, 'tools', 'art', 'pro_controller_front_approved.jpg')


def _background_mask(rgb, is_bg):
    """The background: the pixels is_bg picks that connect to the picture's corners (alike pixels inside the
    controller, its black stick wells or its light letters, are kept)."""
    seed = Image.fromarray(is_bg.astype(np.uint8) * 255, 'L').copy()  # a writable image (fromarray's may be read-only)
    for corner in ((0, 0), (seed.width - 1, 0), (0, seed.height - 1), (seed.width - 1, seed.height - 1)):
        if seed.getpixel(corner) == 255:
            ImageDraw.floodfill(seed, corner, 128)
    return np.asarray(seed) == 128


def load_angled():
    """The angled picture (2026-12-05, tools/art/pro_controller_approved.jpg): the controller on black. Its colours
    are already the controller's times its coverage, so they are used as they are with a coverage of 1 inside."""
    rgb = np.asarray(Image.open(PHOTO).convert('RGB')).astype(np.float32)
    bg = _background_mask(rgb, rgb.max(axis=2) <= 6)
    return rgb, np.where(bg, 0.0, 255.0).astype(np.float32)


def load_front():
    """The front picture (2026-12-05, tools/art/pro_controller_front_approved.jpg): the controller on a light
    checkerboard drawn into the picture. The light pixels connected to the border are the checkerboard; the
    controller's own edge is dark, so its mask is shrunk by 2 pixels (the blend of edge and checkerboard) and
    feathered by one."""
    from PIL import ImageFilter
    rgb = np.asarray(Image.open(PHOTO_FRONT).convert('RGB')).astype(np.float32)
    bg = _background_mask(rgb, rgb.min(axis=2) >= 170)
    mask = Image.fromarray(np.where(bg, 0, 255).astype(np.uint8), 'L').filter(ImageFilter.MinFilter(5))
    mask = mask.filter(ImageFilter.GaussianBlur(1.0))
    return rgb, np.asarray(mask).astype(np.float32)


def photo_controller(w, h, box, valign=0.5, source=load_angled, zoom=1.0, dx=0, fit=None):
    """One of the user's approved Pro Controller pictures (2026-12-05) in a texture of w x h: the controller keeps its
    look and proportions, scaled uniformly to fit box (where the game's own picture sits in its texture) times zoom,
    centred across it (moved dx pixels) and placed valign of the way down its free height (the loading cards: at the
    bottom, so the Pass callout's marker sits by B). Colours and coverage are resampled together (premultiplied,
    LANCZOS) and divided after, which keeps the edges free of a fringe."""
    rgb, alpha = source()
    ys, xs = np.nonzero(alpha > 0)
    l, t, r, b = xs.min(), ys.min(), xs.max() + 1, ys.max() + 1
    x0, y0, x1, y1 = box
    scale = min((x1 - x0) / (r - l), (y1 - y0) / (b - t)) * zoom
    size0 = ((r - l) * scale, (b - t) * scale)
    fx = x0 + ((x1 - x0) - size0[0]) / 2 + dx
    fy = y0 + ((y1 - y0) - size0[1]) * valign
    if fit:  # (s, tx, ty): that placement's texture coordinates p -> s * p + (tx, ty) (DIAGRAM_FIT)
        fs, tx, ty = fit
        scale, fx, fy = scale * fs, fs * fx + tx, fs * fy + ty
    size = (max(1, round((r - l) * scale)), max(1, round((b - t) * scale)))
    premul = np.dstack([rgb * (alpha[..., None] / 255.0), alpha])[t:b, l:r]
    chans = [np.asarray(Image.fromarray(np.ascontiguousarray(premul[..., c]), 'F').resize(size, Image.LANCZOS))
             for c in range(4)]
    a = np.clip(chans[3], 0, 255)
    cov = np.maximum(a / 255.0, 1e-6)
    out = np.zeros((h, w, 4), np.float32)
    ox, oy = round(fx), round(fy)
    # The texture's edges clip a picture zoomed past them.
    sx0, sy0 = max(0, -ox), max(0, -oy)
    sx1, sy1 = min(size[0], w - ox), min(size[1], h - oy)
    for c in range(3):
        out[oy + sy0:oy + sy1, ox + sx0:ox + sx1, c] = np.clip(chans[c] / cov, 0, 255)[sy0:sy1, sx0:sx1]
    out[oy + sy0:oy + sy1, ox + sx0:ox + sx1, 3] = a[sy0:sy1, sx0:sx1]
    out[..., :3][out[..., 3] < 1] = 0
    return Image.fromarray(np.round(out).astype(np.uint8), 'RGBA')


# street12-nx (2026-12-05, the user: the callouts must point at their controls, the 360 picture as the reference): the game's
# callouts (the loading cards' markers, Customise Controls' lines, the manual's) were drawn for the 360 pad's controls. The
# approved picture keeps its look and proportions, placed by one uniform scale and offset fitted (least squares) so each
# Switch control sits on its 360 counterpart: ZL/ZR on LT/RT, L/R on LB/RB, the sticks, the D-pad, the face buttons by
# position (Y on X, X on Y, A on B, B on A), - and + on Back and Start (weighted low: the Switch's sit higher), and the
# whole picture kept inside the texture. The 360 centres were measured on the dump of 91c12ac7 (out/polish), the Switch's
# on the earlier placement (valign 1.0), which fit maps.
DIAGRAM_FIT = (1.092, -11.0, -19.5)


def diagram():
    return photo_controller(512, 256, (11, 7, 382, 228), valign=1.0, fit=DIAGRAM_FIT)


def card_diagram():
    return diagram()


# Customise Controls (91c12ac7, drawn 1:1 at (624, 210) on the console's 720p capture of 2026-12-05) ends each action's
# line at one of four markers, one a face button; this texture is shown there alone, so its placement is DIAGRAM_FIT
# refined for those four (a uniform 1.015 about (198, 120), moved (4, -2.5); the picture kept inside the texture): every
# marker 17.5 px from its button's centre within 4.5 px (Through Pass to X was 8.9 px off with the shared placement).
CUSTOMISE_FIT = (1.092 * 1.015, 1.015 * -11.0 - 0.015 * 198 + 4.0, 1.015 * -19.5 - 0.015 * 120 - 2.5)


def customise_diagram():
    return photo_controller(512, 256, (11, 7, 382, 228), valign=1.0, fit=CUSTOMISE_FIT)


def leaders(im, lines):
    """Leaders in the callouts' own style (measured on the console's 720p capture of the manual's page 3, 2026-12-05:
    dashes 2 px thick, colour 226 178 15; drawn at the texture's own size with solid pixels, 4 on and 2 off, since a
    2-pixel dash this short is lost to smoothing and the DXT5 blocks). Each line: the marker's centre (its 9-pixel
    square), the control's centre and the radius to stop at (its rim)."""
    o = np.asarray(im).copy()
    for (mx, my), (cx, cy), rim in lines:
        length = math.hypot(cx - mx, cy - my)
        ux, uy = (cx - mx) / length, (cy - my) / length
        t, stop = 6.4, length - rim
        while t < stop:
            e = min(t + 4.0, stop)
            n = max(1, int((e - t) * 4))
            for k in range(n + 1):
                q = t + (e - t) * k / n
                x, y = mx + ux * q, my + uy * q
                for dx, dy in ((0, 0), (1, 0), (0, 1), (1, 1)):
                    o[int(round(y - 0.5)) + dy, int(round(x - 0.5)) + dx] = (226, 178, 15, 255)
            t = e + 2.0
    return Image.fromarray(np.round(o).astype(np.uint8), 'RGBA')


def manual_diagram():
    """The In-Game Manual's controls pages (3 and 4: the same markers; the texture drawn 1:1 at (446, 281) on the
    console's 720p capture of 2026-12-05): the fitted diagram with leaders from the three markers that stop short of
    their controls (the 360 picture's controls were closer to them): Move Player to the left stick's well, Tactics to the
    D-pad's left arm, Through Pass / Rush GK to X. The other markers touch their controls (ZL, ZR, L, R, Y, A, B)."""
    return leaders(diagram(), [
        ((25.5, 170.0), (85.1, 146.5), 35.0),   # Move Player -> the left stick's well
        ((93.5, 205.0), (121.0, 180.5), 9.0),   # Tactics -> the D-pad's left arm
        ((353.5, 124.0), (319.9, 131.2), 15.0),  # Through Pass / Rush GK -> X
    ])


def advanced_diagram():
    """The Advanced Offence and Advanced Defence loading cards: leaders for Tactics -> D-pad's left arm
    and Through Pass / Rush GK -> X (without Move Player, which is not on Advanced cards)."""
    return leaders(diagram(), [
        ((93.5, 205.0), (121.0, 180.5), 9.0),    # Tactics -> the D-pad's left arm
        ((353.5, 124.0), (319.9, 131.2), 15.0),  # Through Pass / Rush GK -> X
    ])

# The Select Sides screen (data/ui/game/components/fifasideselector.big): each player's icon is two quads that move and
# scale together, the controller (shape 34, texture 475c92245ee8ea73) and the player's colour strip under it (shape 31,
# texture 49d1a59ed6fe3db0, tinted per player at the draw, so only its alpha shows). The game's strip is a dome cut to the
# Xbox 360 pad's belly: under the Pro Controller, whose belly is flat with steep grips, it left a gap at any size of the
# controller. So the strip is cut here from the Pro Controller's own outline. The strip's texel (u, v) lies at the
# controller texture's (SIDES_X + SIDES_S * u, SIDES_Y + SIDES_S * v), measured on 1280x720 pictures of the screen.
SIDES_BOX = (5, 14, 124, 96)  # the controller at its size of 2026-12-05, its belly on the strip quad's top row
SIDES_ZOOM = 0.88
SIDES_X, SIDES_Y, SIDES_S = 22.1, 63.5, 0.985
SIDES_FLOOR = 82.0  # the strip's lower edge (controller texture rows); the quad ends at 83.2


def sides_controller():
    return photo_controller(256, 128, SIDES_BOX, valign=0.0, source=load_front, zoom=SIDES_ZOOM)


def sides_highlight():
    """The colour strip (128x32): the space between the Pro Controller's grips, from its belly down to SIDES_FLOOR, taken
    two texels under the controller's edge so neither background nor the soft edge itself shows between them."""
    from PIL import ImageFilter
    k = 8  # supersampling of the outline
    a = photo_controller(256 * k, 128 * k, tuple(v * k for v in SIDES_BOX), valign=0.0, source=load_front,
                         zoom=SIDES_ZOOM).getchannel('A')
    body = np.asarray(a) >= 128
    above = np.maximum.accumulate(body, axis=0)
    left = np.maximum.accumulate(body, axis=1)
    right = np.maximum.accumulate(body[:, ::-1], axis=1)[:, ::-1]
    space = above & left & right & ~body
    space[:int(56 * k)] = False  # the picture's own holes higher up, if any
    space = np.asarray(Image.fromarray(space.astype(np.uint8) * 255, 'L').filter(ImageFilter.MaxFilter(4 * k + 1))).copy()
    space[int(SIDES_FLOOR * k):] = 0
    m = (SIDES_S, 0, SIDES_X * k, 0, SIDES_S, SIDES_Y * k)  # k texels of the strip per texel -> the outline
    strip = Image.fromarray(space, 'L').transform((128 * k, 32 * k), Image.AFFINE, m, Image.BILINEAR)
    alpha = np.asarray(strip).astype(np.float32).reshape(32, k, 128, k).mean(axis=(1, 3))
    out = np.full((32, 128, 4), 235, np.uint8)  # the game's strip is near white
    out[..., 3] = np.round(alpha)
    return Image.fromarray(out, 'RGBA')


def front_silhouette():
    """The Select Sides screen's empty places (128x64, measured on the dump of 2026-12-05): a light grey silhouette of
    the pad (colour 165-187, alpha about 130, its edge to 170) in x 0-92, and a soft light bar beside it (x 92-128,
    rows 38-57, colour 247, alpha rising to 63). Here the silhouette is the front picture's outline, at the
    size and height the players' icons have (sides_controller), with a faint grain as the game's has."""
    w, h = 128, 64
    sil = np.asarray(photo_controller(w, h, (0, 7, 92, 71), valign=0.0, source=load_front, zoom=SIDES_ZOOM).getchannel('A'))
    rng = np.random.default_rng(12)
    out = np.zeros((h, w, 4), np.float32)
    grain = rng.normal(0, 6, (h, w))
    for c, base in enumerate((176, 179, 176)):
        out[..., c] = np.clip(base + grain, 0, 255)
    edge = np.asarray(Image.fromarray(sil).filter(__import__('PIL.ImageFilter', fromlist=['x']).FIND_EDGES))
    out[..., 3] = np.clip(sil / 255.0 * 130 + edge / 255.0 * 40, 0, 172)
    bar = [2, 8, 15, 22, 32, 40, 49, 54, 57, 61, 62, 63, 62, 60, 58, 54, 46, 32, 17, 4]  # rows 38-57
    for i, a in enumerate(bar):
        out[38 + i, 92:, :3] = 247
        out[38 + i, 92:, 3] = a
    out[..., :3][out[..., 3] < 1] = 0
    return Image.fromarray(np.round(out).astype(np.uint8), 'RGBA')


# ---- the controller diagram -------------------------------------------------------------------------------------------

def pro_controller(w, h, box):
    """A Switch Pro Controller seen from the front and a little above, drawn here from shapes: the body and grips, ZL/ZR
    and L/R on top, the left stick, the d-pad, the right stick, X/Y/A/B in Nintendo's places, - + Home and Capture.
    box: where the game's own diagram sits in its texture (its opaque extent, measured on the dump). Each part sits
    where the game's pad has its counterpart (measured on the 512x256 dump, as fractions of the box), so the loading
    screens' callouts (drawn by the game at fixed places) still point at the right part: the face buttons by position,
    as the match maps them."""
    from PIL import ImageFilter
    x0, y0, x1, y1 = box
    W, H = x1 - x0, y1 - y0

    def X(f):
        return S(x0 + f * W)

    def Y(f):
        return S(y0 + f * H)

    def R(f):
        return S(f * W)

    LSTICK, DPAD, RSTICK, FACE = (0.151, 0.70), (0.334, 0.85), (0.65, 0.85), (0.846, 0.60)
    MINUS, PLUS, CAPTURE, HOME = (0.375, 0.53), (0.628, 0.53), (0.45, 0.67), (0.555, 0.67)

    mask = Image.new('L', (w * SS, h * SS), 0)
    m = ImageDraw.Draw(mask)
    m.rounded_rectangle([X(0.02), Y(0.30), X(0.98), Y(0.86)], radius=int(Y(0.22) - Y(0)), fill=255)
    for cx in (0.16, 0.84):
        m.ellipse([X(cx - 0.15), Y(0.55), X(cx + 0.15), Y(1.0)], fill=255)
    m.ellipse([X(0.22), Y(0.62), X(0.78), Y(1.0)], fill=255)

    im = Image.new('RGBA', mask.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    # the shoulders behind the body: ZL / ZR then L / R
    for side in (0, 1):
        c = 0.18 if side == 0 else 0.82
        d.rounded_rectangle([X(c - 0.09), Y(0.0), X(c + 0.09), Y(0.20)], radius=R(0.035), fill=(30, 30, 33, 255),
                            outline=(95, 95, 100, 255), width=SS)
        text_centered(d, X(c) / SS, Y(0.08) / SS + 0.5, 'ZL' if side == 0 else 'ZR', H * 0.075, (175, 175, 180, 255))
        d.rounded_rectangle([X(c - 0.14), Y(0.16), X(c + 0.14), Y(0.36)], radius=R(0.04), fill=(40, 40, 44, 255),
                            outline=(110, 110, 116, 255), width=SS)
        text_centered(d, X(c) / SS, Y(0.235) / SS + 0.3, 'L' if side == 0 else 'R', H * 0.07, (175, 175, 180, 255))
    # the body: a rim, then shaded from a lighter top to a darker bottom
    rim = mask.filter(ImageFilter.MaxFilter(2 * SS + 1))
    im.paste((120, 122, 128, 255), (0, 0), rim)
    grad = Image.new('RGBA', mask.size)
    gd = ImageDraw.Draw(grad)
    for yy in range(mask.size[1]):
        t = min(1.0, max(0.0, (yy - Y(0.28)) / max(1, Y(1.0) - Y(0.28))))
        c = int(58 - 36 * t)
        gd.line([(0, yy), (mask.size[0], yy)], fill=(c, c, c + 4, 255))
    im.paste(grad, (0, 0), mask)
    d = ImageDraw.Draw(im)
    d.arc([X(0.10), Y(0.33), X(0.90), Y(0.75)], 200, 340, fill=(105, 105, 112, 255), width=SS)  # a highlight

    def stick(at, r):
        cx, cy = X(at[0]), Y(at[1])
        d.ellipse([cx - R(r), cy - R(r), cx + R(r), cy + R(r)], fill=(14, 14, 16, 255))
        r2 = r * 0.78
        d.ellipse([cx - R(r2), cy - R(r2), cx + R(r2), cy + R(r2)], fill=(62, 63, 68, 255),
                  outline=(120, 121, 128, 255), width=SS)
        r3 = r * 0.5
        d.ellipse([cx - R(r3), cy - R(r3), cx + R(r3), cy + R(r3)], outline=(40, 40, 44, 255), width=SS)

    stick(LSTICK, 0.072)
    stick(RSTICK, 0.066)
    # the d-pad
    cx, cy, a, t = X(DPAD[0]), Y(DPAD[1]), R(0.048), R(0.017)
    d.ellipse([cx - a * 1.45, cy - a * 1.45, cx + a * 1.45, cy + a * 1.45], fill=(18, 18, 20, 255))
    d.rectangle([cx - a, cy - t, cx + a, cy + t], fill=(60, 61, 66, 255))
    d.rectangle([cx - t, cy - a, cx + t, cy + a], fill=(60, 61, 66, 255))
    # X / Y / A / B: X on top, Y left, A right, B bottom
    sp, br = 0.068, 0.035
    for lab, dx, dy in (('X', 0, -1), ('Y', -1, 0), ('A', 1, 0), ('B', 0, 1)):
        px, py = X(FACE[0]) + dx * R(sp), Y(FACE[1]) + dy * R(sp)
        d.ellipse([px - R(br) - SS, py - R(br) - SS, px + R(br) + SS, py + R(br) + SS], fill=(12, 12, 14, 255))
        d.ellipse([px - R(br), py - R(br), px + R(br), py + R(br)], fill=(58, 59, 64, 255),
                  outline=(125, 126, 132, 255), width=SS)
        f = font(H * 0.085)
        l_, t_, r_, b_ = d.textbbox((0, 0), lab, font=f)
        d.text((px - (l_ + r_) / 2, py - (t_ + b_) / 2), lab, font=f, fill=(235, 235, 238, 255))
    # - and +, Capture and Home
    def bar(at, wf, hf):
        d.rectangle([X(at[0]) - R(wf), Y(at[1]) - R(hf), X(at[0]) + R(wf), Y(at[1]) + R(hf)], fill=(190, 190, 196, 255))
    bar(MINUS, 0.018, 0.005)
    bar(PLUS, 0.018, 0.005)
    bar(PLUS, 0.005, 0.018)
    q = R(0.018)
    cx, cy = X(CAPTURE[0]), Y(CAPTURE[1])
    d.rounded_rectangle([cx - q, cy - q, cx + q, cy + q], radius=q // 3, fill=(40, 40, 44, 255),
                        outline=(120, 120, 126, 255), width=SS)
    d.ellipse([cx - q / 2, cy - q / 2, cx + q / 2, cy + q / 2], fill=(20, 20, 22, 255))
    q = R(0.024)
    hx, hy = X(HOME[0]), Y(HOME[1])
    d.ellipse([hx - q, hy - q, hx + q, hy + q], fill=(40, 40, 44, 255), outline=(150, 150, 156, 255), width=SS)
    u = q * 0.45  # the house
    d.polygon([(hx - u, hy), (hx, hy - u), (hx + u, hy)], fill=(200, 200, 205, 255))
    d.rectangle([hx - u * 0.65, hy, hx + u * 0.65, hy + u * 0.8], fill=(200, 200, 205, 255))
    return finish(im, w, h)


# ---- DXT5 -------------------------------------------------------------------------------------------------------------

def rgb565(c):
    r, g, b = (int(round(x)) for x in c)
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


def unpack565(v):
    r, g, b = (v >> 11) & 31, (v >> 5) & 63, v & 31
    return np.array([(r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2)], float)


def dxt5_block(px):
    """px: 16x4 uint8 RGBA, row-major."""
    a = px[:, 3].astype(int)
    a0, a1 = int(a.max()), int(a.min())
    if a0 == a1:
        alpha = struct.pack('<BB', a0, a1) + bytes(6)
    else:
        levels = [a0, a1] + [((7 - i) * a0 + i * a1) // 7 for i in range(1, 7)]
        idx = [min(range(8), key=lambda k: abs(levels[k] - v)) for v in a]
        bits = 0
        for i, k in enumerate(idx):
            bits |= k << (3 * i)
        alpha = struct.pack('<BB', a0, a1) + bits.to_bytes(6, 'little')
    rgb = px[:, :3].astype(float)
    w = px[:, 3] > 8  # the colours of the visible texels (premultiplication is not used)
    pts = rgb[w] if w.any() else rgb
    mean = pts.mean(0)
    cov = np.cov((pts - mean).T) if len(pts) > 1 else np.eye(3)
    axis = np.linalg.eigh(cov)[1][:, -1] if np.ndim(cov) == 2 else np.array([1.0, 1.0, 1.0])
    proj = (pts - mean) @ axis
    # Two endpoint candidates: the principal axis's extent, and the block's own extreme texels along it (2026-12-05:
    # a block of three colours, a yellow dash over a dark button and the grey body, took off-palette colours from the
    # first); the one with the lower error over the visible texels is kept.
    cands = [(np.clip(mean + axis * proj.max(), 0, 255), np.clip(mean + axis * proj.min(), 0, 255)),
             (pts[int(proj.argmax())], pts[int(proj.argmin())])]
    best = None
    for c0, c1 in cands:
        v0, v1 = rgb565(c0), rgb565(c1)
        if v0 < v1:
            v0, v1 = v1, v0
        if v0 == v1:
            e = unpack565(v0)
            err = float(((pts - e) ** 2).sum())
            enc = struct.pack('<HH', v0, v1) + bytes(4)
        else:
            e0, e1 = unpack565(v0), unpack565(v1)
            pal = np.array([e0, e1, (2 * e0 + e1) / 3, (e0 + 2 * e1) / 3])
            d = ((rgb[:, None, :] - pal[None, :, :]) ** 2).sum(-1)
            ks = d.argmin(1)
            err = float(d[np.arange(16), ks][w].sum()) if w.any() else float(d[np.arange(16), ks].sum())
            bits = 0
            for i, k in enumerate(ks):
                bits |= int(k) << (2 * i)
            enc = struct.pack('<HHI', v0, v1, bits)
        if best is None or err < best[0]:
            best = (err, enc)
    return alpha + best[1]


def write_dds(path, im):
    w, h = im.size
    a = np.array(im.convert('RGBA'), np.uint8)
    blocks = bytearray()
    for by in range(0, h, 4):
        for bx in range(0, w, 4):
            blocks += dxt5_block(a[by:by + 4, bx:bx + 4].reshape(16, 4))
    header = struct.pack('<7I', 124, 0x1 | 0x2 | 0x4 | 0x1000 | 0x80000, h, w, len(blocks), 0, 1) + bytes(44)
    pf = struct.pack('<2I4s5I', 32, 0x4, b'DXT5', 0, 0, 0, 0, 0)
    caps = struct.pack('<5I', 0x1000, 0, 0, 0, 0)
    with open(path, 'wb') as f:
        f.write(b'DDS ' + header + pf + caps + bytes(blocks))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--out', default=os.path.join(ROOT, 'dist', 'switch', 'street12-nx', 'textures', 'replace'))
    ap.add_argument('--preview')
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    g = glyphs()
    for h, im in g.items():
        write_dds(os.path.join(a.out, h + '.dds'), im)
    print(f'street12_make_glyphs: {len(g)} DDS files -> {a.out}')
    if a.preview:
        tiles = []
        for h, im in g.items():
            k = 4 if im.size[0] <= 64 else 2
            big = im.resize((im.size[0] * k, im.size[1] * k), Image.NEAREST)
            t = Image.new('RGBA', (264, big.size[1] + 20), (110, 110, 110, 255))
            t.alpha_composite(big, (4, 4))
            ImageDraw.Draw(t).text((4, big.size[1] + 6), h[:8], fill=(255, 255, 0, 255))
            tiles.append(t)
        cols = 4
        rows = [tiles[i:i + cols] for i in range(0, len(tiles), cols)]
        sheet = Image.new('RGBA', (264 * cols, sum(max(t.size[1] for t in r) for r in rows)), (0, 0, 0, 255))
        y = 0
        for r in rows:
            for i, t in enumerate(r):
                sheet.paste(t, (i * 264, y))
            y += max(t.size[1] for t in r)
        sheet.save(a.preview)


if __name__ == '__main__':
    main()
