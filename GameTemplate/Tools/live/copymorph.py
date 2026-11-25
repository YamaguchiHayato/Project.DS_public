"""PMX の頂点モーフの中身を、別の頂点モーフの中身で置き換えたコピーを書く。
使い方: python copymorph.py in.pmx out.pmx 置き換えるモーフ名 写すモーフ名
例: まばたきが壊れているモデルで、まばたき = 笑い(両目を閉じる)にする。"""
import struct, sys

src, dst, target, source = sys.argv[1:5]
d = open(src, 'rb').read()
n = d[8]; p = 9
g = list(d[p:p + n]); p += n
enc, addUV, vIdx, tIdx, mIdx, bIdx, mrIdx, rIdx = g[:8]

def text():
    global p
    ln = struct.unpack_from('<i', d, p)[0]; p += 4
    s = d[p:p + ln]; p += ln
    return s.decode('utf-16-le' if enc == 0 else 'utf-8', 'replace')

text(); text(); text(); text()
nv = struct.unpack_from('<i', d, p)[0]; p += 4
for _ in range(nv):
    p += 12 + 12 + 8 + 16 * addUV
    w = d[p]; p += 1
    p += {0: bIdx, 1: bIdx * 2 + 4, 2: bIdx * 4 + 16, 3: bIdx * 2 + 4 + 36, 4: bIdx * 4 + 16}[w]
    p += 4
nf = struct.unpack_from('<i', d, p)[0]; p += 4 + nf * vIdx
nt = struct.unpack_from('<i', d, p)[0]; p += 4
for _ in range(nt): text()
nm = struct.unpack_from('<i', d, p)[0]; p += 4
for _ in range(nm):
    text(); text(); p += 16 + 12 + 4 + 12 + 1 + 16 + 4
    p += tIdx * 2; p += 1
    sh = d[p]; p += 1
    p += 1 if sh else tIdx
    text(); p += 4
nb = struct.unpack_from('<i', d, p)[0]; p += 4
for _ in range(nb):
    text(); text(); p += 12; p += bIdx; p += 4
    fl = struct.unpack_from('<H', d, p)[0]; p += 2
    p += bIdx if fl & 1 else 12
    if fl & 0x300: p += bIdx + 4
    if fl & 0x400: p += 12
    if fl & 0x800: p += 24
    if fl & 0x2000: p += 4
    if fl & 0x20:
        p += bIdx + 8
        ln = struct.unpack_from('<i', d, p)[0]; p += 4
        for _ in range(ln):
            p += bIdx
            lim = d[p]; p += 1
            if lim: p += 24

nmo = struct.unpack_from('<i', d, p)[0]; p += 4
morphs = {}
for _ in range(nmo):
    name = text(); text()
    p += 1
    t = d[p]; p += 1
    countPos = p
    c = struct.unpack_from('<i', d, p)[0]; p += 4
    size = {0: mIdx + 4, 1: vIdx + 12, 2: bIdx + 28, 8: mIdx + 113, 9: mIdx + 4, 10: rIdx + 25}.get(t, vIdx + 16)
    dataStart = p
    p += c * size
    morphs[name] = (t, countPos, dataStart, p, c)

tt, tcount, _, tend, tc = morphs[target]
st, _, sdata, send, sc = morphs[source]
assert tt == 1 and st == 1, '頂点モーフどうしでないと置き換えられない'
out = d[:tcount] + struct.pack('<i', sc) + d[sdata:send] + d[tend:]
open(dst, 'wb').write(out)
print(f'{target}: {tc} offsets -> {sc} offsets (copied from {source})')
