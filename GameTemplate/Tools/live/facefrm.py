"""表情の VMD で、指定のフレームに効いているモーフと重みを出す(目が白く見えるなどの原因調べ)。
使い方: python facefrm.py face.vmd フレーム [フレーム ...]"""
import struct, sys
from collections import defaultdict
def morphs(path):
    d = open(path, 'rb').read(); off = 50
    n = struct.unpack_from('<I', d, off)[0]; off += 4 + n * 111
    n = struct.unpack_from('<I', d, off)[0]; off += 4
    keys = defaultdict(list)
    for i in range(n):
        name = d[off:off+15].split(b'\0')[0].decode('cp932', 'replace')
        fr, w = struct.unpack_from('<If', d, off + 15); keys[name].append((fr, w)); off += 23
    for k in keys: keys[k].sort()
    return keys
path = sys.argv[1]; K = morphs(path)
for fr in map(int, sys.argv[2:]):
    act = []
    for name, ks in K.items():
        prev = [k for k in ks if k[0] <= fr]; nxt = [k for k in ks if k[0] > fr]
        if not prev: continue
        a = prev[-1]; w = a[1]
        if nxt:
            b = nxt[0]; w = a[1] + (b[1]-a[1]) * (fr-a[0]) / (b[0]-a[0])
        if w > 0.05: act.append('%s=%.2f' % (name, w))
    print(fr, ' '.join(act))
