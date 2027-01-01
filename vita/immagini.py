"""Disegna le immagini di avvio per Vita e PSP dai dischi del programma. Si lancia a mano: python3 vita/immagini.py"""
from PIL import Image, ImageDraw, ImageFont, ImageFilter
from pathlib import Path
import math, random
qui = Path(__file__).resolve().parent; radice = qui.parent
S = 2  # si disegna al doppio e poi si riduce, per avere i bordi morbidi
VERDE = (75, 230, 165); ARANCIO = (255, 150, 70); FONDO = (9, 14, 17)
def carattere(n): return ImageFont.truetype(str(radice/'assets/font.ttf'), n*S)
def fondo(w, h):
    im = Image.new('RGB', (w*S, h*S), FONDO); luce = Image.new('RGB', im.size, (0, 0, 0)); d = ImageDraw.Draw(luce); r = int(h*S*.55)
    for cx, c in ((int(w*S*.16), (12, 74, 52)), (int(w*S*.84), (84, 44, 14))): d.ellipse((cx-r, h*S//2-r, cx+r, h*S//2+r), fill=c)
    luce = luce.filter(ImageFilter.GaussianBlur(h*S//5)); return Image.blend(im, Image.composite(luce, im, Image.new('L', im.size, 255)), .6)
def disco(im, cx, cy, r, colore, giro):
    n = r*2*S; d = Image.new('RGBA', (n, n), (0, 0, 0, 0)); p = ImageDraw.Draw(d); m = n//2
    p.ellipse((0, 0, n-1, n-1), fill=(20, 21, 22, 255), outline=(150, 160, 150, 255), width=max(1, n//150))
    for k in range(int(m*.42), int(m*.96), max(3, n//90)): p.ellipse((m-k, m-k, m+k, m+k), outline=(36, 38, 39, 255), width=max(1, n//320))
    riflesso = Image.new('L', (n, n), 0); q = ImageDraw.Draw(riflesso)
    for a in (35, 215): q.pieslice((0, 0, n, n), a-13, a+13, fill=46)
    riflesso = riflesso.filter(ImageFilter.GaussianBlur(n//40)); d = Image.composite(Image.composite(Image.new('RGBA', (n, n), (225, 232, 226, 255)), d, riflesso), d, d.getchannel('A')); p = ImageDraw.Draw(d)
    e = int(m*.36); p.ellipse((m-e, m-e, m+e, m+e), fill=colore+(255,)); f = ImageFont.truetype(str(radice/'assets/font.ttf'), max(8, int(e*.42)))
    for riga, y in (('VITA', -.42), ('DJ', .42)): p.text((m, m+int(e*y)), riga, font=f, fill=(16, 18, 18, 255), anchor='mm')
    b = max(2, n//70); p.ellipse((m-b, m-b, m+b, m+b), fill=(214, 220, 214, 255))
    d = d.rotate(giro, Image.BICUBIC); im.paste(d, (cx*S-m, cy*S-m), d)
def onda(im, x0, x1, y, alta, seme):
    p = ImageDraw.Draw(im); caso = random.Random(seme); passo = 5*S
    for k, x in enumerate(range(x0*S, x1*S, passo)):
        t = (x-x0*S)/((x1-x0)*S); v = (.35+.65*(k % 8 < 2))*(.55+.45*caso.random())*math.sin(math.pi*t)**.5; h = max(S, int(alta*S*v))
        c = tuple(int(a+(b-a)*t) for a, b in zip(VERDE, ARANCIO)); p.rounded_rectangle((x, y*S-h, x+passo-2*S, y*S+h), S, fill=c)
def scritta(im, x, y, s, n, c): ImageDraw.Draw(im).text((x*S, y*S), s, font=carattere(n), fill=c, anchor='mm')
def salva(im, w, h, dove, tavolozza=True):
    im = im.resize((w, h), Image.LANCZOS)
    # La Vita accetta solo PNG a 256 colori: con altri tipi l'installazione si ferma.
    if tavolozza: im = im.quantize(256, method=Image.MEDIANCUT, dither=Image.FLOYDSTEINBERG)
    im.save(dove, optimize=True)
im = fondo(960, 544); disco(im, 215, 235, 165, (224, 32, 32), 14); disco(im, 745, 235, 165, (238, 120, 30), -14); scritta(im, 480, 200, 'VITA', 62, (236, 243, 238)); scritta(im, 480, 272, 'DJ', 62, VERDE); onda(im, 60, 900, 465, 38, 3); salva(im, 960, 544, qui/'pic0.png')
# In alto la Vita mette le sue icone e al centro il riquadro per aprire: il titolo sta sotto.
im = fondo(840, 500); disco(im, 120, 225, 145, (224, 32, 32), 14); disco(im, 720, 225, 145, (238, 120, 30), -14); scritta(im, 420, 340, 'VITA DJ', 50, (236, 243, 238)); onda(im, 40, 800, 430, 36, 3); salva(im, 840, 500, qui/'livearea/bg.png')
im = fondo(280, 158); disco(im, 62, 66, 46, (224, 32, 32), 14); disco(im, 218, 66, 46, (238, 120, 30), -14); ImageDraw.Draw(im).polygon([(126*S, 46*S), (126*S, 86*S), (160*S, 66*S)], fill=VERDE); onda(im, 14, 266, 136, 14, 5); salva(im, 280, 158, qui/'livearea/startup.png')
im = fondo(480, 272); disco(im, 100, 112, 80, (224, 32, 32), 14); disco(im, 380, 112, 80, (238, 120, 30), -14); scritta(im, 240, 96, 'VITA', 32, (236, 243, 238)); scritta(im, 240, 133, 'DJ', 32, VERDE); onda(im, 30, 450, 232, 20, 3); salva(im, 480, 272, radice/'psp/pic1.png', False)
im = fondo(144, 80); disco(im, 38, 40, 34, (224, 32, 32), 0); scritta(im, 108, 28, 'VITA', 20, (236, 243, 238)); scritta(im, 108, 52, 'DJ', 20, VERDE); salva(im, 144, 80, radice/'psp/icon0.png', False)
