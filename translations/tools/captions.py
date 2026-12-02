"""Portuguese versions of the menu description images (bottom captions and the main menu box).

Each English line is redrawn in the same place, so every description keeps the rectangle the
game reads it from. Output: <out>/TEXTURE/XBOX/<NAME>.BMP (32-bit BMP with alpha)."""
import sys, os
import numpy as np
from PIL import Image, ImageDraw, ImageFont
sys.path.insert(0, os.path.dirname(__file__))
from render import save_bmp32

SRC = '/home/claude/portable/texture_dump/TEXTURE/XBOX'
FONT = '/home/claude/fonts/MPLUSRounded1c-Medium.ttf'

# Bottom caption strips: 48 px rows on a tiled star background (tile 40 x 48).
SOZAI3 = [
 "Continue a partida.",
 "Veja os controles ou mude as opções.",
 "Veja os placares.",
 "Veja suas conquistas.",
 "Encerre a partida e volte ao menu de título.",
 "Veja como se joga.",
 "Mude as configurações do controle.",
 "Mude outras configurações.",
 "Saia do menu de ajuda e opções.",
 "Mude o número de vidas.",
 "Muda a dificuldade do modo original. (Só vale para o Heart Pounding Mode.)",
 "Mude o idioma das vozes.",
 "Mude o idioma das legendas.",
 "Mude o tamanho da tela e o papel de parede.",
 "Mude o volume do som.",
 "Volta tudo ao padrão, menos as configurações de tela e de som.",
 "Salve as configurações e saia do menu.",
 "Mude o volume da música.",
 "Mude o volume dos efeitos sonoros.",
 "Mude o volume das vozes.",
 "Volte o som ao padrão.",
 "Salve as configurações e saia do menu.",
 "Mude o papel de parede.",
 "Mude a largura da tela.",
 "Mude a altura da tela.",
 "Muda como o status aparece quando a personagem chega perto do topo ou da base da tela.",
 "Volte a tela ao padrão.",
 "Salve as configurações e saia do menu.",
 "Mude os comandos.",
 "Mude a vibração.",
 "Volte as configurações ao padrão.",
 "Salve as configurações e saia do menu.",
]
SOZAI4 = [
 "Modo de 1 jogador. Dá para salvar o replay.",
 "Modo de 2 jogadores. Não dá para salvar o replay.",
 "Jogue o MODO HISTÓRIA. Não dá para salvar o replay.",
 "Modo cooperativo ONLINE. Não dá para salvar o replay.",
 "Dois modos de jogo. Só o Score Attack Mode salva o replay.",
 "Ajuda e opções.",
 "Volte ao menu principal.",
]
SOZAI2_ROWS = [  # rows 952.. of TW360_SELECT_SOZAI2_E (the last row, the Xbox LIVE note, stays)
 ("Tão fácil que qualquer um joga.", (255, 255, 255)),
 ("Dificuldade fácil", (255, 255, 255)),
 ("Dificuldade difícil", (255, 255, 255)),
 ("A mais difícil. Não é para iniciantes! Para quem quer emoção brutal!", None),
 ("Faça o máximo de pontos antes de o tempo acabar.", (255, 255, 255)),
 ("Um chefe atrás do outro. Derrote todos e busque o recorde.", (255, 255, 255)),
]
# Text on a transparent background in TW360_SELECT_SOZAI2_E: (box, text, align).
SOZAI2_LABELS = [
 ((4, 68, 470, 108), "Escolha o nível de dificuldade", 'left'),
 ((528, 68, 962, 108), "Escolha o modo de jogo.", 'left'),
 ((866, 316, 1250, 356), "Escolha o tempo limite.", 'center'),
 ((866, 356, 1250, 396), "Escolha a rodada.", 'center'),
]
# Main menu description box (TW360_TOP_MENU2_E): one Portuguese line per English line.
TOP_MENU2 = [
 "Jogue a versão nova,", "feita para o Xbox 360.",
 "Jogue o modo original.",
 "Assista aos replays.", "Você pode descobrir novas", "estratégias para suas aventuras!",
 "Veja os placares das bruxas e os", "recordes do mundo todo.", "Também dá para baixar replays.",
 "Veja suas conquistas.", "Você só é uma bruxa de verdade", "quando desbloquear tudo!",
 "Veja os controles e tutoriais.", "Mude as configurações.",
 "Desbloqueie a versão completa",
 "Jogue a versão completa e", "parta para mundos de aventura!",
 "Veja o conteúdo para download.",
 "Saia do jogo.",
 "Jogue de novo!",
 "Veja os placares das bruxas e os", "recordes do mundo todo.",
]

def font(px): return ImageFont.truetype(FONT, px)

def line_image(text, px, stretch, fill, shadow, maxw):
    """Text drawn at 4x and reduced, stretched horizontally and squeezed to fit maxw."""
    S = 4
    f = font(px * S)
    l, t, r, b = f.getbbox(text)
    w, h = r - l + 8 * S, px * S * 2
    im = Image.new('L', (w, h), 0)
    ImageDraw.Draw(im).text((4 * S - l, px * S // 2), text, font=f, fill=255)
    tw = (r - l + 8 * S) * stretch / S
    tw = min(tw, maxw)
    m = im.resize((max(1, round(tw)), h // S), Image.LANCZOS)
    hl, ht, hr, hb = f.getbbox('H')
    m.cap_top = (px * S // 2 + ht) / S   # where the top of a capital letter is in the mask
    m.cap_h = (hb - ht) / S
    return m

def compose(dst, mask, x, y, fill, shadow):
    """Draws the mask at (x, y) with a dark drop shadow (+2, +2) when shadow is set."""
    H, W = dst.shape[:2]
    m = np.asarray(mask).astype(float) / 255
    layers = []
    if shadow: layers.append((2, 2, (0, 0, 0), 0.85))
    layers.append((0, 0, fill, 1.0))
    for dx, dy, col, op in layers:
        x0, y0 = x + dx, y + dy
        mh, mw = m.shape
        sx0, sy0 = max(0, -x0), max(0, -y0)
        ex, ey = min(mw, W - x0), min(mh, H - y0)
        if ex <= sx0 or ey <= sy0: continue
        a = m[sy0:ey, sx0:ex, None] * op
        reg = dst[y0 + sy0:y0 + ey, x0 + sx0:x0 + ex]
        reg[..., :3] = reg[..., :3] * (1 - a) + np.array(col) * a
        reg[..., 3:] = np.maximum(reg[..., 3:], a * 255)

def strip_background(arr, rows_y0):
    """A clean 48-px row: the 40x48 star tile from the left margin, repeated."""
    tile = arr[rows_y0:rows_y0 + 48, 0:40].copy()
    reps = -(-arr.shape[1] // 40)
    return np.tile(tile, (1, reps, 1))[:, :arr.shape[1]]

def strips(name, lines, y0=0, colors=None):
    arr = np.asarray(Image.open(f'{SRC}/{name}.png').convert('RGBA')).astype(float)
    bg = strip_background(arr, y0)
    for i, text in enumerate(lines):
        y = y0 + 48 * i
        arr[y:y + 48] = bg
        fill = (255, 255, 255)
        if colors and colors[i] is None: fill = (235, 30, 30)
        m = line_image(text, 33, 1.12, fill, True, arr.shape[1] - 60)
        x = (arr.shape[1] - m.width) // 2
        compose(arr, m, x, round(y + 8 - m.cap_top), fill, True)
    return arr

def labels(arr, items):
    for (x0, y0, x1, y1), text, align in items:
        arr[y0:y1, x0:x1] = 0
        m = line_image(text, 30, 1.0, (255, 255, 255), True, x1 - x0 - 6)
        x = x0 + 2 if align == 'left' else x0 + (x1 - x0 - m.width) // 2
        ty = round((y0 + y1) / 2 - m.cap_h / 2 - m.cap_top - 3)
        # black outline: draw the mask shifted around, then the white text
        for dx in (-2, -1, 0, 1, 2):
            for dy in (-2, -1, 0, 1, 2):
                if dx or dy: compose(arr, m, x + dx, ty + dy, (0, 0, 0), False)
        compose(arr, m, x, ty, (255, 255, 255), False)

def top_menu2(name, lines):
    arr = np.asarray(Image.open(f'{SRC}/{name}.png').convert('RGBA')).astype(float)
    al = arr[..., 3]
    rows = (al > 40).sum(1)
    spans, inl = [], False
    for y, v in enumerate(rows):
        if v and not inl: s, inl = y, True
        if not v and inl: spans.append((s, y)); inl = False
    assert len(spans) == len(lines), (len(spans), len(lines))
    for (s, e), text in zip(spans, lines):
        top = s - 3
        arr[max(0, top):e + 3, :, 3] = 0
        m = line_image(text, 29, 1.0, (255, 255, 255), False, arr.shape[1] - 14)
        compose(arr, m, 8 - 4, round(s + 2 - m.cap_top), (255, 255, 255), False)
    arr[..., :3] = np.where(arr[..., 3:] > 0, arr[..., :3], np.array([35, 31, 94]))
    return arr

def save(arr, out, name):
    os.makedirs(out, exist_ok=True)
    a8 = np.clip(arr, 0, 255).astype(np.uint8)
    save_bmp32(os.path.join(out, name + '.BMP'), a8)
    Image.fromarray(a8, 'RGBA').save(f'/tmp/cap_{name}.png')

if __name__ == '__main__':
    out = os.path.join(sys.argv[1], 'TEXTURE', 'XBOX')
    save(strips('TW360_SELECT_SOZAI3_E', SOZAI3), out, 'TW360_SELECT_SOZAI3_E')
    save(strips('TW360_SELECT_SOZAI4_E', SOZAI4), out, 'TW360_SELECT_SOZAI4_E')
    a2 = strips('TW360_SELECT_SOZAI2_E', [t for t, c in SOZAI2_ROWS], 952, [c for t, c in SOZAI2_ROWS])
    labels(a2, SOZAI2_LABELS)
    save(a2, out, 'TW360_SELECT_SOZAI2_E')
    save(top_menu2('TW360_TOP_MENU2_E', TOP_MENU2), out, 'TW360_TOP_MENU2_E')
