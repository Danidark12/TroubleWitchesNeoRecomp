"""Draws Trouble Witches Neo! text images (BMP) in the style of the originals.

White rounded text with a soft dark outline on an opaque black background, the same size as the
original image (or an integer multiple of it, for sharper text at high resolutions).
"""
import struct
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter

FONT = '/home/claude/fonts/MPLUSRounded1c-Medium.ttf'
_fonts = {}


def font(px):
    if px not in _fonts:
        _fonts[px] = ImageFont.truetype(FONT, px)
    return _fonts[px]


STYLES = {
    # glow colour, top of first line, line pitch (2-3 lines / 4 lines)
    'story': dict(glow=(20, 20, 20), top=10, pitch=42, pitch4=39, left=9),
    'shop': dict(glow=(66, 82, 0), top=10, pitch=42, pitch4=39, left=9),
    'system': dict(glow=None, top=4, pitch=43, pitch4=38, left=9),
}

BASE_SIZE = 30      # font pixels at 1x
TRACKING = 0.3      # extra pixels between letters at 1x
STRETCH = 1.085     # the game's font is a little wider than M PLUS Rounded


def text_width(s, f, track):
    if not s:
        return 0
    w = 0.0
    for ch in s:
        w += f.getlength(ch) + track
    return (w - track) * STRETCH


def wrap(text, f, track, maxw):
    lines = []
    for para in text.split('\n'):
        words = para.split(' ')
        cur = ''
        for wd in words:
            cand = wd if not cur else cur + ' ' + wd
            if text_width(cand, f, track) <= maxw or not cur:
                cur = cand
            else:
                lines.append(cur)
                cur = wd
        lines.append(cur)
    return lines


def layout(text, w, h, style, scale=1, max_lines=None, right_limit=None):
    st = STYLES[style]
    maxw = (right_limit or w) - st['left'] - 10
    for px in range(BASE_SIZE, 19, -1):
        f = font(px * scale)
        track = TRACKING * scale * px / BASE_SIZE
        lines = wrap(text, f, track, maxw * scale)
        n = len(lines)
        pitch = (st['pitch4'] if n >= 4 else st['pitch']) * px / BASE_SIZE
        if n >= 4 and px == BASE_SIZE:
            pitch = st['pitch4']
        top = st['top'] * px / BASE_SIZE if px != BASE_SIZE else st['top']
        bottom = top + (n - 1) * pitch + px * 1.15
        fits_w = all(text_width(l, f, track) <= maxw * scale + 1 for l in lines)
        if bottom <= h and fits_w and (max_lines is None or n <= max_lines):
            return lines, px, pitch, top
    return lines, px, pitch, top


def render(text, w, h, style='story', scale=1, max_lines=None, right_limit=None, base=None):
    """Returns an RGBA numpy image (h*scale, w*scale). base: RGBA PIL image to draw onto (keeps icons)."""
    st = STYLES[style]
    lines, px, pitch, top = layout(text, w, h, style, scale, max_lines, right_limit)
    W, H = w * scale, h * scale
    f = font(px * scale)
    track = TRACKING * scale * px / BASE_SIZE
    Wn = int(round(W / STRETCH))
    mask = Image.new('L', (Wn, H), 0)
    d = ImageDraw.Draw(mask)
    asc = f.getmetrics()[0]
    cap_top = f.getbbox('H')[1]
    for i, line in enumerate(lines):
        y = (top + i * pitch) * scale - cap_top
        x = st['left'] * scale / STRETCH
        for ch in line:
            d.text((x, y), ch, font=f, fill=255)
            x += f.getlength(ch) + track
    mask = mask.resize((W, H), Image.LANCZOS)
    m = np.asarray(mask).astype(np.float32) / 255.0
    # Outline: a solid band about 2.5 px wide around the letters, like the originals.
    big = mask.filter(ImageFilter.MaxFilter(2 * int(round(2.0 * scale)) + 1))
    big = big.filter(ImageFilter.GaussianBlur(0.55 * scale))
    g = np.clip(np.asarray(big).astype(np.float32) / 255.0 * 1.6, 0, 1)
    g = np.maximum(g, m)
    if st['glow'] is None:  # system messages: plain white letters
        g = m
    W_, H_ = W, H
    rgba = np.zeros((H_, W_, 4), np.float32)
    if base is not None:
        rgba[...] = np.asarray(base.convert('RGBA').resize((W_, H_), Image.LANCZOS)).astype(np.float32)
    glow = np.array(st['glow'] or (255, 255, 255), np.float32)
    col = glow[None, None, :] * (1 - m[..., None]) + 255.0 * m[..., None]
    a_new = g[..., None]
    a_old = rgba[..., 3:4] / 255.0
    a_out = a_new + a_old * (1 - a_new)
    rgb = (col * a_new + rgba[..., :3] * a_old * (1 - a_new)) / np.maximum(a_out, 1e-6)
    out = np.concatenate([rgb, a_out * 255.0], axis=2)
    return np.clip(out + 0.5, 0, 255).astype(np.uint8), len(lines), px


def load_bmp32(path):
    """Reads a game BMP as RGBA (PIL ignores the alpha byte of 32-bit BI_RGB files)."""
    d = open(path, 'rb').read()
    off, = struct.unpack('<I', d[10:14])
    w, h = struct.unpack('<ii', d[18:26])
    bpp, = struct.unpack('<H', d[28:30])
    if bpp == 32:
        px = np.frombuffer(d[off:off + w * abs(h) * 4], np.uint8).reshape(abs(h), w, 4)
    else:
        stride = (w * 3 + 3) & ~3
        rows = np.frombuffer(d[off:off + stride * abs(h)], np.uint8).reshape(abs(h), stride)[:, :w * 3]
        px = np.concatenate([rows.reshape(abs(h), w, 3), np.full((abs(h), w, 1), 255, np.uint8)], 2)
    if h > 0:
        px = px[::-1]
    return np.stack([px[..., 2], px[..., 1], px[..., 0], px[..., 3]], 2)


def save_bmp32(path, rgba):
    """32-bit BI_RGB bottom-up BMP with the alpha in the fourth byte, like the game's own files."""
    h, w, _ = rgba.shape
    bgra = np.empty((h, w, 4), np.uint8)
    bgra[..., 0] = rgba[..., 2]
    bgra[..., 1] = rgba[..., 1]
    bgra[..., 2] = rgba[..., 0]
    bgra[..., 3] = rgba[..., 3]
    data = bgra[::-1].tobytes()
    hdr = struct.pack('<2sIHHI', b'BM', 54 + len(data), 0, 0, 54)
    info = struct.pack('<IiiHHIIiiII', 40, w, h, 1, 32, 0, len(data), 2835, 2835, 0, 0)
    with open(path, 'wb') as fp:
        fp.write(hdr + info + data)
