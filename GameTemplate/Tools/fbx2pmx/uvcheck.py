# -*- coding: utf-8 -*-
"""材質とテクスチャの取り違え・上下逆を、UV と画像の突き合わせから見つけて直す。

上下逆は UV の継ぎ目の両側の色で見分ける(find_flipped_textures)。取り違えは次のとおり。

1 枚のテクスチャ(アトラス)の中では、ふつう材質ごとの UV は重ならないように並べてある。
ある材質の UV が、同じテクスチャを使う他の材質の UV と大きく重なっているのに、別の
テクスチャではどの材質とも重ならず、しかも絵が描かれている場所に収まるなら、元データの
材質の指定が間違っている(tkm の書き出しで画像の名前がずれた など)とみなして付け替える。

- 同じ UV の複製(左右に同じ部品を置いた材質など)は重なりとして数えない
- 0〜1 の外へはみ出す UV(繰り返し模様)の材質は判定しない
- 描かれているかは、テクスチャの画素が透明でなく、塗りつぶしの余白でもないことで見る
  (Pillow が無いときは、候補が 1 つに絞れる場合だけ付け替える)
"""

from __future__ import annotations

import copy
import os

RESOLUTION = 128          # UV を塗る格子の細かさ
WRONG_OVERLAP = 0.3       # これ以上ほかの材質と重なっていたら取り違えを疑う
FREE_OVERLAP = 0.05       # 付け替え先ではこれ以下しか重ならないこと
TWIN_IOU = 0.9            # これ以上同じ場所を塗る材質は複製とみなす
MIN_CELLS = 8             # 小さすぎる UV の島は判定しない
DRAWN_RATIO = 0.6         # 付け替え先で絵が描かれている割合の下限

SEAM_SIZE = 256           # 継ぎ目の色を比べるときのテクスチャの縮小サイズ
SEAM_GAP = 1.0 / 64.0     # これ以上 UV が離れた同じ位置の頂点を継ぎ目とみなす
SEAM_MIN_PAIRS = 30       # 継ぎ目がこれより少ないテクスチャは上下を判定しない
FLIP_RATIO = 0.6          # 反転したときの色の合い方がこの割合を下回れば上下逆とみなす
SEAM_EPSILON = 4.0        # 色の差の比を求めるときの下駄(無地どうしの 0 / 0 を避ける)


def _islands(model):
    """材質ごとに、頂点を共有してつながった面のかたまり(UV の島)に分ける。

    [(材質番号, [面の番号], 覆うマスの集合 または はみ出すなら None)] を返す。
    """
    result = []
    start = 0
    for k, material in enumerate(model.materials):
        count = material.surface_count // 3
        numbers = list(range(start, start + count))
        start += count
        parent = {}

        def find(a):
            while parent.setdefault(a, a) != a:
                parent[a] = parent[parent[a]]
                a = parent[a]
            return a

        for n in numbers:
            a, b, c = model.faces[n]
            parent[find(a)] = find(b)
            parent[find(c)] = find(b)
        groups = {}
        for n in numbers:
            groups.setdefault(find(model.faces[n][0]), []).append(n)
        for faces in groups.values():
            uvs = [model.vertices[i].uv for n in faces for i in model.faces[n]]
            if any(not (-0.01 <= u <= 1.01 and -0.01 <= v <= 1.01) for u, v in uvs):
                result.append((k, faces, None))
                continue
            covered = set()
            for n in faces:
                points = [(model.vertices[i].uv[0] * RESOLUTION, model.vertices[i].uv[1] * RESOLUTION)
                          for i in model.faces[n]]
                covered.update(_raster(points))
            result.append((k, faces, covered))
    return result


def _raster(points):
    """三角形が中心を含むマスの番号(三角形が小さくて 1 つも無ければ重心のマス)。"""
    (x0, y0), (x1, y1), (x2, y2) = points
    area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
    found = []
    if abs(area) > 1e-12:
        for gy in range(max(int(min(y0, y1, y2)), 0), min(int(max(y0, y1, y2)) + 1, RESOLUTION)):
            for gx in range(max(int(min(x0, x1, x2)), 0), min(int(max(x0, x1, x2)) + 1, RESOLUTION)):
                px, py = gx + 0.5, gy + 0.5
                w1 = ((px - x0) * (y2 - y0) - (x2 - x0) * (py - y0)) / area
                w2 = ((x1 - x0) * (py - y0) - (px - x0) * (y1 - y0)) / area
                if w1 >= 0.0 and w2 >= 0.0 and w1 + w2 <= 1.0:
                    found.append(gy * RESOLUTION + gx)
    if not found:
        cx = min(int((x0 + x1 + x2) / 3.0), RESOLUTION - 1)
        cy = min(int((y0 + y1 + y2) / 3.0), RESOLUTION - 1)
        found.append(max(cy, 0) * RESOLUTION + max(cx, 0))
    return found


def _drawn_cells(path):
    """テクスチャのうち、絵が描かれているマスの集合。読めなければ None。"""
    try:
        from PIL import Image
    except ImportError:
        return None
    try:
        image = Image.open(path).convert("RGBA").resize((RESOLUTION * 2, RESOLUTION * 2))
    except Exception:
        return None
    pixels = image.load()
    drawn = set()
    size = RESOLUTION * 2
    for gy in range(RESOLUTION):
        for gx in range(RESOLUTION):
            block = [pixels[gx * 2 + dx, gy * 2 + dy] for dx in (0, 1) for dy in (0, 1)]
            if min(p[3] for p in block) < 128:
                continue
            # 周りと同じ色の平らな余白は「描かれていない」とみなす
            around = [pixels[min(max(gx * 2 + dx, 0), size - 1), min(max(gy * 2 + dy, 0), size - 1)]
                      for dx in (-2, 0, 2, 3) for dy in (-2, 0, 2, 3)]
            spread = max(max(p[k] for p in around) - min(p[k] for p in around) for k in range(3))
            if spread > 6:
                drawn.add(gy * RESOLUTION + gx)
    return drawn


def find_swaps(model, base_dir, locked=()):
    """付け替える UV の島の [(材質番号, [面の番号], 新しいテクスチャ番号, 元の重なり)]。

    元データで別々だった材質が 1 つにまとめられている(tkm の書き出しなど)こともあるので、
    材質ごとではなく UV の島ごとに判定する。
    """
    islands = _islands(model)
    drawn_cache = {}

    def drawn(texture):
        if texture not in drawn_cache:
            path = os.path.join(base_dir, model.textures[texture].replace("\\", os.sep))
            drawn_cache[texture] = _drawn_cells(path)
        return drawn_cache[texture]

    by_texture = {}
    tiled = set()                                 # 繰り返し模様の画像(はみ出す UV だけが使う)
    for index, (k, _faces, cells) in enumerate(islands):
        texture = model.materials[k].texture_index
        if id(model.materials[k]) in locked:
            continue                              # 割り当て表で決めた部品は重なりにも数えない
        if cells:
            by_texture.setdefault(texture, []).append(index)
        else:
            tiled.add(texture)
    tiled -= set(by_texture)
    swaps = []
    for index, (k, faces, mine) in enumerate(islands):
        current = model.materials[k].texture_index
        if mine is None or len(mine) < MIN_CELLS or current < 0 \
                or id(model.materials[k]) in locked:   # 割り当て表で指定した材質は動かさない
            continue
        overlap = {}
        for texture, members in by_texture.items():
            others = set()
            for j in members:
                other = islands[j][2]
                if j == index or len(mine & other) / len(mine | other) > TWIN_IOU:
                    continue                      # 自分自身と、同じ UV の複製は数えない
                others |= other
            overlap[texture] = len(mine & others) / len(mine)
        for texture in range(len(model.textures)):
            overlap.setdefault(texture, 0.0)
        if overlap.get(current, 0.0) < WRONG_OVERLAP:
            continue
        candidates = [t for t in overlap
                      if t != current and t not in tiled and overlap[t] <= FREE_OVERLAP]
        scored = []
        for texture in candidates:
            area = drawn(texture)
            if area is not None:
                scored.append((len(mine & area) / len(mine), texture))
        if scored:
            ratio, best = max(scored)
            if ratio < DRAWN_RATIO:
                continue
        elif len(candidates) == 1:
            best = candidates[0]
        else:
            continue
        swaps.append((k, faces, best, overlap[current]))
    return swaps


def _texture_rgb(path, size):
    """色の比較用に、縮小して少しぼかしたテクスチャの画素。読めなければ None。"""
    try:
        from PIL import Image, ImageFilter
    except ImportError:
        return None
    try:
        image = Image.open(path).convert("RGB").resize((size, size))
    except Exception:
        return None
    return image.filter(ImageFilter.BoxBlur(1)).load()


def _seam_pairs(model):
    """テクスチャごとの、UV の継ぎ目をはさむ頂点の UV の組 {テクスチャ番号: [(uv, uv)]}。

    同じ位置にあるのに UV が違う頂点(展開の切れ目)は、正しい向きで貼れば両側が
    同じ色になる。2 つ以上のテクスチャで使われる頂点は数えない。
    """
    textures = {}
    start = 0
    for material in model.materials:
        count = material.surface_count // 3
        for face in model.faces[start:start + count]:
            for i in face:
                textures.setdefault(i, set()).add(material.texture_index)
        start += count
    if not model.vertices:
        return {}
    ys = [v.position[1] for v in model.vertices]
    step = max(max(ys) - min(ys), 1e-6) * 1e-4
    groups = {}
    for i, used in textures.items():
        if len(used) != 1:
            continue
        texture = next(iter(used))
        if texture < 0:
            continue
        p = model.vertices[i].position
        key = (texture, round(p[0] / step), round(p[1] / step), round(p[2] / step))
        groups.setdefault(key, []).append(i)
    pairs = {}
    for key, members in groups.items():
        for a in range(len(members)):
            for b in range(a + 1, len(members)):
                ua = model.vertices[members[a]].uv
                ub = model.vertices[members[b]].uv
                if abs(ua[0] - ub[0]) + abs(ua[1] - ub[1]) > SEAM_GAP:
                    pairs.setdefault(key[0], []).append((ua, ub))
    return pairs


def find_flipped_textures(model, base_dir):
    """上下を逆にして貼ったほうが合うテクスチャの [(番号, そのままの誤差, 反転の誤差)]。

    配布モデルやゲームの画像には、UV の原点の決まりと逆向きに保存されたもの
    (TGA → DDS の変換で上下が入れ替わった など)がある。UV の継ぎ目の両側の色の差を、
    そのままと上下反転とで比べ、反転のほうがはっきり小さければ逆向きとみなす。
    """
    found = []
    for texture, pairs in sorted(_seam_pairs(model).items()):
        if len(pairs) < SEAM_MIN_PAIRS:
            continue
        path = os.path.join(base_dir, model.textures[texture].replace("\\", os.sep))
        pixels = _texture_rgb(path, SEAM_SIZE)
        if pixels is None:
            continue

        def color(u, v):
            return pixels[int(u % 1.0 * SEAM_SIZE) % SEAM_SIZE, int(v % 1.0 * SEAM_SIZE) % SEAM_SIZE]

        def score(flip):
            """(継ぎ目の色の差, 無関係な点どうしの色の差 に対する比)。

            無地の場所(黒い余白など)に落ちる向きは差が 0 でも偶然の一致なので、
            継ぎ目の相手を別の継ぎ目の点に入れ替えたときの差で割って比べる。
            """
            ca = [color(a[0], 1.0 - a[1] if flip else a[1]) for a, _b in pairs]
            cb = [color(b[0], 1.0 - b[1] if flip else b[1]) for _a, b in pairs]
            half = len(pairs) // 2

            def diff(x, y):
                return abs(x[0] - y[0]) + abs(x[1] - y[1]) + abs(x[2] - y[2])

            seam = sum(diff(x, y) for x, y in zip(ca, cb)) / len(pairs)
            chance = sum(diff(ca[i], cb[(i + half) % len(pairs)])
                         for i in range(len(pairs))) / len(pairs)
            return seam, (seam + SEAM_EPSILON) / (chance + SEAM_EPSILON)

        keep, keep_ratio = score(False)
        flipped, flipped_ratio = score(True)
        if flipped_ratio < keep_ratio * FLIP_RATIO and flipped < keep:
            found.append((texture, keep, flipped))
    return found


def fix_flipped_textures(model, base_dir, log=None):
    """上下逆に保存されたテクスチャを使う材質の UV を上下反転する。

    ほかのテクスチャの材質と共有している頂点があるテクスチャは、反転するとそちらが
    崩れるので直さずに知らせる。直したテクスチャのパスの一覧を返す。
    """
    log = log or (lambda message: None)
    found = find_flipped_textures(model, base_dir)
    if not found:
        return []
    owners = {}
    start = 0
    for material in model.materials:
        count = material.surface_count // 3
        for face in model.faces[start:start + count]:
            for i in face:
                owners.setdefault(i, set()).add(material.texture_index)
        start += count
    fixed = []
    for texture, keep, flipped in found:
        mine = [i for i, used in owners.items() if texture in used]
        if any(len(owners[i]) > 1 for i in mine):
            log("  [警告] テクスチャ %s は上下逆に見えますが、ほかの画像の材質と頂点を共有して"
                "いるため直しませんでした" % model.textures[texture])
            continue
        for i in mine:
            u, v = model.vertices[i].uv
            model.vertices[i].uv = (u, 1.0 - v)
        fixed.append(model.textures[texture])
        log("  テクスチャの上下を直しました: %s(UV の継ぎ目の色の差 %.0f → %.0f)"
            % (model.textures[texture], keep, flipped))
    return fixed


def fix_swapped_textures(model, base_dir, log=None, locked=()):
    """取り違えた UV の島のテクスチャを付け替える。

    材質の面がすべて同じテクスチャへ移るなら材質のテクスチャを差し替え、一部だけなら
    その面を新しい材質(元の材質の写し)へ分けて、元の材質のすぐ後ろに置く。
    付け替えた [(材質名, 元のパス, 新しいパス, 面の数)] を返す。
    """
    log = log or (lambda message: None)
    swaps = find_swaps(model, base_dir, locked)
    if not swaps:
        return []
    moves = {}                                    # 材質番号 -> {新しいテクスチャ: [面]}
    for k, faces, texture, overlap in swaps:
        moves.setdefault(k, {}).setdefault(texture, []).extend(faces)
    fixed = []
    new_faces = []
    new_materials = []
    start = 0
    for k, material in enumerate(model.materials):
        count = material.surface_count // 3
        numbers = list(range(start, start + count))
        start += count
        targets = moves.get(k, {})
        moved = {n for faces in targets.values() for n in faces}
        old_path = model.textures[material.texture_index]
        if len(targets) == 1 and len(moved) == count:
            texture = next(iter(targets))
            material.texture_index = texture
            new_materials.append(material)
            new_faces.extend(model.faces[n] for n in numbers)
            fixed.append((material.name, old_path, model.textures[texture], count))
            continue
        keep = [n for n in numbers if n not in moved]
        material.surface_count = len(keep) * 3
        new_materials.append(material)
        new_faces.extend(model.faces[n] for n in keep)
        for texture, faces in sorted(targets.items()):
            split = copy.copy(material)
            split.name = "%s_%s" % (material.name, os.path.splitext(
                os.path.basename(model.textures[texture]))[0])
            split.texture_index = texture
            split.surface_count = len(faces) * 3
            new_materials.append(split)
            new_faces.extend(model.faces[n] for n in sorted(faces))
            fixed.append((split.name, old_path, model.textures[texture], len(faces)))
    model.materials = new_materials
    model.faces = new_faces
    totals = {}                                   # 同じ付け替えは 1 行にまとめて知らせる
    for name, old_path, new_path, count in fixed:
        key = (name, old_path, new_path)
        totals[key] = totals.get(key, 0) + count
    for (name, old_path, new_path), count in totals.items():
        log("  テクスチャの取り違えを直しました: 材質「%s」(%d 面) %s → %s"
            "(UV がほかの部品と重なっていたため)" % (name, count, old_path, new_path))
    return fixed


def _uv_contains(triangle, point):
    (x0, y0), (x1, y1), (x2, y2) = triangle
    area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
    if abs(area) < 1e-12:
        return False
    w1 = ((point[0] - x0) * (y2 - y0) - (x2 - x0) * (point[1] - y0)) / area
    w2 = ((x1 - x0) * (point[1] - y0) - (point[0] - x0) * (y1 - y0)) / area
    return w1 >= 0.0 and w2 >= 0.0 and w1 + w2 <= 1.0


def retexture_islands(model, material_name, point, texture):
    """材質 material_name の UV の島のうち、UV の点 point を含むものを texture の材質へ分ける。

    元データで 1 つの材質にまとめられた部品の一部だけ画像を変えたいとき用
    (割り当て表の「材質名@U,V」)。分けた材質の一覧を返す。
    """
    split = []
    targets = {}
    for k, faces, _cells in _islands(model):
        if model.materials[k].name != material_name:
            continue
        for n in faces:
            uvs = [model.vertices[i].uv for i in model.faces[n]]
            if _uv_contains(uvs, point):
                targets.setdefault(k, set()).update(faces)
                break
    if not targets:
        return split
    new_materials, new_faces = [], []
    start = 0
    for k, material in enumerate(model.materials):
        count = material.surface_count // 3
        numbers = range(start, start + count)
        start += count
        moved = targets.get(k, set())
        keep = [model.faces[n] for n in numbers if n not in moved]
        material.surface_count = len(keep) * 3
        new_materials.append(material)
        new_faces.extend(keep)
        if moved:
            part = copy.copy(material)
            part.texture_index = texture
            part.surface_count = len(moved) * 3
            new_materials.append(part)
            new_faces.extend(model.faces[n] for n in sorted(moved))
            split.append(part)
    model.materials = new_materials
    model.faces = new_faces
    return split


def _material_key(material):
    """見た目が同じ材質を見分けるための値(名前と面の数以外)。"""
    return (material.diffuse, material.specular, material.specular_power, material.ambient,
            material.flags, material.edge_color, material.edge_size, material.texture_index,
            material.sphere_index, material.sphere_mode, material.toon_shared,
            material.toon_index)


def merge_duplicate_materials(model, by_name=True):
    """名前と設定がまったく同じ材質を、最初に出てくる材質へまとめる。

    tkm はメッシュごとに材質を持つので、同じ画像・同じ設定の材質がいくつも並ぶ
    (取り違えを直すとさらに増える)。描画の結果は変わらないので 1 つにまとめ、
    PMXEditor で探しやすくする。by_name=False なら名前が違っても設定が同じならまとめる。
    まとめて減った材質の数を返す。
    """
    groups = {}
    order = []
    start = 0
    for material in model.materials:
        count = material.surface_count // 3
        faces = model.faces[start:start + count]
        start += count
        key = (material.name if by_name else None,) + _material_key(material)
        if key not in groups:
            groups[key] = (material, [])
            order.append(key)
        groups[key][1].extend(faces)
        first = groups[key][0]
        if material.memo and material is not first and material.memo not in first.memo.split(" / "):
            first.memo = (first.memo + " / " + material.memo) if first.memo else material.memo
    order = [key for key in order if groups[key][1]] or order   # 面の無い材質は捨てる
    removed = len(model.materials) - len(order)
    if not removed:
        return 0
    model.materials = []
    model.faces = []
    for key in order:
        material, faces = groups[key]
        material.surface_count = len(faces) * 3
        model.materials.append(material)
        model.faces.extend(faces)
    return removed


def fix_textures(model, base_dir, log=None, rename_by_texture=False, locked=()):
    """テクスチャの上下・取り違えを直し、同じ材質をまとめる(変換の最後に 1 回呼ぶ)。

    rename_by_texture=True(tkm のように材質名が画像の名前のとき)は、付け替え後の
    画像の名前を材質名にして、同じ画像の材質を 1 つにまとめる。
    """
    log = log or (lambda message: None)
    fix_flipped_textures(model, base_dir, log)
    fix_swapped_textures(model, base_dir, log, locked)
    if rename_by_texture:
        for material in model.materials:
            if 0 <= material.texture_index < len(model.textures):
                stem = os.path.splitext(os.path.basename(
                    model.textures[material.texture_index].replace("\\", "/")))[0]
                material.name = material.name_en = stem
    before = len(model.materials)
    removed = merge_duplicate_materials(model)
    if removed:
        log("  同じ設定の材質をまとめました: %d → %d 個" % (before, len(model.materials)))
    used = set()                                  # 設定が違って残った同名の材質は番号で見分ける
    for material in model.materials:
        name = material.name
        number = 2
        while material.name in used:
            material.name = "%s%d" % (name, number)
            number += 1
        used.add(material.name)
