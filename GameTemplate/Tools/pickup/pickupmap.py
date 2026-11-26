"""
@file   pickupmap.py
@brief  物資の配置表(TSV)を、ステージを真上から見た地図に描く。
@details ゲームと同じ決まりで「置けるか」を試し打ちして、区画ごとの置ける割合も出す。
         配置表を書き換えたら、ゲームを起動する前にこれで区画の位置を確かめる。

使い方(GameTemplate/Tools/pickup で):
    python pickupmap.py
    python pickupmap.py --tsv ../../Game/Assets/data/pickupSpawn_stage1.tsv --out stage1_map.png

必要なもの: Python 3.8 以降、numpy、Pillow(pip install numpy pillow)。
"""
import argparse
import math
import os
import random
import struct

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.normpath(os.path.join(HERE, '..', '..', 'Game'))

# Stage.cpp と同じ値。ステージを差し替えたらここも合わせる。
STAGE_DIR = os.path.join(GAME, 'Assets', 'modelData', 'stage', 'FirstStage')
STAGE_COLLISION_FILES = ['FirstStageCollision.tkm', 'Ground.tkm']
STAGE_SCALE = 150.0

# PickupSpawner.cpp と同じ値。
FLOOR_RAY_UP = 600.0
FLOOR_RAY_DOWN = 600.0
FLOOR_MAX_ABOVE = 80.0

# 目印。
PLAYER_STARTS = [('InGame start', 0.0, 0.0, -22), ('Range start', 0.0, -600.0, 8)]  # 名前・x・z・文字を置く縦のずれ。


def read_tkm(path):
    """tkm を読み、メッシュパーツごとに (頂点座標, 三角形の頂点番号) を返す。TkmFile.cpp と同じ並び。"""
    with open(path, 'rb') as f:
        _version, _flat, num_parts = struct.unpack('<BBH', f.read(4))
        parts = []
        for _ in range(num_parts):
            num_material, num_vertex, index_size = struct.unpack('<IIB3x', f.read(12))
            for _m in range(num_material):
                for _t in range(5):  # アルベド・法線・スペキュラ・リフレクション・屈折のファイル名。
                    (length,) = struct.unpack('<I', f.read(4))
                    if length > 0:
                        f.read(length + 1)
            vertex_size = 4 * 12 + 2 * 4
            raw = f.read(vertex_size * num_vertex)
            dtype = np.dtype([('pos', '<f4', 3), ('rest', 'V', vertex_size - 12)])
            vertices = np.frombuffer(raw, dtype=dtype)['pos'].copy()
            index_list = []
            for _m in range(num_material):
                (num_polygon,) = struct.unpack('<I', f.read(4))
                index_type = '<u2' if index_size == 2 else '<u4'
                indices = np.frombuffer(f.read(num_polygon * 3 * index_size), dtype=index_type).astype(np.int64) - 1
                index_list.append(indices.reshape(-1, 3))
            parts.append((vertices, np.concatenate(index_list) if index_list else np.zeros((0, 3), np.int64)))
        return parts


def to_world(vertices):
    """Z-up のモデルをゲームの座標(Y-up)へ。Model::CalcWorldMatrix の X軸 -90度回転と拡大。"""
    return np.stack([vertices[:, 0], vertices[:, 2], -vertices[:, 1]], 1) * STAGE_SCALE


def load_stage():
    """ステージの当たり判定の三角形と、パーツごとの箱(地図に描く用)を返す。"""
    triangles = []
    boxes = []
    for name in STAGE_COLLISION_FILES:
        for vertices, indices in read_tkm(os.path.join(STAGE_DIR, name)):
            world = to_world(vertices)
            triangles.append(world[indices])
            if name != 'Ground.tkm':
                boxes.append((world.min(0), world.max(0)))
    return np.concatenate(triangles), boxes


def surface_heights(triangles, x, z):
    """真上から見て (x, z) に重なる面の高さを全部返す。"""
    a, b, c = triangles[:, 0], triangles[:, 1], triangles[:, 2]
    v0 = c[:, [0, 2]] - a[:, [0, 2]]
    v1 = b[:, [0, 2]] - a[:, [0, 2]]
    v2 = np.array([x, z]) - a[:, [0, 2]]
    d00 = (v0 * v0).sum(1)
    d01 = (v0 * v1).sum(1)
    d11 = (v1 * v1).sum(1)
    d20 = (v2 * v0).sum(1)
    d21 = (v2 * v1).sum(1)
    den = d00 * d11 - d01 * d01
    ok = np.abs(den) > 1e-6
    safe = np.where(ok, den, 1.0)
    u = np.where(ok, (d11 * d20 - d01 * d21) / safe, -1.0)
    v = np.where(ok, (d00 * d21 - d01 * d20) / safe, -1.0)
    inside = ok & (u >= -1e-6) & (v >= -1e-6) & (u + v <= 1 + 1e-6)
    y = a[:, 1] + u * (c[:, 1] - a[:, 1]) + v * (b[:, 1] - a[:, 1])
    return y[inside]


def can_place(triangles, x, y, z):
    """PickupSpawner::FindFloorPosition と同じ決まり。床があり、その上に何も無ければ置ける。"""
    heights = surface_heights(triangles, x, z)
    heights = heights[(heights < y + FLOOR_RAY_UP) & (heights > y - FLOOR_RAY_DOWN)]
    return len(heights) > 0 and heights.max() - y <= FLOOR_MAX_ABOVE


def read_tsv(path):
    """配置表を読む。# の行と空行は読み飛ばし、最初の行を列名にする(TSVTable と同じ)。"""
    rows = []
    header = None
    with open(path, encoding='utf-8-sig') as f:
        for line_no, line in enumerate(f, 1):
            if not line.strip() or line.lstrip().startswith('#'):
                continue
            cells = [cell.strip() for cell in line.rstrip('\r\n').split('\t')]
            if header is None:
                header = cells
                continue
            row = dict(zip(header, cells))
            row['_line'] = line_no
            rows.append(row)
    return rows


def number(row, key, default):
    try:
        return float(row.get(key, '') or default)
    except ValueError:
        return default


def scatter(row):
    """PickupSpawner::MakeScatteredPosition と同じ散らし方。"""
    x, z = number(row, 'x', 0.0), number(row, 'z', 0.0)
    width, depth, radius = number(row, 'width', 0.0), number(row, 'depth', 0.0), number(row, 'radius', 0.0)
    if width > 0 and depth > 0:
        return x + (random.random() - 0.5) * width, z + (random.random() - 0.5) * depth
    if radius > 0:
        angle = random.random() * math.tau
        length = math.sqrt(random.random()) * radius
        return x + math.cos(angle) * length, z + math.sin(angle) * length
    return x, z


def main():
    parser = argparse.ArgumentParser(description='物資の配置表をステージの地図に描く。')
    parser.add_argument('--tsv', default=os.path.join(GAME, 'Assets', 'data', 'pickupSpawn_stage1.tsv'))
    parser.add_argument('--out', default=os.path.join(HERE, 'stage1_map.png'))
    parser.add_argument('--samples', type=int, default=300, help='区画ごとの試し打ちの数。')
    parser.add_argument('--scale', type=float, default=0.03, help='1cm あたりの画素数。')
    args = parser.parse_args()

    random.seed(1)
    triangles, boxes = load_stage()
    rows = read_tsv(args.tsv)

    # 地図は横を z(左が開始側の +z)、縦を x にする。ステージが細長いので横向きの方が見やすい。
    mins = np.min([b[0] for b in boxes], 0)
    maxs = np.max([b[1] for b in boxes], 0)
    margin = 60
    z_left, z_right = maxs[2] + 500, mins[2] - 500
    x_top, x_bottom = maxs[0] + 500, mins[0] - 500
    width = int((z_left - z_right) * args.scale) + margin * 2
    height = int((x_top - x_bottom) * args.scale) + margin * 2

    def to_pixel(x, z):
        return margin + (z_left - z) * args.scale, margin + (x_top - x) * args.scale

    image = Image.new('RGB', (width, height), 'white')
    draw = ImageDraw.Draw(image)

    # 1000cm ごとの目盛り。
    for z in range(int(z_right // 1000) * 1000, int(z_left) + 1, 1000):
        px, _ = to_pixel(0, z)
        draw.line([(px, margin), (px, height - margin)], fill=(235, 235, 235))
        if z % 5000 == 0:
            draw.text((px + 2, height - margin + 4), 'z=%d' % z, fill=(90, 90, 90))
    for x in (-3000, 0, 3000):
        _, py = to_pixel(x, 0)
        draw.text((4, py - 5), 'x=%d' % x, fill=(90, 90, 90))

    # 当たり判定の箱。高い壁は灰色、低いもの(コンテナ・仕切り)は茶色。
    for box_min, box_max in boxes:
        color = (130, 130, 130) if box_max[1] > 1000 else (205, 150, 80)
        p0 = to_pixel(box_max[0], box_max[2])
        p1 = to_pixel(box_min[0], box_min[2])
        draw.rectangle([min(p0[0], p1[0]), min(p0[1], p1[1]), max(p0[0], p1[0]), max(p0[1], p1[1])], fill=color)

    # 区画を描き、試し打ちする。
    print('%-4s %-6s %-60s %8s %6s' % ('No', 'line', 'candidates', 'expected', 'place'))
    for no, row in enumerate(rows, 1):
        y = number(row, 'y', 0.0)
        chance = number(row, 'chance', 1.0)
        count = number(row, 'count', 1.0)
        x, z = number(row, 'x', 0.0), number(row, 'z', 0.0)
        w, d, r = number(row, 'width', 0.0), number(row, 'depth', 0.0), number(row, 'radius', 0.0)

        if w > 0 and d > 0:
            p0, p1 = to_pixel(x + w / 2, z + d / 2), to_pixel(x - w / 2, z - d / 2)
            draw.rectangle([p0, p1], outline=(0, 70, 220), width=2)
        elif r > 0:
            cx, cy = to_pixel(x, z)
            pr = r * args.scale
            draw.ellipse([cx - pr, cy - pr, cx + pr, cy + pr], outline=(0, 70, 220), width=2)

        samples = args.samples if (w > 0 and d > 0) or r > 0 else 1
        placed = 0
        for _ in range(samples):
            sx, sz = scatter(row)
            ok = can_place(triangles, sx, y, sz)
            placed += ok
            draw.point(to_pixel(sx, sz), fill=(0, 150, 0) if ok else (230, 0, 0))

        lx, ly = to_pixel(x, z)
        draw.text((lx - 4, ly - 6), str(no), fill=(0, 40, 160))
        print('%-4d %-6d %-60s %8.1f %5.0f%%' % (no, row['_line'], row.get('candidates', '')[:60],
                                                 chance * count, 100.0 * placed / samples))

    for label, x, z, label_offset in PLAYER_STARTS:
        px, py = to_pixel(x, z)
        draw.ellipse([px - 4, py - 4, px + 4, py + 4], fill=(200, 0, 160))
        draw.text((px - 20, py + label_offset), label, fill=(200, 0, 160))

    image.save(args.out)
    # コンソールの文字コードに左右されないよう、表示は英語だけにする。
    print('expected = chance x count (average number per game). place = rate of samples that hit a usable floor.')
    print('total expected: %.1f' % sum(number(r, 'chance', 1.0) * number(r, 'count', 1.0) for r in rows))
    print('saved:', args.out)


if __name__ == '__main__':
    main()
