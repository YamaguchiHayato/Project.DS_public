"""カメラの VMD から、指定の時刻(秒)のカメラの位置・向き・注視点・画角を出す(LiveCameraMotion と同じ計算)。
使い方: python camclip.py camera.vmd 秒 [秒 ...]   (fps は 30 で固定。60fps のカメラは秒を2倍して渡す)"""
import struct, sys, math
def cam_keys(path):
    d = open(path, 'rb').read(); off = 50
    n = struct.unpack_from('<I', d, off)[0]; off += 4 + n * 111
    n = struct.unpack_from('<I', d, off)[0]; off += 4 + n * 23
    n = struct.unpack_from('<I', d, off)[0]; off += 4; ks = []
    for i in range(n):
        fr, dist, px, py, pz, rx, ry, rz = struct.unpack_from('<If3f3f', d, off)
        fov = struct.unpack_from('<I', d, off + 4 + 4 + 12 + 12 + 24)[0]
        ks.append((fr, dist, (px, py, pz), (rx, ry, rz), fov)); off += 61
    return sorted(ks)
def mat_rot(rx, ry, rz):
    # row-vector: v * RotX(-rx) * RotZ(-rz) * RotY(-ry)
    def RX(a): c, s = math.cos(a), math.sin(a); return [[1,0,0],[0,c,s],[0,-s,c]]
    def RY(a): c, s = math.cos(a), math.sin(a); return [[c,0,-s],[0,1,0],[s,0,c]]
    def RZ(a): c, s = math.cos(a), math.sin(a); return [[c,s,0],[-s,c,0],[0,0,1]]
    def mul(A, B): return [[sum(A[i][k]*B[k][j] for k in range(3)) for j in range(3)] for i in range(3)]
    return mul(mul(RX(-rx), RZ(-rz)), RY(-ry))
def vm(v, M): return tuple(sum(v[k]*M[k][j] for k in range(3)) for j in range(3))
def eye_at(ks, frame):
    prev = max((k for k in ks if k[0] <= frame), key=lambda k: k[0]); nxt = min((k for k in ks if k[0] > frame), key=lambda k: k[0], default=prev)
    t = 0 if nxt[0] == prev[0] else (frame - prev[0]) / (nxt[0] - prev[0])
    L = lambda a, b: a + (b - a) * t
    dist = L(prev[1], nxt[1]); pos = [L(prev[2][i], nxt[2][i]) for i in range(3)]; rot = [L(prev[3][i], nxt[3][i]) for i in range(3)]
    M = mat_rot(*rot); o = vm((0, 0, -abs(dist)), M); f = vm((0, 0, 1), M)
    return tuple(pos[i] + o[i] for i in range(3)), f, pos, L(prev[4], nxt[4])
sys.path.insert(0, '.')
if __name__ == '__main__':
    ks = cam_keys(sys.argv[1])
    print('keys', len(ks), 'last frame', ks[-1][0])
    for t in map(float, sys.argv[2:]):
        e, f, p, fov = eye_at(ks, t * 30)
        print('%.1f eye (%.1f, %.1f, %.1f) fwd (%.2f, %.2f, %.2f) interest (%.1f, %.1f, %.1f) fov %d' % (t, *e, *f, *p, fov))
