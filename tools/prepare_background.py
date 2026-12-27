"""Genera el fondo y los tiradores a partir de la imagen de referencia."""
from PIL import Image, ImageDraw, ImageFilter
src = Image.open('Resources/reference.png').convert('RGB')
out = src.copy()

def soft(size, box, blur):
    m = Image.new('L', size, 0)
    ImageDraw.Draw(m).rounded_rectangle(box, radius=10, fill=255)
    return m.filter(ImageFilter.GaussianBlur(blur))

# borrar los puntos indicadores: se rellenan con el mismo metal girado
def erase(cx, cy, x, y, r):
    s = 70
    cap = src.crop((cx-s, cy-s, cx+s, cy+s))
    rot = cap.rotate(70, resample=Image.BICUBIC, center=(s, s))
    m = Image.new('L', cap.size, 0)
    ImageDraw.Draw(m).ellipse([x-cx+s-r, y-cy+s-r, x-cx+s+r, y-cy+s+r], fill=255)
    out.paste(rot, (cx-s, cy-s), m.filter(ImageFilter.GaussianBlur(1.5)))
for k in [(189,290,189,240,13), (189,290,212,243,9), (488,290,487,239,13), (790,290,789,239,13),
          (136,577,149,540,9), (370,577,384,540,9), (601,577,625,545,10), (833,577,848,541,10),
          (1174,845,1174,812,9), (1328,845,1328,813,9)]:
    erase(*k)

# tiradores como sprites; el riel se reconstruye estirando una fila limpia
for name, x, y in [('blue', 1043, 406), ('blue', 1169, 264), ('blue', 1297, 240), ('orange', 1424, 325)]:
    if y in (406, 325):
        sprite = src.crop((x-34, y-27, x+34, y+27)).convert('RGBA')
        sprite.putalpha(soft((68, 54), [9, 7, 59, 47], 3))
        sprite.save('Resources/thumb_%s.png' % name)
    clean_y = 500 if y < 330 else 340
    clean_y = 500 if y < 330 else 340
    top = max(214, y-52)
    h = y + 46 - top
    row = src.crop((x-42, clean_y, x+42, clean_y+1)).resize((84, h))
    out.paste(row, (x-42, top), soft((84, h), [4, 3, 80, h-3], 2))

# barra CUT: tiradores fuera, barra continua
sprite = src.crop((30, 802, 84, 856)).convert('RGBA')
m = Image.new('L', (54, 54), 0)
ImageDraw.Draw(m).ellipse([4, 4, 50, 50], fill=255)
sprite.putalpha(m.filter(ImageFilter.GaussianBlur(1.5)))
sprite.save('Resources/thumb_cut.png')
bar = out.copy()
for x0, x1, column in [(20, 57, 476), (57, 431, 240), (431, 468, 476)]:
    bar.paste(src.crop((column, 800, column+1, 858)).resize((x1-x0, 58)), (x0, 800))
out.paste(bar.crop((20, 800, 468, 858)), (20, 800), soft((448, 58), [10, 7, 438, 51], 5))

# vaciar los textos dinámicos
d = ImageDraw.Draw(out)
for y in range(36, 77):
    d.line([(724, y), (1008, y)], fill=src.getpixel((1000, y)))
out.save('Resources/background.png')
