"""Gera os icones a partir do desenho do jogo: python icon.py icon.ppm (saida do comando "icon" de sim.c)."""
import os, sys
from PIL import Image, ImageDraw
res = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'app', 'src', 'main', 'res')
im = Image.open(sys.argv[1]).convert('RGBA').crop((66, 26, 174, 134))
im.putdata([(0, 0, 0, 0) if p[:3] == (248, 0, 248) else p for p in im.getdata()])
fg = im.resize((432, 432), Image.NEAREST)
fg.save(res + '/drawable-nodpi/ic_foreground.png')
full = Image.new('RGBA', (432, 432), '#183060'); full.alpha_composite(fg)
os.makedirs(res + '/mipmap-xxxhdpi', exist_ok=True)
old = full.crop((72, 72, 360, 360)).resize((192, 192), Image.NEAREST)
mask = Image.new('L', (192, 192)); ImageDraw.Draw(mask).rounded_rectangle((0, 0, 191, 191), 36, fill=255)
old.putalpha(mask); old.save(res + '/mipmap-xxxhdpi/ic_launcher.png')
os.makedirs(os.path.join(res, '..', '..', '..', '..', 'store'), exist_ok=True)
full.crop((40, 40, 392, 392)).resize((512, 512), Image.NEAREST).convert('RGB').save(os.path.join(res, '..', '..', '..', '..', 'store', 'icon-512.png'))
