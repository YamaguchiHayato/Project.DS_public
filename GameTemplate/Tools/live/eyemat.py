"""PMXRender の IsEyeMaterial と同じ判定で、PMX の材質のうち「目」(縁の光を掛けない)と見なされるものを出す。
使い方: python eyemat.py model.pmx [model.pmx ...]"""
import struct, sys, glob
def mats(path):
    d = open(path, 'rb').read(); n = d[8]; p = 9; g = list(d[p:p+n]); p += n
    enc, addUV, vIdx, tIdx, mIdx, bIdx = g[:6]
    def text():
        nonlocal p
        ln = struct.unpack_from('<i', d, p)[0]; p += 4; s = d[p:p+ln]; p += ln
        return s.decode('utf-16-le' if enc == 0 else 'utf-8', 'replace')
    def idx(sz):
        nonlocal p; p += sz
    text(); text(); text(); text()
    nv = struct.unpack_from('<i', d, p)[0]; p += 4
    for _ in range(nv):
        p += 12 + 12 + 8 + 16 * addUV; w = d[p]; p += 1
        p += {0: bIdx, 1: bIdx*2+4, 2: bIdx*4+16, 3: bIdx*2+4+36, 4: bIdx*4+16}[w]; p += 4
    nf = struct.unpack_from('<i', d, p)[0]; p += 4 + nf * vIdx
    nt = struct.unpack_from('<i', d, p)[0]; p += 4
    for _ in range(nt): text()
    nm = struct.unpack_from('<i', d, p)[0]; p += 4; out = []
    for _ in range(nm):
        name = text(); en = text(); p += 16+12+4+12+1+16+4; idx(tIdx); idx(tIdx); p += 1
        shared = d[p]; p += 1; p += 1 if shared else tIdx
        memo = text(); p += 4; out.append((name, en, memo))
    return out
def is_eye(s): return 'eye' in s.lower() or '目' in s or '瞳' in s
for f in sys.argv[1:]:
    ms = mats(f)
    eyes = [m[0] + ('(' + m[2] + ')' if m[2] else '') for m in ms if any(is_eye(x) for x in m)]
    print(f.split('/')[-1], '->', eyes)
