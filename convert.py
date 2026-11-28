import math, random
from PIL import Image
names = ['bird0','bird1','bird2','pipe','bg','cloud','ground','title','ready','over','pause','panel','medal']
o = open('src/textures.h', 'w')
for n in names:
    im = Image.open('gen/%s.png' % n).convert('RGBA')
    w, h = im.size
    d = []
    for r, g, b, a in im.getdata():
        d += [r, g, b, (a * 128 + 127) // 255]
    o.write('static const unsigned int %s_w=%d,%s_h=%d;\n' % (n, w, n, h))
    o.write('static const unsigned char %s_px[] __attribute__((aligned(128)))={%s};\n' % (n, ','.join(map(str, d))))
o.close()

R = 22050
random.seed(1)
s = open('src/sounds.h', 'w')
def snd(name, dur, fn):
    n = int(R * dur)
    d = [int(max(-1, min(1, fn(i / R, dur))) * 20000) for i in range(n)]
    s.write('static const short snd_%s[]={%s};\n#define SND_%s_N %d\n' % (name, ','.join(map(str, d)), name.upper(), n))
snd('flap', 0.12, lambda t, D: math.sin(2*math.pi*(400*t + 250*t*t/D)) * (1 - t/D))
snd('score', 0.16, lambda t, D: math.sin(2*math.pi*(880 if t < D/2 else 1320)*t) * (1 - t/D) * 0.8)
snd('hit', 0.25, lambda t, D: (random.uniform(-1, 1)*0.6 + math.sin(2*math.pi*150*t)*0.5) * (1 - t/D)**2)
s.close()
