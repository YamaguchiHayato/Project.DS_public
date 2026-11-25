"""表情の確認用の VMD(モーフだけ)とカメラの VMD を書く。4秒ごとに表情とカメラの向きを切り替える。
使い方: python maketest.py outdir"""
import struct, sys, os, math

out = sys.argv[1]
os.makedirs(out, exist_ok=True)
FPS = 30
SEG = 4 * FPS
states = [('neutral', {}), ('blink', {'まばたき': 1.0}), ('a', {'あ': 1.0}), ('blink+a', {'まばたき': 1.0, 'あ': 1.0}), ('i', {'い': 1.0})]
angles = [35.0, 75.0]   # カメラの向き(度)。0 で正面
segs = [(s, a) for a in angles for s in states]
morph_names = ['まばたき', 'あ', 'い']

def header(name):
    return b'Vocaloid Motion Data 0002\0\0\0\0\0' + name.encode('cp932').ljust(20, b'\0')[:20]

def name15(s):
    return s.encode('cp932').ljust(15, b'\0')[:15]

# 踊りの VMD: 骨は「センター」を動かさないキーを最初と最後に置くだけ(長さを決めるため)。モーフは区切りごとに切り替え。
last = SEG * len(segs)
bones = [(name15('センター'), 0), (name15('センター'), last)]
interp = bytes([20, 20, 0, 0, 20, 20, 20, 20, 107, 107, 107, 107, 107, 107, 107, 107] * 4)
b = header('test') + struct.pack('<I', len(bones))
for nm, fr in bones:
    b += nm + struct.pack('<I3f4f', fr, 0, 0, 0, 0, 0, 0, 1) + interp
keys = []
for i, (s, a) in enumerate(segs):
    f0 = i * SEG
    for m in morph_names:
        w = s[1].get(m, 0.0)
        keys.append((m, f0, w))
        keys.append((m, f0 + SEG - 1, w))
b += struct.pack('<I', len(keys))
for m, f, w in keys:
    b += name15(m) + struct.pack('<If', f, w)
b += struct.pack('<III', 0, 0, 0) + struct.pack('<I', 0)
open(os.path.join(out, 'face_test.vmd'), 'wb').write(b)

# カメラの VMD: 2人の顔の間を見て、区切りごとに向きを変える。
cam = header('カメラ・照明') + struct.pack('<II', 0, 0)
ckeys = []
for i, (s, a) in enumerate(segs):
    for f in (i * SEG, i * SEG + SEG - 1):
        ckeys.append((f, a))
cam += struct.pack('<I', len(ckeys))
cinterp = bytes([20, 107, 20, 107] * 6)
for f, a in ckeys:
    # frame, distance, pos(x,y,z), rot(x,y,z), interp(24), fov, perspective
    cam += struct.pack('<If3f3f', f, -14.0, 0.0, 14.7, 0.0, math.radians(-5), math.radians(a), 0.0) + cinterp + struct.pack('<IB', 25, 0)
cam += struct.pack('<II', 0, 0)
open(os.path.join(out, 'cam_test.vmd'), 'wb').write(cam)
print('segments:', [(i * 4, s[0], a) for i, (s, a) in enumerate(segs)])
