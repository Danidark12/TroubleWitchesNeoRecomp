"""Portuguese text images of Original Mode (the ARCHADE pack): shop, weapons, tutorial, endings.

Original Mode uses the same lines as Arrange 360 Mode for the shop and weapons, at 512x86
instead of 760x128, so those are the Arrange images scaled down. The tutorial and the
endings are drawn from pt/ORIGINAL.tsv in the same style.
Usage: original.py <mod Data folder>"""
import os, sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__))
import render as R
from render import load_bmp32, save_bmp32

PT = '/home/claude/tl/pt/ORIGINAL.tsv'
SCALE = 760 / 512   # Arrange text images are this much bigger


def rows(path):
    out = {}
    for line in open(path, encoding='utf-8'):
        line = line.rstrip('\n')
        if line.strip():
            k, v = line.split('\t', 1)
            out[k] = v.replace('\\n', '\n')
    return out


def shrink(rgba, w, h):
    # premultiplied resize so the outline colour doesn't bleed into the transparent area
    a = rgba.astype(np.float32)
    pm = np.concatenate([a[..., :3] * a[..., 3:] / 255, a[..., 3:]], 2)
    im = Image.fromarray(np.clip(pm, 0, 255).astype(np.uint8), 'RGBA').resize((w, h), Image.LANCZOS)
    pm = np.asarray(im).astype(np.float32)
    rgb = pm[..., :3] * 255 / np.maximum(pm[..., 3:], 1)
    return np.clip(np.concatenate([rgb, pm[..., 3:]], 2) + 0.5, 0, 255).astype(np.uint8)


def main(data):
    arch = os.path.join(data, 'TEXTURE', 'ARCHADE')
    xbox = os.path.join(data, 'TEXTURE', 'XBOX', 'EVENT_TEXT')
    # 1. Shop and weapons: the Arrange images, scaled
    os.makedirs(os.path.join(arch, 'EVENT_TEXT'), exist_ok=True)
    n = 0
    for f in sorted(os.listdir(xbox)):
        if f.startswith(('MESHOP_', 'MEWPON_')):
            save_bmp32(os.path.join(arch, 'EVENT_TEXT', f), shrink(load_bmp32(os.path.join(xbox, f)), 512, 86))
            n += 1
    # 2. Tutorial (512x86, like the shop) and endings (496x96, up to 4 lines)
    R.STYLES['end'] = dict(glow=(66, 82, 0), top=8, pitch=24 * SCALE, pitch4=24 * SCALE, left=6)
    os.makedirs(os.path.join(arch, 'EVENT_TUTORIAL'), exist_ok=True)
    for k, v in rows(PT).items():
        if k.startswith('METUTO_'):
            img, _, _ = R.render(v, 760, 128, 'shop')
            save_bmp32(os.path.join(arch, 'EVENT_TUTORIAL', k + '.BMP'), shrink(img, 512, 86))
        else:
            if '|' in v:   # speaker name, then the lines indented by a space, as in the originals
                name, body = v.split('|', 1)
                v = name + '\n' + '\n'.join(' ' + l for l in body.split('\n'))
            W, H = round(496 * SCALE), round(96 * SCALE)
            img, nl, px = R.render(v, W, H + 8, 'end')
            if nl > 4: print('too many lines:', k)
            save_bmp32(os.path.join(arch, k + '_E.BMP'), shrink(img[:H], 496, 96))
        n += 1
    print(n, 'images')


if __name__ == '__main__':
    main(sys.argv[1])
