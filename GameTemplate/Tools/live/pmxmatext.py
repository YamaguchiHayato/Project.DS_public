"""名前に指定の文字を含む材質の、頂点の範囲(位置と UV)を出す。stageScreens の center / uvCenter を決めるのに使う。
使い方: python pmxmatext.py stage.pmx 文字 [文字 ...]   (位置は PMX の単位。ステージの倍率を掛けるとワールド)"""
import struct, sys
def main(path, want):
    d = open(path, 'rb').read(); n = d[8]; p = 9
    g = list(d[p:p + n]); p += n
    enc, addUV, vIdx, tIdx, mIdx, bIdx = g[:6]
    def text():
        nonlocal p
        ln = struct.unpack_from('<i', d, p)[0]; p += 4; s = d[p:p + ln]; p += ln
        return s.decode('utf-16-le' if enc == 0 else 'utf-8', 'replace')
    def idx(size):
        nonlocal p
        v = struct.unpack_from({1: '<b', 2: '<h', 4: '<i'}[size], d, p)[0]; p += size; return v
    text(); text(); text(); text()
    nv = struct.unpack_from('<i', d, p)[0]; p += 4
    pos = []; uv = []
    for _ in range(nv):
        pos.append(struct.unpack_from('<3f', d, p)); uv.append(struct.unpack_from('<2f', d, p + 24))
        p += 12 + 12 + 8 + 16 * addUV
        w = d[p]; p += 1
        p += {0: bIdx, 1: bIdx * 2 + 4, 2: bIdx * 4 + 16, 3: bIdx * 2 + 4 + 36, 4: bIdx * 4 + 16}[w]; p += 4
    nf = struct.unpack_from('<i', d, p)[0]; p += 4
    fmt = {1: 'B', 2: 'H', 4: 'i'}[vIdx]
    faces = struct.unpack_from('<%d%s' % (nf, fmt), d, p); p += nf * vIdx
    nt = struct.unpack_from('<i', d, p)[0]; p += 4
    for _ in range(nt): text()
    nm = struct.unpack_from('<i', d, p)[0]; p += 4; off = 0
    for _ in range(nm):
        name = text(); text(); p += 16 + 12 + 4 + 12 + 1 + 16 + 4; idx(tIdx); idx(tIdx); p += 1
        shared = d[p]; p += 1; p += 1 if shared else tIdx; text()
        fc = struct.unpack_from('<i', d, p)[0]; p += 4
        if any(w in name for w in want):
            vs = set(faces[off:off + fc])
            P = [pos[i] for i in vs]; U = [uv[i] for i in vs]
            mn = [min(q[k] for q in P) for k in range(3)]; mx = [max(q[k] for q in P) for k in range(3)]
            print(name, 'verts', len(vs), 'min', [round(v, 1) for v in mn], 'max', [round(v, 1) for v in mx],
                  'uv', [round(min(u[0] for u in U), 3), round(max(u[0] for u in U), 3), round(min(u[1] for u in U), 3), round(max(u[1] for u in U), 3)])
        off += fc
main(sys.argv[1], sys.argv[2:])
