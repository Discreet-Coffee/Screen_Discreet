# out/*.rgb (1024 x 600, 3 bytes a pixel) to .png, and the .rgb files removed
import glob, os, struct, sys, zlib
W, H = 1024, 600
for p in sorted(glob.glob(os.path.join(sys.argv[1], '*.rgb'))):
    d = open(p, 'rb').read()
    raw = b''.join(b'\0' + d[y * W * 3:(y + 1) * W * 3] for y in range(H))
    chunk = lambda k, v: struct.pack('>I', len(v)) + k + v + struct.pack('>I', zlib.crc32(k + v))
    open(p[:-4] + '.png', 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', W, H, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))
    os.remove(p)
