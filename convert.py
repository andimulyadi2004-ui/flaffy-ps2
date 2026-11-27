from PIL import Image
out = open('src/textures.h', 'w')
for n in ['bird', 'pipe', 'bg']:
    im = Image.open('gen/%s.png' % n).convert('RGBA')
    w, h = im.size
    d = []
    for r, g, b, a in im.getdata():
        d += [r, g, b, (a * 128 + 127) // 255]   # alpha GS: 0..128
    out.write('static const unsigned int %s_w=%d,%s_h=%d;\n' % (n, w, n, h))
    out.write('static const unsigned char %s_px[] __attribute__((aligned(128)))={%s};\n'
              % (n, ','.join(map(str, d))))
out.close()
