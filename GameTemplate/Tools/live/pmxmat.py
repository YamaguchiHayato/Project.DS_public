"""PMX の頂点の範囲と、材質ごとの名前・テクスチャ・色・面の数・メモを出す。
使い方: python pmxmat.py model.pmx"""
import struct, sys

def main(path):
    d = open(path, 'rb').read()
    n = d[8]; p = 9
    g = list(d[p:p + n]); p += n
    enc, addUV, vIdx, tIdx, mIdx, bIdx, mrIdx, rIdx = g[:8]

    def text():
        nonlocal p
        ln = struct.unpack_from('<i', d, p)[0]; p += 4
        s = d[p:p + ln]; p += ln
        return s.decode('utf-16-le' if enc == 0 else 'utf-8', 'replace')

    def idx(size):
        nonlocal p
        v = struct.unpack_from({1: '<b', 2: '<h', 4: '<i'}[size], d, p)[0]; p += size
        return v

    text(); text(); text(); text()
    nv = struct.unpack_from('<i', d, p)[0]; p += 4
    mn = [1e9] * 3; mx = [-1e9] * 3
    for _ in range(nv):
        pos = struct.unpack_from('<3f', d, p)
        for k in range(3):
            mn[k] = min(mn[k], pos[k]); mx[k] = max(mx[k], pos[k])
        p += 12 + 12 + 8 + 16 * addUV
        w = d[p]; p += 1
        p += {0: bIdx, 1: bIdx * 2 + 4, 2: bIdx * 4 + 16, 3: bIdx * 2 + 4 + 36, 4: bIdx * 4 + 16}[w]
        p += 4
    print('vertices', nv, 'min', [round(v, 1) for v in mn], 'max', [round(v, 1) for v in mx])
    nf = struct.unpack_from('<i', d, p)[0]; p += 4 + nf * vIdx
    nt = struct.unpack_from('<i', d, p)[0]; p += 4
    tex = [text() for _ in range(nt)]
    nm = struct.unpack_from('<i', d, p)[0]; p += 4
    for _ in range(nm):
        name = text(); text()
        diff = struct.unpack_from('<4f', d, p); p += 16
        p += 12 + 4 + 12
        flag = d[p]; p += 1
        p += 16 + 4
        ti = idx(tIdx); si = idx(tIdx)
        smode = d[p]; p += 1
        shared = d[p]; p += 1
        p += 1 if shared else tIdx
        memo = text()
        fc = struct.unpack_from('<i', d, p)[0]; p += 4
        t = tex[ti] if 0 <= ti < len(tex) else '-'
        print(f'  {name:28s} faces={fc // 3:6d} tex={t:34s} diffuse={[round(v, 2) for v in diff]} flag={flag:#04x} memo={memo[:40]!r}')

main(sys.argv[1])
