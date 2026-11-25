"""ウイニングライブの小物(おばけ・かぼちゃ)の PMX を、形の式から作る。
使い方: python makeprops.py 出力フォルダ
  出力フォルダに ghost.pmx / pumpkin.pmx と、そのテクスチャ(ghost_body.png / pumpkin_skin.png)を書く。
  大きさは MMD の単位(踊り手の背丈がおよそ 20)。おばけは高さ約 7、かぼちゃは直径約 6。正面は -Z。
  光は受けない前提(ステージのモデルと同じ)なので、陰はテクスチャに描き込んである。
  かぼちゃの顔の材質 "glow" は、winningLive の props の glow で明るくしてブルームで光らせる。
PMX の書き出しは Tools/fbx2pmx の pmxfile.py を使う。Pillow が要る。"""
import math, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'fbx2pmx'))
import pmxfile as P
from PIL import Image, ImageDraw


def norm(v):
    l = math.sqrt(sum(c * c for c in v)) or 1.0
    return tuple(c / l for c in v)


class Mesh:
    """材質ごとに面をためて、PmxModel にまとめる。"""

    def __init__(self, name):
        self.model = P.PmxModel(name, name)
        self.model.comment = 'Tools/live/makeprops.py で作った小物(ウイニングライブ用)'
        bone = P.PmxBone('センター', 'center', (0.0, 0.0, 0.0), -1)
        self.model.bones.append(bone)
        frame = P.PmxDisplayFrame('Root', 'Root', special=True)
        frame.elements.append((P.FRAME_ELEMENT_BONE, 0))
        self.model.display_frames.append(frame)
        self.model.display_frames.append(P.PmxDisplayFrame('表情', 'Exp', special=True))
        self.parts = []   # (材質, [面])

    def material(self, name, color, texture=None):
        m = P.PmxMaterial(name, name)
        m.diffuse = (color[0], color[1], color[2], 1.0)
        m.ambient = (0.0, 0.0, 0.0)
        m.flags = P.MATERIAL_DOUBLE_SIDED
        m.edge_size = 0.0
        if texture:
            if texture not in self.model.textures:
                self.model.textures.append(texture)
            m.texture_index = self.model.textures.index(texture)
        faces = []
        self.parts.append((m, faces))
        return faces

    def vertex(self, pos, normal, uv=(0.0, 0.0)):
        self.model.vertices.append(P.PmxVertex(tuple(pos), tuple(normal), tuple(uv)))
        return len(self.model.vertices) - 1

    def finish(self):
        for m, faces in self.parts:
            m.surface_count = len(faces) * 3
            self.model.materials.append(m)
            self.model.faces.extend(faces)
        return self.model


def ellipsoid(mesh, faces, center, radius, rings=8, segs=16):
    """小さな楕円体(目・ほっぺ・口)。"""
    cx, cy, cz = center
    rx, ry, rz = radius
    idx = []
    for i in range(rings + 1):
        phi = math.pi * i / rings
        row = []
        for j in range(segs + 1):
            th = 2 * math.pi * j / segs
            n = (math.sin(phi) * math.cos(th), math.cos(phi), math.sin(phi) * math.sin(th))
            row.append(mesh.vertex((cx + rx * n[0], cy + ry * n[1], cz + rz * n[2]), n, (j / segs, i / rings)))
        idx.append(row)
    for i in range(rings):
        for j in range(segs):
            a, b, c, d = idx[i][j], idx[i][j + 1], idx[i + 1][j], idx[i + 1][j + 1]
            faces.append((a, b, c)); faces.append((b, d, c))


def make_ghost(out):
    """おばけ: 丸い頭からすそが少し広がり、すそは波打つ。黒い目・口、ピンクのほっぺ。"""
    H, R, HEM_R = 7.0, 2.5, 2.9
    head_y = H - R
    segs, head_rings, body_rings = 48, 10, 10
    mesh = Mesh('おばけ')
    body = mesh.material('body', (1.0, 1.0, 1.0), 'ghost_body.png')
    grid = []
    for i in range(head_rings + body_rings + 1):
        row = []
        for j in range(segs + 1):
            th = 2 * math.pi * j / segs
            if i <= head_rings:
                phi = (math.pi / 2) * i / head_rings
                r = R * math.sin(phi)
                y = head_y + R * math.cos(phi)
                n = (math.sin(phi) * math.cos(th), math.cos(phi), math.sin(phi) * math.sin(th))
            else:
                t = (i - head_rings) / body_rings
                hem = 1.0 + 0.55 * math.cos(5 * th)
                y = head_y + (hem - head_y) * t
                r = R + (HEM_R - R) * t * t
                n = norm((math.cos(th), 0.15, math.sin(th)))
            v = i / (head_rings + body_rings)
            row.append(mesh.vertex((r * math.cos(th), y, r * math.sin(th)), n, (j / segs, v)))
        grid.append(row)
    for i in range(len(grid) - 1):
        for j in range(segs):
            a, b, c, d = grid[i][j], grid[i][j + 1], grid[i + 1][j], grid[i + 1][j + 1]
            body.append((a, b, c)); body.append((b, d, c))

    # 顔(正面は -Z)。頭の表面に半分埋める。
    def on_head(x, y, inset):
        z = -math.sqrt(max(0.0, R * R - x * x - (y - head_y) ** 2)) + inset
        return (x, y, z)
    eyes = mesh.material('eye', (0.08, 0.06, 0.12))
    for sx in (-1, 1):
        ellipsoid(mesh, eyes, on_head(0.85 * sx, head_y + 0.15, 0.05), (0.32, 0.5, 0.2))
    mouth = mesh.material('mouth', (0.35, 0.08, 0.15))
    ellipsoid(mesh, mouth, on_head(0.0, head_y - 0.55, -0.02), (0.36, 0.26, 0.15))   # 頭の下の方は体が広がるので、少し前へ出す
    cheek = mesh.material('cheek', (1.0, 0.62, 0.72))
    for sx in (-1, 1):
        ellipsoid(mesh, cheek, on_head(1.45 * sx, head_y - 0.45, 0.06), (0.35, 0.18, 0.12))

    img = Image.new('RGB', (64, 256))
    dr = ImageDraw.Draw(img)
    for y in range(256):
        t = y / 255.0
        # 上は白、下へ行くほど淡い藤色(陰の代わり)
        c = (int(255 - 40 * t ** 1.5), int(255 - 46 * t ** 1.5), int(255 - 18 * t ** 1.5))
        dr.line([(0, y), (63, y)], fill=c)
    img.save(os.path.join(out, 'ghost_body.png'))
    P.write_pmx(mesh.finish(), os.path.join(out, 'ghost.pmx'))


def make_pumpkin(out):
    """かぼちゃ(ジャック・オ・ランタン): 8つの膨らみのある、少しつぶれた球。へたと、光る顔。"""
    R, SY, LOBES = 3.0, 0.75, 8
    segs, rings = 64, 24
    mesh = Mesh('かぼちゃ')

    def surface(th, phi):
        lobe = 0.9 + 0.1 * abs(math.cos(LOBES / 2 * th))
        dimple = 1.0 - 0.18 * math.exp(-((phi) / 0.35) ** 2) - 0.12 * math.exp(-((math.pi - phi) / 0.35) ** 2)
        r = R * lobe
        return (r * math.sin(phi) * math.cos(th), R * SY * math.cos(phi) * dimple + R * SY, r * math.sin(phi) * math.sin(th))

    skin = mesh.material('skin', (1.0, 1.0, 1.0), 'pumpkin_skin.png')
    grid = []
    for i in range(rings + 1):
        phi = math.pi * i / rings
        row = []
        for j in range(segs + 1):
            th = 2 * math.pi * j / segs
            p = surface(th, phi)
            n = norm((p[0], (p[1] - R * SY) / (SY * SY), p[2]))
            row.append(mesh.vertex(p, n, (j / segs, i / rings)))
        grid.append(row)
    for i in range(rings):
        for j in range(segs):
            a, b, c, d = grid[i][j], grid[i][j + 1], grid[i + 1][j], grid[i + 1][j + 1]
            skin.append((a, b, c)); skin.append((b, d, c))

    # へた: 少し傾いた円柱
    stem = mesh.material('stem', (0.33, 0.3, 0.12))
    top = 2 * R * SY - 0.3
    k = 12
    ring_lo, ring_hi = [], []
    for j in range(k + 1):
        th = 2 * math.pi * j / k
        n = (math.cos(th), 0.0, math.sin(th))
        ring_lo.append(mesh.vertex((0.4 * n[0], top, 0.4 * n[2]), n))
        ring_hi.append(mesh.vertex((0.28 * n[0] + 0.25, top + 1.3, 0.28 * n[2]), n))
    for j in range(k):
        stem.append((ring_lo[j], ring_lo[j + 1], ring_hi[j])); stem.append((ring_lo[j + 1], ring_hi[j + 1], ring_hi[j]))
    cap = mesh.vertex((0.25, top + 1.3, 0.0), (0, 1, 0))
    for j in range(k):
        stem.append((ring_hi[j], ring_hi[j + 1], cap))

    # 顔: 正面(-Z)の表面に、少し浮かせて貼る。点は中心からの向きで表面へ写す。
    glow = mesh.material('glow', (1.0, 0.78, 0.25))

    def project(x, y):
        cy = R * SY
        d = norm((x, (y - cy) / SY, -math.sqrt(max(0.01, R * R - x * x - ((y - cy) / SY) ** 2))))
        phi = math.acos(max(-1.0, min(1.0, d[1])))
        th = math.atan2(d[2], d[0])
        p = surface(th, phi)
        return (p[0] * 1.02, cy + (p[1] - cy) * 1.02, p[2] * 1.02)

    def fill(poly):
        """凸な多角形を、重心からの扇で細かく貼る(大きな三角形が表面にもぐらないように辺も分ける)。"""
        pts = []
        for a, b in zip(poly, poly[1:] + poly[:1]):
            for s in range(4):
                t = s / 4
                pts.append((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t))
        cx = sum(p[0] for p in poly) / len(poly); cy = sum(p[1] for p in poly) / len(poly)
        c = mesh.vertex(project(cx, cy), (0, 0, -1))
        idx = [mesh.vertex(project(*p), (0, 0, -1)) for p in pts]
        for i in range(len(idx)):
            glow.append((c, idx[i], idx[(i + 1) % len(idx)]))

    cy = R * SY
    for sx in (-1, 1):
        fill([(0.55 * sx, cy + 0.25), (1.45 * sx, cy + 0.25), (1.0 * sx, cy + 1.1)])   # 目(三角)
    fill([(-0.25, cy - 0.15), (0.25, cy - 0.15), (0.0, cy + 0.3)])                   # 鼻
    # 口: ぎざぎざの上の線と、弧の下の線の間を、縦の帯に分けて貼る
    top_line = [(-1.7, cy - 0.55), (-1.2, cy - 0.75), (-0.8, cy - 0.5), (-0.4, cy - 0.8), (0.0, cy - 0.55),
                (0.4, cy - 0.8), (0.8, cy - 0.5), (1.2, cy - 0.75), (1.7, cy - 0.55)]
    for a, b in zip(top_line, top_line[1:]):
        bot_a = (a[0], cy - 0.75 - 0.55 * math.cos(a[0] / 1.7 * math.pi / 2))
        bot_b = (b[0], cy - 0.75 - 0.55 * math.cos(b[0] / 1.7 * math.pi / 2))
        fill([a, b, bot_b, bot_a])

    img = Image.new('RGB', (256, 128))
    px = img.load()
    for x in range(256):
        u = x / 256.0
        groove = abs(math.cos(LOBES / 2 * 2 * math.pi * u))   # 1: 膨らみの真ん中、0: 溝
        for y in range(128):
            v = y / 127.0
            shade = (0.55 + 0.45 * groove ** 0.5) * (1.0 - 0.45 * v ** 2) * (0.85 + 0.15 * math.sin(v * math.pi))
            px[x, y] = (int(255 * min(1, 1.0 * shade)), int(255 * min(1, 0.48 * shade)), int(255 * min(1, 0.08 * shade)))
    img.save(os.path.join(out, 'pumpkin_skin.png'))
    P.write_pmx(mesh.finish(), os.path.join(out, 'pumpkin.pmx'))


if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else '.'
    os.makedirs(out, exist_ok=True)
    make_ghost(out)
    make_pumpkin(out)
    print('ghost.pmx / pumpkin.pmx ->', out)
