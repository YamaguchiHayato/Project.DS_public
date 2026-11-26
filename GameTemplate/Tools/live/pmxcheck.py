"""PMX のテクスチャ・腕の角度・モーフ名を出し、表情 VMD のモーフ名と突き合わせる。
使い方: python pmxcheck.py model.pmx [face.vmd ...]"""
import struct, sys, math, os

def read_pmx(path):
    d = open(path, 'rb').read()
    p = 9
    g = list(d[p - 1 + 1 - 1: p - 1 + 1 - 1])  # dummy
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

    model = text(); text(); text(); text()
    nv = struct.unpack_from('<i', d, p)[0]; p += 4
    for _ in range(nv):
        p += 12 + 12 + 8 + 16 * addUV
        w = d[p]; p += 1
        p += {0: bIdx, 1: bIdx * 2 + 4, 2: bIdx * 4 + 16, 3: bIdx * 2 + 4 + 36, 4: bIdx * 4 + 16}[w]
        p += 4
    nf = struct.unpack_from('<i', d, p)[0]; p += 4 + nf * vIdx
    nt = struct.unpack_from('<i', d, p)[0]; p += 4
    textures = [text() for _ in range(nt)]
    nm = struct.unpack_from('<i', d, p)[0]; p += 4
    for _ in range(nm):
        text(); text(); p += 16 + 12 + 4 + 12 + 1 + 16 + 4
        p += tIdx * 2
        p += 1
        shared = d[p]; p += 1
        p += 1 if shared else tIdx
        text(); p += 4
    nb = struct.unpack_from('<i', d, p)[0]; p += 4
    bones = {}
    for _ in range(nb):
        name = text(); text()
        pos = struct.unpack_from('<3f', d, p); p += 12
        idx(bIdx); p += 4
        flag = struct.unpack_from('<H', d, p)[0]; p += 2
        p += bIdx if flag & 1 else 12
        if flag & 0x300: p += bIdx + 4
        if flag & 0x400: p += 12
        if flag & 0x800: p += 24
        if flag & 0x2000: p += 4
        if flag & 0x20:
            p += bIdx + 4 + 4
            ln = struct.unpack_from('<i', d, p)[0]; p += 4
            for _ in range(ln):
                p += bIdx
                lim = d[p]; p += 1
                if lim: p += 24
        bones[name] = pos
    nmo = struct.unpack_from('<i', d, p)[0]; p += 4
    morphs = []
    for _ in range(nmo):
        name = text(); text()
        p += 1
        t = d[p]; p += 1
        c = struct.unpack_from('<i', d, p)[0]; p += 4
        size = {0: mIdx + 4, 1: vIdx + 12, 2: bIdx + 28, 8: mIdx + 113, 9: mIdx + 4, 10: rIdx + 25}.get(t, vIdx + 16)
        p += c * size
        morphs.append(name)
    return model, textures, bones, morphs

def vmd_morph_names(path):
    d = open(path, 'rb').read()
    off = 50
    n = struct.unpack_from('<I', d, off)[0]; off += 4 + n * 111
    n = struct.unpack_from('<I', d, off)[0]; off += 4
    names = set()
    for i in range(n):
        names.add(d[off + i * 23: off + i * 23 + 15].split(b'\0')[0].decode('cp932', 'replace'))
    return names

model, textures, bones, morphs = read_pmx(sys.argv[1])
base = os.path.dirname(sys.argv[1])
print('model:', model, ' bones:', len(bones), ' morphs:', len(morphs))
for t in textures:
    print('  tex', t, 'OK' if os.path.exists(os.path.join(base, t)) else 'MISSING')
for side in ('左', '右'):
    a, e = bones.get(side + '腕'), bones.get(side + 'ひじ')
    if a and e:
        print(' ', side, 'arm below horizontal: %.1f deg' % math.degrees(math.atan2(-(e[1] - a[1]), abs(e[0] - a[0]))))
print('  IK bones:', [n for n in bones if 'ＩＫ' in n or 'IK' in n])
for v in sys.argv[2:]:
    names = vmd_morph_names(v)
    hit = names & set(morphs)
    print(f'  face {os.path.basename(v)}: {len(hit)}/{len(names)} morphs match; missing sample: {sorted(names - set(morphs))[:8]}')
