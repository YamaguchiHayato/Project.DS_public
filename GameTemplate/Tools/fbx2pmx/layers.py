# -*- coding: utf-8 -*-
"""重ね着の内側の層が、外側の服を突き抜けて見えるのを防ぐ。

ゲームのモデルには、服の下に体やインナー(ボディスーツなど)が服とほぼ同じ深さで
作り込まれていることがある。エンジンの描画では隠れていても、MMD・PMX の描画や
胸の揺れでわずかに位置がずれると、内側の層が服の上へ顔を出す(襟の柄が途切れて
下の生地が見える、など)。

部品(面でつながった頂点のかたまり)ごとに、各面の法線の向きへ短い線を出し、
別の部品の面がすぐそば(前か後ろ)にあるかを調べる。

- 面の大半が「すぐ前に別の部品がある」部品を内側の層とみなす
  (服の外側の層は、前ではなく後ろに別の部品があることが多いので選ばれない)
- 内側の層の面のうち、外側の面のすぐそばにあるものを描かない(材質から外す)。
  深いところにある面や、外側が無い所の面(服の開いた部分から見える所)は残す
- 小さな部品(まつげ・飾りの切れ端など)は判定しない
"""

from __future__ import annotations

import math
from collections import Counter, defaultdict

NEAR_RATIO = 0.023        # 「すぐそば」とみなす距離(モデルの高さに対する割合)
MIN_FACES = 30            # これより面の少ない部品は判定しない
INNER_RATIO = 0.5         # 面のこの割合以上の前に別の部品があれば内側の層
FRONT_OVER_POKE = 2.0     # 前にある面の数が、突き抜けている面の数のこの倍を超えること
SAME_FACING = 0.4         # 外側の面とこれ以上同じ向き(法線の内積)なら重なった層とみなす
FOLLOW_REACH = 3.0        # 内側の層の頂点が重みを写す外側の頂点を探す距離(「すぐそば」の倍数)
PUSH_MARGIN = 0.15        # 押し込むときに外側の面から内側へ離す距離(「すぐそば」の倍数)
CORNER_REACH = 3.0        # 消す面の角の先に別の部品の面を探す距離(「すぐそば」の倍数)


def _components(model):
    """面ごとの部品番号(頂点を共有してつながった面のかたまり)。"""
    parent = list(range(len(model.vertices)))

    def find(a):
        while parent[a] != a:
            parent[a] = parent[parent[a]]
            a = parent[a]
        return a

    for a, b, c in model.faces:
        parent[find(a)] = find(b)
        parent[find(c)] = find(b)
    return [find(face[0]) for face in model.faces]


def _sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def _cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def _dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


class _Caster:
    """面を格子に振り分けて、法線の向きの線と別の部品の面との交わりを調べる。"""

    def __init__(self, model, components, reach):
        self.model = model
        self.components = components
        self.reach = reach
        self.positions = [vertex.position for vertex in model.vertices]
        self.cell = reach * 2.0
        self.grid = defaultdict(list)
        self.face_normals = []
        for index, face in enumerate(model.faces):
            points = [self.positions[i] for i in face]
            low = [int(math.floor(min(p[k] for p in points) / self.cell)) for k in range(3)]
            high = [int(math.floor(max(p[k] for p in points) / self.cell)) for k in range(3)]
            for x in range(low[0], high[0] + 1):
                for y in range(low[1], high[1] + 1):
                    for z in range(low[2], high[2] + 1):
                        self.grid[(x, y, z)].append(index)
            n = _cross(_sub(points[1], points[0]), _sub(points[2], points[0]))
            length = math.sqrt(_dot(n, n))
            self.face_normals.append(tuple(x / length for x in n) if length > 1e-12 else None)

    def cast(self, origin, normal, own, limit, facing_limit):
        """origin から normal の向き ±limit で最初に交わる、別の部品の面までの符号付き距離。"""
        candidates = set()
        steps = int(math.ceil(limit / self.reach)) * 2
        for step in range(-steps, steps + 1):
            point = tuple(origin[k] + normal[k] * limit * step / steps for k in range(3))
            candidates.update(self.grid.get(
                tuple(int(math.floor(point[k] / self.cell)) for k in range(3)), ()))
        best = None
        for other in candidates:
            if self.components[other] == own:
                continue
            facing = self.face_normals[other]
            if facing is None or abs(_dot(facing, normal)) < facing_limit:
                continue                          # 向きの違う面(別の部品の側面など)は層ではない
            a, b, c = (self.positions[i] for i in self.model.faces[other])
            edge1, edge2 = _sub(b, a), _sub(c, a)
            p = _cross(normal, edge2)
            det = _dot(edge1, p)
            if abs(det) < 1e-12:
                continue
            offset = _sub(origin, a)
            u = _dot(offset, p) / det
            if u < 0.0 or u > 1.0:
                continue
            q = _cross(offset, edge1)
            v = _dot(normal, q) / det
            if v < 0.0 or u + v > 1.0:
                continue
            distance = _dot(edge2, q) / det
            if abs(distance) <= limit and (best is None or abs(distance) < abs(best)):
                best = distance
        return best


def _nearest_hits(model, components, reach):
    """面ごとに、法線の向き ±reach の線と最初に交わる別の部品の面までの符号付き距離。

    正なら法線の前(外側)、負なら後ろ(内側)に別の部品の面がある。無ければ None。
    """
    caster = _Caster(model, components, reach)
    hits = []
    for index, face in enumerate(model.faces):
        points = [caster.positions[i] for i in face]
        center = tuple(sum(p[k] for p in points) / 3.0 for k in range(3))
        normal = [sum(model.vertices[i].normal[k] for i in face) for k in range(3)]
        length = math.sqrt(_dot(normal, normal))
        if length < 1e-9:
            hits.append(None)
            continue
        normal = tuple(n / length for n in normal)
        own = components[index]
        best = caster.cast(center, normal, own, reach, SAME_FACING)
        if best is not None:
            # 面の角の先にも別の部品の面が無いと、消したところが穴になる
            for point in points:
                if caster.cast(tuple(point[k] * 0.9 + center[k] * 0.1 for k in range(3)),
                               normal, own, reach * CORNER_REACH, 0.0) is None:
                    best = None
                    break
        hits.append(best)
    return hits


def _push_inside(model, vertices, reach):
    """内側の層の残った頂点のうち、外側の面より前へ出ているものを外側の面の内側へ押し込む。

    面の角が服の縁からはみ出しているので消せなかった面を、服の下へ収める。
    押し込んだ頂点の数を返す。
    """
    components = _components(model)
    caster = _Caster(model, components, reach)
    owner = {}
    for index, face in enumerate(model.faces):
        for i in face:
            owner.setdefault(i, components[index])
    moved = 0
    margin = reach * PUSH_MARGIN
    for i in vertices:
        vertex = model.vertices[i]
        normal = vertex.normal
        length = math.sqrt(_dot(normal, normal))
        if length < 1e-9 or i not in owner:
            continue
        normal = tuple(n / length for n in normal)
        hit = caster.cast(vertex.position, normal, owner[i], reach, SAME_FACING)
        if hit is not None and hit < margin:      # 外側の面が後ろ(またはすぐ前)にある
            step = hit - margin
            vertex.position = tuple(vertex.position[k] + normal[k] * step for k in range(3))
            moved += 1
    return moved


def find_hidden_faces(model):
    """描かない面の番号の集合と、内側の層とみなした部品の数を返す。"""
    if not model.faces:
        return set(), 0
    heights = [vertex.position[1] for vertex in model.vertices]
    reach = max(max(heights) - min(heights), 1e-6) * NEAR_RATIO
    components = _components(model)
    hits = _nearest_hits(model, components, reach)
    total, front, poke = Counter(), Counter(), Counter()
    for index, hit in enumerate(hits):
        part = components[index]
        total[part] += 1
        if hit is not None:
            if hit > 0.0:
                front[part] += 1
            else:
                poke[part] += 1
    inner = {part for part, count in total.items()
             if count >= MIN_FACES and front[part] >= count * INNER_RATIO
             and front[part] > poke[part] * FRONT_OVER_POKE}
    hidden = {index for index, hit in enumerate(hits)
              if hit is not None and components[index] in inner}
    return hidden, len(inner)


def _inner_vertices(model, hidden):
    """消さずに残る、内側の層の部品の頂点の集合。"""
    components = _components(model)
    parts = {components[n] for n in hidden}
    return {i for n, face in enumerate(model.faces)
            if n not in hidden and components[n] in parts for i in face}


def follow_outer_weights(model, vertices, log=None):
    """内側の層の残った頂点に、すぐ外側にある別の部品の頂点の重みを写す。

    内側の層(胸のボーンに 100% 乗ったインナーなど)と外側の服(上半身・肩に乗った襟など)は
    重みが違うので、体をひねったり胸が揺れたりすると内側だけ別に動いて、服の縁から顔を出す。
    外側と同じ重みにして、ぴったり一緒に動かす。写した頂点の数を返す。
    """
    log = log or (lambda message: None)
    if not vertices:
        return 0
    heights = [vertex.position[1] for vertex in model.vertices]
    reach = max(max(heights) - min(heights), 1e-6) * NEAR_RATIO * FOLLOW_REACH
    parent = list(range(len(model.vertices)))

    def find(a):
        while parent[a] != a:
            parent[a] = parent[parent[a]]
            a = parent[a]
        return a

    for a, b, c in model.faces:
        parent[find(a)] = find(b)
        parent[find(c)] = find(b)
    used = {i for face in model.faces for i in face}
    grid = defaultdict(list)
    for i in used:
        if i in vertices:
            continue
        p = model.vertices[i].position
        grid[tuple(int(math.floor(c / reach)) for c in p)].append(i)
    copied = 0
    for i in vertices:
        p = model.vertices[i].position
        key = tuple(int(math.floor(c / reach)) for c in p)
        best = None
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                for dz in (-1, 0, 1):
                    for j in grid.get((key[0] + dx, key[1] + dy, key[2] + dz), ()):
                        if find(j) == find(i):
                            continue
                        q = model.vertices[j].position
                        d = (p[0] - q[0]) ** 2 + (p[1] - q[1]) ** 2 + (p[2] - q[2]) ** 2
                        if d <= reach * reach and (best is None or d < best[0]):
                            best = (d, j)
        if best is not None:
            source = model.vertices[best[1]]
            model.vertices[i].bones = list(source.bones)
            model.vertices[i].weights = list(source.weights)
            copied += 1
    if copied:
        log("  重ね着: 内側の層の頂点 %d 個を外側の服と同じ重みにしました(一緒に動くように)"
            % copied)
    return copied


def hide_inner_layers(model, log=None):
    """内側の層の、外側の服のすぐそばにある面を材質から外す。

    (外した面の数, 残った内側の層の頂点の集合) を返す。頂点の集合は、物理で胸の重みを
    服へ写した後に follow_outer_weights へ渡す。
    """
    log = log or (lambda message: None)
    hidden, parts = find_hidden_faces(model)
    if not hidden:
        return 0, set()
    inner_vertices = _inner_vertices(model, hidden)
    faces = []
    start = 0
    for material in model.materials:
        count = material.surface_count // 3
        kept = [model.faces[n] for n in range(start, start + count) if n not in hidden]
        start += count
        material.surface_count = len(kept) * 3
        faces.extend(kept)
    model.faces = faces                           # 面の無くなった材質も番号がずれないよう残す
    heights = [vertex.position[1] for vertex in model.vertices]
    pushed = _push_inside(model, inner_vertices,
                          max(max(heights) - min(heights), 1e-6) * NEAR_RATIO)
    log("  重ね着: 服のすぐ下にある内側の層の面 %d 個を描かないようにしました"
        "(部品 %d 個。服を突き抜けて見えないように)" % (len(hidden), parts))
    if pushed:
        log("  重ね着: 服の縁からはみ出す内側の層の頂点 %d 個を服の下へ押し込みました" % pushed)
    return len(hidden), inner_vertices
