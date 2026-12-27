#!/usr/bin/env python3
# Draws the controllers' buttons for the prompts, in the look of the game's own ones (black, a grey rim, coloured letters), and writes them as
# PNGs into src/buttons_png.h: make_buttons.py <buttons_png.h> [preview.png]. Nothing of the game is in them.
import sys, io, math
from PIL import Image, ImageDraw, ImageFont, ImageFilter
N = 256; S = 4; M = N * S
BLACK = (35, 31, 32, 255); RIM = (118, 116, 120, 255); WHITE = (244, 244, 244, 255)
FONT = '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
def layer(): im = Image.new('RGBA', (M, M), (0, 0, 0, 0)); return im, ImageDraw.Draw(im)
def P(*p): return [(x * M, y * M) for x, y in p]
def text(d, cx, cy, s, size, fill, narrow=1.0):
    f = ImageFont.truetype(FONT, int(size * M)); l, t, r, b = d.textbbox((0, 0), s, font=f); d.text((cx * M - (l + r) / 2, cy * M - (t + b) / 2), s, font=f, fill=fill)
def body(mask, rim=0.018):      # a black body with a rim that is lighter at the top left, and a soft shadow around
    out = Image.new('RGBA', (M, M), (0, 0, 0, 0)); sh = mask.filter(ImageFilter.GaussianBlur(M * 0.02)); out.paste((150, 150, 160, 120), (0, 0), sh)
    out.paste(RIM, (0, 0), mask); inner = mask.filter(ImageFilter.MinFilter(3)); k = int(rim * M)
    inner = mask.resize((M // 4, M // 4), Image.LANCZOS); r = max(1, k // 4) * 2 + 1; inner = inner.filter(ImageFilter.MinFilter(r)).resize((M, M), Image.BICUBIC).point(lambda v: 255 if v > 127 else 0)
    out.paste(BLACK, (0, 0), inner); return out
def mask(draw): m = Image.new('L', (M, M), 0); draw(ImageDraw.Draw(m)); return m
def disc(): return body(mask(lambda d: d.ellipse(P((.06, .06), (.94, .94)), fill=255)))
def face(kind, col):
    im = disc(); d = ImageDraw.Draw(im); w = int(.055 * M); c = .5
    if kind == 'cross': a = .185; d.line(P((c - a, c - a), (c + a, c + a)), fill=col, width=w); d.line(P((c - a, c + a), (c + a, c - a)), fill=col, width=w)
    elif kind == 'circle': r = .225; d.ellipse(P((c - r, c - r), (c + r, c + r)), outline=col, width=w)
    elif kind == 'square': a = .19; d.rectangle(P((c - a, c - a), (c + a, c + a)), outline=col, width=w)
    elif kind == 'triangle':
        q = [(c, c - .25), (c + .235, c + .155), (c - .235, c + .155)]; d.line(P(*q, q[0], q[1]), fill=col, width=w, joint='curve')
        for x, y in q: d.ellipse(P((x - .0275, y - .0275), (x + .0275, y + .0275)), fill=col)
    elif kind == 'menu':
        for y in (.33, .5, .67): d.rectangle(P((.24, y - .034), (.76, y + .034)), fill=col)
    elif kind == 'view':
        for a, b in (((.22, .24), (.58, .52)), ((.44, .42), (.80, .70))): d.rectangle(P(a, b), fill=BLACK); d.rectangle(P(a, b), outline=col, width=int(.05 * M))
    elif kind == 'plus': d.rectangle(P((.24, .46), (.76, .54)), fill=col); d.rectangle(P((.46, .24), (.54, .76)), fill=col)
    elif kind == 'minus': d.rectangle(P((.24, .455), (.76, .545)), fill=col)
    else: text(d, c, c, kind, .50, col)
    return im
def bumper(s, left, size=.33):
    def f(d):
        q = [(.04, .80), (.09, .42), (.20, .28), (.62, .22), (.80, .24), (.93, .42), (.96, .74), (.92, .82)]; q = q if left else [(1 - x, y) for x, y in q]; d.polygon(P(*q), fill=255)
    m = mask(f).filter(ImageFilter.GaussianBlur(M * .018)).point(lambda v: 255 if v > 127 else 0); im = body(m); text(ImageDraw.Draw(im), .5, .54, s, size, WHITE); return im
def trigger(s, left, size=.40):
    def f(d):
        q = [(.06, .94), (.16, .62), (.14, .30), (.10, .06), (.86, .05), (.93, .12), (.92, .52), (.84, .76), (.66, .90), (.40, .95)]; q = q if left else [(1 - x, y) for x, y in q]; d.polygon(P(*q), fill=255)
    m = mask(f).filter(ImageFilter.GaussianBlur(M * .022)).point(lambda v: 255 if v > 127 else 0); im = body(m); text(ImageDraw.Draw(im), .52 if left else .48, .48, s, size, WHITE); return im
def stick(s, size=.27):      # the head of a stick, seen from the side, and an arrow: press
    def f(d): d.rounded_rectangle(P((.03, .335), (.97, .56)), radius=.03 * M, fill=255); d.rounded_rectangle(P((.23, .40), (.77, .85)), radius=.03 * M, fill=255)
    im = body(mask(f)); d = ImageDraw.Draw(im); t = mask(lambda q: q.polygon(P((.36, .06), (.64, .06), (.5, .24)), fill=255)); im.alpha_composite(body(t, .012)); text(ImageDraw.Draw(im), .5, .63, s, size, WHITE); return im
def dpad(on=None):
    def f(d): d.rounded_rectangle(P((.345, .05), (.655, .95)), radius=.03 * M, fill=255); d.rounded_rectangle(P((.05, .345), (.95, .655)), radius=.03 * M, fill=255)
    im = body(mask(f)); d = ImageDraw.Draw(im)
    if on is not None:
        q = [[(.5, .12), (.40, .29), (.60, .29)], [(.5, .88), (.40, .71), (.60, .71)], [(.12, .5), (.29, .40), (.29, .60)], [(.88, .5), (.71, .40), (.71, .60)]][on]; d.polygon(P(*q), fill=WHITE)
    return im
def pad(): im = body(mask(lambda d: d.rounded_rectangle(P((.03, .26), (.97, .74)), radius=.06 * M, fill=255))); d = ImageDraw.Draw(im); d.line(P((.10, .335), (.90, .335)), fill=(96, 96, 100, 255), width=int(.012 * M)); return im
def pill(): im = body(mask(lambda d: d.rounded_rectangle(P((.36, .26), (.64, .92)), radius=.14 * M, fill=255))); text(ImageDraw.Draw(im), .5, .13, 'OPTIONS', .125, WHITE); return im
D = [dpad(0), dpad(1), dpad(2), dpad(3), dpad()]; CR, CI, SQ, TR = (122, 162, 214, 255), (232, 92, 112, 255), (216, 140, 190, 255), (70, 196, 172, 255)
ps = lambda c: [face('cross', c[0]), face('circle', c[1]), face('square', c[2]), face('triangle', c[3]), bumper('L1', 1), bumper('R1', 0), trigger('L2', 1), trigger('R2', 0), stick('L3', .23), stick('R3', .23), pad(), pill()] + D
SETS = [[face('A', (93, 178, 73, 255)), face('B', (221, 30, 48, 255)), face('X', (0, 152, 216, 255)), face('Y', (252, 217, 3, 255)), bumper('LB', 1), bumper('RB', 0), trigger('LT', 1), trigger('RT', 0), stick('L'), stick('R'), face('view', WHITE), face('menu', WHITE)] + D,
    ps((CR, CI, SQ, TR)), ps((WHITE,) * 4),
    [face('B', WHITE), face('A', WHITE), face('Y', WHITE), face('X', WHITE), bumper('L', 1), bumper('R', 0), trigger('ZL', 1), trigger('ZR', 0), stick('L'), stick('R'), face('minus', WHITE), face('plus', WHITE)] + D]
out = open(sys.argv[1], 'w'); out.write('// Written by tools/make_buttons.py: the buttons of Xbox, PlayStation 4, PlayStation 5 and Switch controllers, PNG\nstatic const uint8_t kButtonPng[] = {'); at = [0]; blob = b''; same = {}; ref = []
for s in SETS:
    for im in s:
        k = id(im)
        if k not in same: b = io.BytesIO(); im.resize((N, N), Image.LANCZOS).quantize(255, method=Image.Quantize.FASTOCTREE).save(b, 'PNG'); same[k] = (len(blob), len(b.getvalue())); blob += b.getvalue()
        ref.append(same[k])
out.write(','.join(map(str, blob)) + '};\nstatic const uint32_t kButtonAt[4][17][2] = {' + ', '.join('{' + ', '.join('{%d, %d}' % r for r in ref[k * 17:k * 17 + 17]) + '}' for k in range(4)) + '};\n'); print(len(blob), 'bytes')
if len(sys.argv) > 2:
    v = Image.new('RGB', (17 * 100, 4 * 100), (70, 72, 88))
    for j, s in enumerate(SETS):
        for i, im in enumerate(s): t = im.resize((96, 96), Image.LANCZOS); v.paste(t, (i * 100 + 2, j * 100 + 2), t)
    v.save(sys.argv[2])
