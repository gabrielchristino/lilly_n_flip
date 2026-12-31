"""Monta as imagens da loja: python store.py pasta_dos_ppm (saida de sim.c com "width 284")."""
import glob, os, sys
from PIL import Image
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'store')
os.makedirs(out + '/screenshots', exist_ok=True)
for p in sorted(glob.glob(sys.argv[1] + '/*.ppm')):
    im = Image.open(p)
    im.resize((im.width * 7, im.height * 7), Image.NEAREST).save(out + '/screenshots/' + os.path.basename(p)[:-4] + '.png')
# capa 1024x500: o cenario com o titulo do menu
menu = Image.open(sys.argv[1] + '/5menu.ppm'); day = Image.open(sys.argv[1] + '/2lingua.ppm')
day.paste(day.crop((38, 0, 108, 7)), (108, 0))          # tira a barra de equilibrio
bg = day.crop((14, 0, 14 + 256, 125))
bg.paste(bg.crop((0, 123, 256, 124)), (0, 124))          # tira a ponta da dica
title = menu.crop((49, 11, 146, 30)).convert('RGBA')
for y in range(title.height):                            # so o que fica dentro da moldura verde
    row = [title.getpixel((x, y)) for x in range(title.width)]
    green = [x for x, c in enumerate(row) if c[1] > 200 and c[0] < 100 and c[2] < 100]
    for x in range(title.width):
        if not green or x < green[0] or x > green[-1]: title.putpixel((x, y), (0, 0, 0, 0))
title = title.resize((title.width * 2, title.height * 2), Image.NEAREST)
bg.paste(title, (31, 6), title)
bg.resize((1024, 500), Image.NEAREST).convert('RGB').save(out + '/feature-1024x500.png')
