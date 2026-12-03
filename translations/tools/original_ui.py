"""Portuguese description lines in Original Mode's interface images (ARCHADE pack):
the character/mode select descriptions, the difficulty prompt and the tutorial skip hint.
Each English line is erased and redrawn in its place, white (or red) with a black outline.
Usage: original_ui.py <mod Data folder>"""
import os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
sys.path.insert(0, os.path.dirname(__file__))
from render import save_bmp32

SRC = '/home/claude/portable/texture_dump/TEXTURE/ARCHADE'
FONT = '/home/claude/fonts/MPLUSRounded1c-Bold.ttf'

# file: [(erase box x0, y0, x1, y1), text, colour, align]
LINES = {
    'AC_SELECT_SOZAI2_E': [
        ((0, 147, 512, 167), 'Comece a jogar agora mesmo.', (255, 255, 255), 'center'),
        ((0, 171, 512, 191), 'Aprenda os controles básicos e a Barreira Mágica.', (255, 255, 255), 'center'),
        ((0, 195, 512, 215), 'Vamos ver o jogo em detalhes.', (255, 255, 255), 'center'),
        ((0, 219, 512, 239), 'Jogue na dificuldade normal.', (255, 255, 255), 'center'),
        ((0, 489, 512, 512), 'Modo superdifícil. Não é para iniciantes! Mais emocionante!', (255, 0, 42), 'center'),
    ],
    'AC_SELECT_SOZAI3_E': [
        ((0, 29, 262, 56), 'Escolha o nível de dificuldade', (255, 255, 255), 'left'),
    ],
    'AC_TUTORIAL_SOZAI_E': [
        ((0, 96, 330, 128), 'Aperte START para pular', (255, 255, 255), 'left'),
    ],
}


def draw_line(arr, box, text, colour, align):
    x0, y0, x1, y1 = box
    arr[y0:y1, x0:x1] = 0
    h = y1 - y0
    px = round(h * 0.85)
    S = 4
    f = ImageFont.truetype(FONT, px * S)
    l, t, r, b = f.getbbox(text)
    hl, ht, hr, hb = f.getbbox('H')
    pad = 4 * S
    im = Image.new('L', (r - l + 2 * pad, h * S + 2 * pad), 0)
    ImageDraw.Draw(im).text((pad - l, pad + (h * S - (hb - ht)) // 2 - ht), text, font=f, fill=255)
    maxw = (x1 - x0) - 8
    w = min(im.width // S, maxw + 2 * pad // S)
    m = im.resize((w, im.height // S), Image.LANCZOS)
    outline = m.filter(ImageFilter.MaxFilter(5))
    shadow = Image.new('L', m.size, 0); shadow.paste(outline, (1, 1))
    ox = x0 + 4 - pad // S if align == 'left' else x0 + ((x1 - x0) - w) // 2
    oy = y0 - pad // S
    for layer, col in ((shadow, (0, 0, 0)), (outline, (0, 0, 0)), (m, colour)):
        a = np.asarray(layer).astype(np.float32) / 255
        H, W = arr.shape[:2]
        ys, xs = max(0, oy), max(0, ox)
        ye, xe = min(H, oy + a.shape[0]), min(W, ox + a.shape[1])
        a = a[ys - oy:ye - oy, xs - ox:xe - ox, None]
        reg = arr[ys:ye, xs:xe].astype(np.float32)
        ao = reg[..., 3:] / 255
        an = a + ao * (1 - a)
        rgb = (np.array(col, np.float32) * a + reg[..., :3] * ao * (1 - a)) / np.maximum(an, 1e-6)
        arr[ys:ye, xs:xe] = np.concatenate([rgb, an * 255], 2).clip(0, 255).astype(np.uint8)


def main(data):
    out = os.path.join(data, 'TEXTURE', 'ARCHADE')
    os.makedirs(out, exist_ok=True)
    for name, lines in LINES.items():
        arr = np.array(Image.open(f'{SRC}/{name}.png').convert('RGBA'))
        for box, text, colour, align in lines:
            draw_line(arr, box, text, colour, align)
        save_bmp32(os.path.join(out, name + '.BMP'), arr)
        Image.fromarray(arr, 'RGBA').save(f'/tmp/ui_{name}.png')


if __name__ == '__main__':
    main(sys.argv[1])
