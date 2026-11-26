"""カメラの VMD を曲の頭から終わりまでなめて、カメラがステージの床(指定の材質)の下に入る時間を出す。
使い方: python underfloor.py camera.vmd fps stage.pmx ステージの倍率 材質名,材質名,...
出た時間は winningLive の cameraShifts でカメラを持ち上げる。"""
import sys, io
HERE = __import__('os').path.dirname(__import__('os').path.abspath(__file__))
exec(io.open(HERE + '/camclip.py', encoding='utf-8').read().split("if __name__")[0])
exec(io.open(HERE + '/standh.py', encoding='utf-8').read().split("if __name__")[0])
ks = cam_keys(sys.argv[1]); fps = float(sys.argv[2]); pos, faces, mats = load(sys.argv[3]); scale = float(sys.argv[4])
want = set(sys.argv[5].split(','))
# 面を xz の格子に入れて速くする
grid = {}; G = 4.0
for name, off, fc in mats:
    if name not in want: continue
    for i in range(off, off + fc, 3):
        tri = [tuple(v * scale for v in pos[faces[i+j]]) for j in range(3)]
        xs = [t[0] for t in tri]; zs = [t[2] for t in tri]
        for gx in range(int(min(xs)//G), int(max(xs)//G) + 1):
            for gz in range(int(min(zs)//G), int(max(zs)//G) + 1):
                grid.setdefault((gx, gz), []).append((name, tri))
def above(x, y, z):
    hits = []
    for name, (A, B, C) in grid.get((int(x//G), int(z//G)), []):
        d = (B[2]-C[2])*(A[0]-C[0]) + (C[0]-B[0])*(A[2]-C[2])
        if abs(d) < 1e-9: continue
        l1 = ((B[2]-C[2])*(x-C[0]) + (C[0]-B[0])*(z-C[2])) / d
        l2 = ((C[2]-A[2])*(x-C[0]) + (A[0]-C[0])*(z-C[2])) / d
        l3 = 1 - l1 - l2
        if min(l1, l2, l3) < 0: continue
        h = l1*A[1] + l2*B[1] + l3*C[1]
        if y < h < y + 40: hits.append((name, round(h, 1)))
    return hits
last = None; start = None
end = int(ks[-1][0])
for f in range(0, end + 1, 3):
    e = eye_at(ks, f)[0]; h = above(*e)
    bad = bool(h)
    if bad and start is None: start = f; info = (e, h[:2])
    if not bad and start is not None:
        print('%.2f-%.2f under %s eye %s' % (start/fps, f/fps, info[1], tuple(round(v, 1) for v in info[0]))); start = None
if start is not None: print('%.2f-end under' % (start/fps))
