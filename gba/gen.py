#!/usr/bin/env python3
"""Extrai arte, fontes, paleta e musicas de legacy/source/main_win32.c e sintetiza os sons."""
import re, math, random, os
import numpy as np
here = os.path.dirname(os.path.abspath(__file__))
S = open(here + '/../legacy/source/main_win32.c', encoding='utf-8', errors='replace').read()
os.makedirs(here + '/build', exist_ok=True)
out = ['/* Gerado por gen.py - nao editar */', '#include "gba.h"']

def func(name):
    i = S.index(name + '('); 
    while True:                                   # pula prototipos
        b, sc = S.index('{', i), S.index(';', i)
        if b < sc: break
        i = S.index(name + '(', i + 1)
    e = S.index('\n}', b)
    return S[b:e]

def block(start):
    i = S.index(start); return S[i:S.index('};', i) + 2]

# paleta
pal = [0] * 256
for m in re.finditer(r'set_vga_color\((\d+),\s*(\d+),\s*(\d+),\s*(\d+)\)', func('void configure_palette')):
    i, r, g, b = map(int, m.groups())
    r, g, b = (min(63, v) * 255 // 63 for v in (r, g, b))
    if 225 <= i <= 228: r, b, g = min(255, int(r * 1.25)), min(255, int(b * 1.15)), int(g * .6)
    pal[i] = r >> 3 | g >> 3 << 5 | b >> 3 << 10
out.append('const u16 game_palette[256]={%s};' % ','.join(map(str, pal)))

f = block('static const unsigned char font_5x7'); out.append(f.replace('static ', '').replace('FONT_GLYPH_COUNT', '44'))

# poligonos do sapo e do jacare, em meias unidades
COL = dict(top_color=100, side_color=101, shadow_color=102, throat_color=103)
def polys(name, ox, oy, flex):
    X, Y, res = {}, {}, []
    for l in func(name).split('\n'):
        for ax, i, e in re.findall(r'temporary_vertex_([xy])\[(\d+)\]\s*=\s*[VJ][XY]\((.*?)\);', l):
            v = eval(re.sub(r'(\d)f\b', r'\1', e.replace('(int)', 'int')), {'leg_flex': flex})
            (X if ax == 'x' else Y)[int(i)] = round(2 * (v - (ox if ax == 'x' else oy)))
        m = re.search(r'draw_polygon\(temporary_vertex_x, temporary_vertex_y, (\d+), (\w+)\)', l)
        if m:
            n = int(m[1]); c = COL.get(m[2]); c = int(m[2]) if c is None else c
            res += [n, c] + [v for i in range(n) for v in (X[i], Y[i])]
    assert all(-128 <= v < 256 for v in res)
    return res + [0]
for sym, a in (('frog_idle', ('void draw_frog', 0, 0, 0.)), ('frog_jump', ('void draw_frog', 0, 0, 1.)), ('croc_shape', ('void draw_crocodile_sprite', 129, 72, 0.))):
    out.append('const s16 %s[]={%s};' % (sym, ','.join(map(str, polys(*a)))))

i = S.index('RenderShape background_plants[]'); out.append('const ' + S[i:S.index('};', i) + 2])
i = S.index('ScreenLine background_lines[]'); out.append('const ' + S[i:S.index('};', i) + 2])
out.append('const int background_plant_count=sizeof(background_plants)/sizeof(background_plants[0]);\nconst int background_line_count=sizeof(background_lines)/sizeof(background_lines[0]);')
out.append('const s16 sin_table[256]={%s};' % ','.join(str(round(16384 * math.sin(i * math.pi / 128))) for i in range(256)))
out.append('const u32 reciprocal[512]={0,%s};' % ','.join(str(65536 // i) for i in range(1, 512)))

# musica: mesma ordem e mesma transposicao (+5) do original
order = re.findall(r'\{(\w+_melody),', block('MusicTrack game_playlist[]'))
notes = []
for t in order:
    for n, d in re.findall(r'\{(\d+),\s*(\d+)\}', block('MusicNote ' + t)):
        notes.append((int(n) + 5 if int(n) else 0, int(d)))
# trilha da noite: calma, em la menor (mesmo banjo)
night = [(57,420),(60,420),(64,420),(69,840),(67,420),(64,420),(60,840),(0,420),
         (55,420),(59,420),(62,420),(67,840),(65,420),(62,420),(59,840),(0,420),
         (57,420),(60,420),(64,420),(72,630),(71,210),(69,420),(64,420),(65,840),
         (64,420),(62,420),(60,1260),(0,840)]
used = sorted({n for n, _ in notes + night if n})

RATE = 16777216 / 924            # 304 amostras por quadro, exato
rng = np.random.default_rng(7)
def norm(x, peak): return x / np.abs(x).max() * peak
def banjo(m):
    f0 = 440 * 2 ** ((m - 69) / 12); N = 304 * 40; p = RATE / f0; L = int(p - .5); fr = p - .5 - L
    d = rng.uniform(-1, 1, L + 2); d -= np.roll(d, max(1, int(p * .13)))    # palhetada perto do cavalete
    d = list(d); o = np.zeros(N); decay = .5 ** (1 / (f0 * .16))
    buf = d[:]; n = len(buf); prev = 0
    hist = np.concatenate([buf, np.zeros(N)])
    for i in range(n, n + N):
        a = hist[i - L] * (1 - fr) + hist[i - L - 1] * fr
        b = hist[i - L - 1] * (1 - fr) + (hist[i - L - 2] if i - L - 2 >= 0 else 0) * fr
        hist[i] = decay * .5 * (a + b)
    o = hist[n:]; t = np.arange(N) / RATE
    o = o + .25 * np.sin(2 * math.pi * 310 * t) * np.exp(-t * 60) * np.abs(o).max()
    o[-1200:] *= np.linspace(1, 0, 1200)
    return norm(o, 88)
def T(fr): return np.arange(304 * fr) / RATE
def fade(x): x[-300:] *= np.linspace(1, 0, 300); return x
def buzz():
    t = T(60); k = lambda hz: round(hz * t[-1]) / (len(t) / RATE)         # ciclos inteiros: loop sem clique
    w = np.sin(2 * math.pi * k(142) * t) + .6 * np.sin(2 * math.pi * k(285) * t) + .35 * np.sin(2 * math.pi * k(427) * t)
    return norm(w * (.35 + .65 * (.5 + .5 * np.sin(2 * math.pi * k(1) * t))) + rng.normal(0, .15, len(t)), 9)
def hit():
    t = T(20); n = np.convolve(rng.normal(0, 1, len(t)), np.ones(12) / 12, 'same')
    return fade(norm(np.sin(2 * math.pi * (70 * t + 60 * (1 - np.exp(-t * 25)) / 25)) * np.exp(-t * 11) + 1.6 * n * np.exp(-t * 22), 120))
def chime(a, b):
    t = T(22); o = np.zeros(len(t))
    for m, s in ((a, 0.), (b, .06)):
        u = np.maximum(t - s, 0); f0 = 440 * 2 ** ((m - 69) / 12)
        o += (t >= s) * (np.sin(2 * math.pi * f0 * u) + .3 * np.sin(4 * math.pi * f0 * u)) * np.exp(-u * 11)
    return fade(norm(o, 85))
def croak():
    t = T(12); p = (t * 62) % 1
    return fade(norm(np.exp(-p * 7) * np.sin(2 * math.pi * 430 * t) * np.minimum(1, t * 80) * np.exp(-t * 9) + .5 * np.sin(2 * math.pi * 150 * t) * np.exp(-t * 25), 95))
names = []
def emit(name, x):
    q = np.clip(np.round(x), -127, 127).astype(int)
    q = np.concatenate([q, np.zeros(608, int)]) if name != 'buzz' else np.concatenate([q, q[:304]])
    out.append('const s8 __attribute__((aligned(4))) snd_%s[]={%s};' % (name, ','.join(map(str, q))))
for n in used: emit('note%d' % n, banjo(n))
def warn():                                   # dois bipes agudos: quase virando
    t = T(18); f = np.where(t < 0.12, 1320, 990)
    return fade(norm(np.sign(np.sin(2 * math.pi * f * t)) * (np.sin(math.pi * (t % 0.12) / 0.12) ** .5), 70))
def plop():                                   # tronco caindo na agua
    t = T(14); f = 620 * np.exp(-t * 14) + 120
    return fade(norm(np.sin(2 * math.pi * np.cumsum(f) / RATE) * np.exp(-t * 16) + .3 * rng.normal(0, 1, len(t)) * np.exp(-t * 40), 90))
def screech():                                # grito da garca
    t = T(24); f = 1900 + 500 * np.sin(2 * math.pi * 23 * t)
    return fade(norm((np.sin(2 * math.pi * np.cumsum(f) / RATE) + .4 * rng.normal(0, 1, len(t))) * np.minimum(1, t * 30) * np.exp(-t * 4), 75))
def bloop():                                  # peixe saltando
    t = T(14); f = 260 + 900 * t / t[-1]
    return fade(norm(np.sin(2 * math.pi * np.cumsum(f) / RATE) * np.exp(-t * 9), 90))
def power():                                  # arpejo subindo
    t = T(30); o = np.zeros(len(t))
    for k, m in enumerate((72, 76, 79, 84)):
        u = np.maximum(t - k * .07, 0); f0 = 440 * 2 ** ((m - 69) / 12)
        o += (t >= k * .07) * np.sin(2 * math.pi * f0 * u) * np.exp(-u * 9)
    return fade(norm(o, 85))
def growl():                                  # rosnado grave do chefe
    t = T(26); saw = 2 * ((58 * t + 6 * np.sin(2 * math.pi * 7 * t)) % 1) - 1
    n = np.convolve(rng.normal(0, 1, len(t)), np.ones(8) / 8, 'same')
    return fade(norm((saw + .8 * n) * np.minimum(1, t * 20) * np.exp(-t * 3), 105))
def whoosh():                                 # vento / por um triz
    t = T(16); n = rng.normal(0, 1, len(t)); env = np.sin(math.pi * t / t[-1])
    k = np.ones(5) / 5; n = np.convolve(n, k, 'same') - np.convolve(n, np.ones(30) / 30, 'same')
    return fade(norm(n * env, 60))
for k, v in dict(buzz=buzz(), hit=hit(), collect=chime(72, 76), rare=chime(76, 88), croak=croak(),
                 warn=warn(), plop=plop(), screech=screech(), bloop=bloop(), power=power(),
                 growl=growl(), whoosh=whoosh()).items(): emit(k, v)
out.append('const s8*const note_sample[128]={%s};' % ','.join('[%d]=snd_note%d' % (n, n) for n in used))
out.append('const MusicNote music[]={%s};\nconst int music_length=%d;' % (','.join('{%d,%d}' % x for x in notes), len(notes)))
out.append('const MusicNote music_night[]={%s};\nconst int music_night_length=%d;' % (','.join('{%d,%d}' % x for x in night), len(night)))
open(here + '/build/assets.c', 'w').write('\n'.join(out))
print(len(notes), 'notas;', len(used), 'samples de banjo')
