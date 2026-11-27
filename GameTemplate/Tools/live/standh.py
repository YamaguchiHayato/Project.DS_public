"""ステージの PMX(倍率つき)で、指定の (x, z) の真上・真下にある面の高さを材質ごとに出す。
使い方: python standh.py stage.pmx 倍率 x,z [x,z ...]"""
import struct, sys
def load(path):
    d = open(path, 'rb').read(); n = d[8]; p = 9; g = list(d[p:p+n]); p += n
    enc, addUV, vIdx, tIdx, mIdx, bIdx = g[:6]
    def text():
        nonlocal p
        ln = struct.unpack_from('<i', d, p)[0]; p += 4; s = d[p:p+ln]; p += ln
        return s.decode('utf-16-le' if enc == 0 else 'utf-8', 'replace')
    text(); text(); text(); text()
    nv = struct.unpack_from('<i', d, p)[0]; p += 4; pos = []
    for _ in range(nv):
        pos.append(struct.unpack_from('<3f', d, p)); p += 12 + 12 + 8 + 16 * addUV; w = d[p]; p += 1
        p += {0: bIdx, 1: bIdx*2+4, 2: bIdx*4+16, 3: bIdx*2+4+36, 4: bIdx*4+16}[w]; p += 4
    nf = struct.unpack_from('<i', d, p)[0]; p += 4
    fmt = {1: 'B', 2: 'H', 4: 'i'}[vIdx]; faces = struct.unpack_from('<%d%s' % (nf, fmt), d, p); p += nf * vIdx
    nt = struct.unpack_from('<i', d, p)[0]; p += 4
    for _ in range(nt): text()
    nm = struct.unpack_from('<i', d, p)[0]; p += 4; mats = []; off = 0
    for _ in range(nm):
        name = text(); text(); p += 16+12+4+12+1+16+4; p += tIdx * 2 + 1
        shared = d[p]; p += 1; p += 1 if shared else tIdx; text()
        fc = struct.unpack_from('<i', d, p)[0]; p += 4; mats.append((name, off, fc)); off += fc
    return pos, faces, mats
def heights(pos, faces, mats, x, z, scale):
    out = {}
    for name, off, fc in mats:
        for i in range(off, off + fc, 3):
            a, b, c = (pos[faces[i]], pos[faces[i+1]], pos[faces[i+2]])
            A = [v * scale for v in a]; B = [v * scale for v in b]; C = [v * scale for v in c]
            # barycentric in xz
            d = (B[2]-C[2])*(A[0]-C[0]) + (C[0]-B[0])*(A[2]-C[2])
            if abs(d) < 1e-9: continue
            l1 = ((B[2]-C[2])*(x-C[0]) + (C[0]-B[0])*(z-C[2])) / d
            l2 = ((C[2]-A[2])*(x-C[0]) + (A[0]-C[0])*(z-C[2])) / d
            l3 = 1 - l1 - l2
            if min(l1, l2, l3) < 0: continue
            y = l1*A[1] + l2*B[1] + l3*C[1]
            out.setdefault(name, []).append(round(y, 1))
    return out
if __name__ == '__main__':
    pos, faces, mats = load(sys.argv[1]); scale = float(sys.argv[2])
    for xz in sys.argv[3:]:
        x, z = map(float, xz.split(','))
        h = heights(pos, faces, mats, x, z, scale)
        print((x, z), {k: sorted(set(v)) for k, v in h.items()})
