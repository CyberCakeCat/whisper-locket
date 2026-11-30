# PNG pictures -> LVGL 8 image arrays (16-bit colour, LV_COLOR_16_SWAP 0) for the pendant.
# Backgrounds become 256-colour indexed images (1 byte a pixel), everything else 16-bit colour + alpha.
from PIL import Image
import os

PNG = 'png'
OUTC = 'out/tol_art.c'
OUTH = 'out/tol_art.h'
os.makedirs(os.path.dirname(OUTC), exist_ok=True)
PAD = 6
GROUPS = [['swallow_a', 'swallow_b'], ['horse_a', 'horse_b']]

def rgb565(r, g, b):
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)

def hexbytes(bs):
    out = []
    for i in range(0, len(bs), 24):
        out.append(', '.join('0x%02x' % b for b in bs[i:i + 24]))
    return ',\n'.join(out)

names = sorted(f[:-4] for f in os.listdir(PNG) if f.endswith('.png'))
ims = {n: Image.open(f'{PNG}/{n}.png').convert('RGBA') for n in names}
boxes = {}
for n, im in ims.items():
    if n.startswith('bg_'):
        boxes[n] = (PAD, PAD, PAD + 412, PAD + 412)
    else:
        bb = im.getchannel('A').point(lambda a: 255 if a > 6 else 0).getbbox()
        boxes[n] = bb
for g in GROUPS:
    bbs = [boxes[n] for n in g]
    u = (min(b[0] for b in bbs), min(b[1] for b in bbs), max(b[2] for b in bbs), max(b[3] for b in bbs))
    for n in g: boxes[n] = u

c = ['// Pictures for the "Brass sky" screens, made from the design canvas (render_art.py + to_lvgl.py).',
     '#include "lvgl.h"', '#ifndef LV_ATTRIBUTE_MEM_ALIGN', '#define LV_ATTRIBUTE_MEM_ALIGN', '#endif',
     '#ifndef LV_ATTRIBUTE_LARGE_CONST', '#define LV_ATTRIBUTE_LARGE_CONST', '#endif', '']
h = ['#pragma once', '// Pictures for the "Brass sky" screens. X/Y: where the picture sits inside the box it was drawn in.',
     '#include "lvgl.h"', '#ifdef __cplusplus', 'extern "C" {', '#endif']
total = 0
for n in names:
    im = ims[n].crop(boxes[n])
    w, hh = im.size
    if n.startswith('bg_'):
        flat = Image.new('RGB', im.size, (0, 0, 0))
        flat.paste(im, mask=im.getchannel('A'))
        q = flat.quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG)
        pal = q.getpalette()[:768] + [0] * (768 - len(q.getpalette()[:768]))
        data = bytearray()
        for i in range(256):
            r, g, b = pal[3 * i:3 * i + 3]
            data += bytes([b, g, r, 255])
        data += bytes(q.tobytes())
        cf = 'LV_IMG_CF_INDEXED_8BIT'
    else:
        data = bytearray()
        for (r, g, b, a) in im.getdata():
            if a == 0: r = g = b = 0
            v = rgb565(r, g, b)
            data += bytes([v & 0xFF, v >> 8, a])
        cf = 'LV_IMG_CF_TRUE_COLOR_ALPHA'
    total += len(data)
    c.append(f'static const LV_ATTRIBUTE_MEM_ALIGN LV_ATTRIBUTE_LARGE_CONST uint8_t art_{n}_map[] = {{\n{hexbytes(data)}\n}};')
    c.append(f'const lv_img_dsc_t art_{n} = {{ .header = {{ .cf = {cf}, .always_zero = 0, .reserved = 0, .w = {w}, .h = {hh} }}, .data_size = {len(data)}, .data = art_{n}_map }};\n')
    x0, y0 = boxes[n][0] - PAD, boxes[n][1] - PAD
    h.append(f'extern const lv_img_dsc_t art_{n};   // {w} x {hh}')
    h.append(f'#define ART_{n.upper()}_X {x0}')
    h.append(f'#define ART_{n.upper()}_Y {y0}')
    print(f'{n:16s} {w:4d} x {hh:4d}  {cf[10:]:18s} {len(data)/1024:7.1f} KB  offset {x0},{y0}')
h += ['#ifdef __cplusplus', '}', '#endif']
open(OUTC, 'w').write('\n'.join(c) + '\n')
open(OUTH, 'w').write('\n'.join(h) + '\n')
print(f'total {total/1024:.0f} KB')
