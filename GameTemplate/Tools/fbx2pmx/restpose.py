# -*- coding: utf-8 -*-
"""人型 PMX の基準姿勢(ボーンの初期姿勢)を、MMD の標準の立ち姿へ直す。

配布されているモーション(VMD)やポーズ(VPD)は、どれも「標準の立ち姿」からの回転で
書かれている。ゲームのモデルは、歩きの途中の姿勢で書き出されていることがあり
(片足を前に出し、反対の腕を後ろへ振っている など)、そのままでは左右で同じ回転を
当てても左右で違う形になる。銃を構えるポーズを当てると片手だけ銃から離れる。

ここでは次の形になるよう、ボーンと一緒にメッシュも回して「この形を基準姿勢」として
焼き直す(Blender の「ポーズを基準姿勢に適用」と同じ)。

- 鎖骨(肩): 前後への振れを消して、左右で同じ向きにする
- 腕: 左右で同じ下がり角(元の左右の平均。T スタンスかどうかは mmdize の --arm-angle が決める)、
  前後への振れなし
- ひじ: まっすぐ伸ばす
- 手首: 前腕の延長に手の甲が来る向きで、手のひらを下(腕に垂直な下向き)へ向ける
  ひねりは手捩へ入れるので、手捩1〜3 が前腕へ少しずつ配って、手首だけがねじれない
- 骨盤(下半身): 左右の股関節の高さと前後をそろえる
- 脚: 足・ひざをまっすぐ下へ。足首は元の足の傾き(ヒールの角度)を保ったまま、つま先を正面へ
- 脚を伸ばしたぶん足が床に沈むので、体全体を持ち上げて足の裏を元の床の高さに戻す

頂点の移動は線形ブレンドスキニング(PMX と同じ)。回転付与(腕捩・手捩・足D など)も
姿勢の計算(posing.Pose)が再現するので、ひねり補助ボーンに乗った頂点も正しく回る。
"""

from __future__ import annotations

import math

import mat4
import pmxfile
import posing

# これより小さいずれは直さない(度)。直す必要の無いモデルを余計に動かさない
TOLERANCE_DEGREES = 1.0
# 脚はこれより小さい曲がりを残す(度)。足ＩＫが曲げる向きを決めるため、ひざをわずかに曲げて
# 作られたモデルがある。歩きの途中の姿勢(20〜40 度)だけを直す
LEG_TOLERANCE_DEGREES = 8.0


class RestPoseReport:
    """基準姿勢を直した結果。"""

    def __init__(self):
        # ボーン番号 -> 元の基準姿勢から新しい基準姿勢への回転(グローバル)
        self.corrections = {}
        self.changes = []          # ログに出す説明
        self.lift = 0.0            # 体全体を持ち上げた量

    @property
    def changed(self):
        return bool(self.corrections) or abs(self.lift) > 1e-6


# --------------------------------------------------------------------------
# ベクトルとクォータニオン
# --------------------------------------------------------------------------

def _sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def _add(a, b):
    return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def _scale(a, s):
    return (a[0] * s, a[1] * s, a[2] * s)


def _dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def _cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def _normalize(a):
    length = math.sqrt(_dot(a, a))
    return (0.0, 0.0, 0.0) if length < 1e-12 else _scale(a, 1.0 / length)


def _angle(a, b):
    return math.degrees(math.acos(max(-1.0, min(1.0, _dot(_normalize(a), _normalize(b))))))


def q_between(a, b):
    """向き a を向き b へ回す最小の回転。"""
    a = _normalize(a)
    b = _normalize(b)
    d = _dot(a, b)
    if d > 1.0 - 1e-12:
        return posing.IDENTITY
    if d < -1.0 + 1e-12:
        axis = _cross(a, (1.0, 0.0, 0.0))
        if _dot(axis, axis) < 1e-8:
            axis = _cross(a, (0.0, 1.0, 0.0))
        return posing.q_axis_angle(_normalize(axis), math.pi)
    axis = _cross(a, b)
    return posing.q_norm((axis[0], axis[1], axis[2], 1.0 + d))


def q_frame(from_x, from_y, to_x, to_y):
    """2 本の向き(x, y)の組を、別の組へ重ねる回転。y は x に直交するよう整える。"""
    def basis(x, y):
        x = _normalize(x)
        y = _normalize(_sub(y, _scale(x, _dot(y, x))))
        return x, y, _cross(x, y)

    fx, fy, fz = basis(from_x, from_y)
    tx, ty, tz = basis(to_x, to_y)
    # R = T * F^T (列ベクトル規約の 3x3 を 4x4 にして q_from_matrix へ渡す)
    m = [0.0] * 16
    for r in range(3):
        for c in range(3):
            m[r * 4 + c] = tx[r] * fx[c] + ty[r] * fy[c] + tz[r] * fz[c]
    m[15] = 1.0
    return posing.q_from_matrix(tuple(m))


def q_twist(q, axis):
    """q のうち axis まわりの回転(ひねり)を取り出す。q = ひねり * 残り としたときのひねり。"""
    axis = _normalize(axis)
    projected = _scale(axis, _dot((q[0], q[1], q[2]), axis))
    twist = (projected[0], projected[1], projected[2], q[3])
    length = math.sqrt(sum(c * c for c in twist))
    if length < 1e-9:
        return posing.IDENTITY
    return tuple(c / length for c in twist)


# --------------------------------------------------------------------------
# 手の向きの測り方(ゲーム側の PlayerViewModel と同じ定義)
# --------------------------------------------------------------------------

def hand_frame(positions, side):
    """手の向きを (指の付け根の並び K, 手の向き F, 手のひらの向き N) で返す。

    K: 人差し指の付け根 → 小指の付け根
    F: 手首 → 中指の付け根
    N: 手のひらの向き。F×K の向きのうち、親指がある側(手のひら側)
    positions は {ボーン名: 位置}。必要なボーンが無ければ None。
    """
    names = [side + n for n in ("手首", "人指１", "中指１", "小指１", "親指２")]
    if not all(name in positions for name in names):
        return None
    wrist, index1, middle1, pinky1, thumb = (positions[n] for n in names)
    k = _normalize(_sub(pinky1, index1))
    f = _normalize(_sub(middle1, wrist))
    f = _normalize(_sub(f, _scale(k, _dot(f, k))))
    n = _normalize(_cross(f, k))
    if _dot(_sub(thumb, wrist), n) < 0.0:
        n = _scale(n, -1.0)
    return k, f, n


# --------------------------------------------------------------------------
# 本体
# --------------------------------------------------------------------------

class _Poser:
    """目標のグローバル回転を、親から順にローカル回転へ直して積む。"""

    def __init__(self, model):
        self.model = model
        self.index = {bone.name: i for i, bone in enumerate(model.bones)}
        self.pose = posing.Pose(model)
        self.pose.update()

    def find(self, name):
        return self.index.get(name)

    def position(self, name):
        return self.pose.global_position[self.index[name]]

    def rest(self, name):
        return self.model.bones[self.index[name]].position

    def global_rotation(self, name):
        return self.pose.global_rotation[self.index[name]]

    def set_global(self, name, rotation):
        """name のグローバル回転が rotation になるようローカル回転を決める。"""
        i = self.index[name]
        parent = self.model.bones[i].parent_index
        parent_rotation = self.pose.global_rotation[parent] if parent >= 0 else posing.IDENTITY
        self.pose.rotation[i] = posing.q_norm(posing.q_mul(posing.q_conj(parent_rotation), rotation))
        self.pose.update()

    def rotate_global(self, name, delta):
        """name を、今のグローバル回転の上からさらに delta だけ回す。"""
        self.set_global(name, posing.q_norm(posing.q_mul(delta, self.global_rotation(name))))


def _arm_elevation(poser, side):
    upper = _sub(poser.position(side + "ひじ"), poser.position(side + "腕"))
    return math.degrees(math.asin(max(-1.0, min(1.0, -_normalize(upper)[1]))))


def _straighten_shoulder(poser, side, report):
    if poser.find(side + "肩") is None or poser.find(side + "腕") is None:
        return
    clavicle = _sub(poser.position(side + "腕"), poser.position(side + "肩"))
    target = (clavicle[0], clavicle[1], 0.0)
    if _angle(clavicle, target) < TOLERANCE_DEGREES:
        return
    report.changes.append("%s肩の前後の振れ %.1f 度" % (side, _angle(clavicle, target)))
    poser.rotate_global(side + "肩", q_between(clavicle, target))


def _straighten_arm(poser, side, elevation, report):
    names = [side + n for n in ("腕", "ひじ", "手首")]
    if not all(poser.find(n) is not None for n in names):
        return
    sign = 1.0 if side == "左" else -1.0   # 左腕は +X 側
    radians = math.radians(elevation)
    direction = (sign * math.cos(radians), -math.sin(radians), 0.0)

    upper = _sub(poser.position(side + "ひじ"), poser.position(side + "腕"))
    if _angle(upper, direction) >= TOLERANCE_DEGREES:
        report.changes.append("%s腕 %.1f 度" % (side, _angle(upper, direction)))
        poser.rotate_global(side + "腕", q_between(upper, direction))

    fore = _sub(poser.position(side + "手首"), poser.position(side + "ひじ"))
    if _angle(fore, direction) >= TOLERANCE_DEGREES:
        report.changes.append("%sひじ %.1f 度" % (side, _angle(fore, direction)))
        poser.rotate_global(side + "ひじ", q_between(fore, direction))

    # 手: 前腕の延長へ向け、手のひらを腕に垂直な下向きへ
    model_positions = {bone.name: poser.pose.global_position[i]
                       for i, bone in enumerate(poser.model.bones)}
    frame = hand_frame(model_positions, side)
    if frame is None:
        return
    _k, f, n = frame
    down = (0.0, -1.0, 0.0)
    palm = _normalize(_sub(down, _scale(direction, _dot(down, direction))))
    wrist_delta = q_frame(f, n, direction, palm)
    angle = math.degrees(2.0 * math.acos(min(1.0, abs(wrist_delta[3]))))
    if angle < TOLERANCE_DEGREES:
        return
    report.changes.append("%s手首 %.1f 度" % (side, angle))
    # ひねり(腕の軸まわり)は手捩へ入れ、残りの曲げだけ手首に持たせる
    twist_name = side + "手捩"
    if poser.find(twist_name) is not None:
        twist = q_twist(wrist_delta, direction)
        poser.rotate_global(twist_name, twist)
        rest = posing.q_mul(wrist_delta, posing.q_conj(twist))
        poser.rotate_global(side + "手首", rest)
    else:
        poser.rotate_global(side + "手首", wrist_delta)


def _straighten_leg(poser, side, report):
    names = [side + n for n in ("足", "ひざ", "足首")]
    if not all(poser.find(n) is not None for n in names):
        return
    down = (0.0, -1.0, 0.0)
    ankle_before = poser.global_rotation(side + "足首")
    thigh = _sub(poser.position(side + "ひざ"), poser.position(side + "足"))
    if _angle(thigh, down) >= LEG_TOLERANCE_DEGREES:
        report.changes.append("%s足 %.1f 度" % (side, _angle(thigh, down)))
        poser.rotate_global(side + "足", q_between(thigh, down))
    shin = _sub(poser.position(side + "足首"), poser.position(side + "ひざ"))
    if _angle(shin, down) >= LEG_TOLERANCE_DEGREES:
        report.changes.append("%sひざ %.1f 度" % (side, _angle(shin, down)))
        poser.rotate_global(side + "ひざ", q_between(shin, down))
    # 足首は元の向き(床に着いた足の傾き)へ戻し、つま先だけ正面(-Z)へ向ける
    poser.set_global(side + "足首", ankle_before)
    toe_name = next((side + n for n in ("つま先", "足先EX") if poser.find(side + n) is not None), None)
    if toe_name is None:
        return
    toe = _sub(poser.position(toe_name), poser.position(side + "足首"))
    flat = (toe[0], 0.0, toe[2])
    if _dot(flat, flat) < 1e-8:
        return
    yaw = q_between(flat, (0.0, 0.0, -1.0))
    yaw_angle = math.degrees(2.0 * math.acos(min(1.0, abs(yaw[3]))))
    if yaw_angle >= TOLERANCE_DEGREES:
        report.changes.append("%sつま先の向き %.1f 度" % (side, yaw_angle))
        poser.rotate_global(side + "足首", yaw)


def _level_pelvis(poser, report):
    """歩きの途中の姿勢は骨盤が傾いている。左右の股関節の高さと前後をそろえる。"""
    if poser.find("下半身") is None or poser.find("左足") is None or poser.find("右足") is None:
        return
    across = _sub(poser.position("左足"), poser.position("右足"))
    target = (across[0], 0.0, 0.0)
    if _dot(target, target) < 1e-8 or _angle(across, target) < TOLERANCE_DEGREES:
        return
    report.changes.append("骨盤の傾き %.1f 度" % _angle(across, target))
    poser.rotate_global("下半身", q_between(across, target))


def _ankle_heights(poser):
    return [poser.position(side + "足首")[1] for side in ("左", "右")
            if poser.find(side + "足首") is not None]


def _rigid_rotation_matrix(rotation):
    rx, ry, rz = rotation
    return mat4.multiply_all(mat4.rotation_y(ry), mat4.rotation_x(rx), mat4.rotation_z(rz))


def _rigid_rotation_euler(m):
    """Ry * Rx * Rz(列ベクトル規約)の行列からオイラー角 (x, y, z) を取り出す。"""
    rx = math.asin(max(-1.0, min(1.0, -m[6])))
    if abs(m[6]) < 0.999999:
        ry = math.atan2(m[2], m[10])
        rz = math.atan2(m[4], m[5])
    else:   # ジンバルロック: z を 0 とみなす
        ry = math.atan2(-m[8], m[0])
        rz = 0.0
    return (rx, ry, rz)


def _quat_matrix(q):
    x, y, z, w = q
    return (1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), 0.0,
            2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w), 0.0,
            2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y), 0.0,
            0.0, 0.0, 0.0, 1.0)


def _bake(model, pose, lift, report):
    """pose の形を新しい基準姿勢として書き込む。"""
    bones = model.bones
    lifted = (0.0, lift, 0.0)

    positions, normals = pose.skinned_vertices()
    rotations = []
    for vertex in model.vertices:
        # 頂点ごとの回転(モーフの差分と法線に使う)。重みで混ぜてから正規化する
        q = [0.0, 0.0, 0.0, 0.0]
        reference = pose.global_rotation[vertex.bones[0]]
        for b, w in zip(vertex.bones, vertex.weights):
            r = pose.global_rotation[b]
            if sum(r[k] * reference[k] for k in range(4)) < 0.0:
                r = tuple(-c for c in r)
            for k in range(4):
                q[k] += r[k] * w
        rotations.append(posing.q_norm(tuple(q)))
    for vi, vertex in enumerate(model.vertices):
        vertex.position = _add(positions[vi], lifted)
        vertex.normal = _normalize(normals[vi])
    for morph in model.morphs:
        if morph.morph_type == pmxfile.MORPH_VERTEX:
            morph.offsets = [(index, posing.q_rotate(rotations[index], delta))
                             for index, delta in morph.offsets]

    # 剛体とジョイントは、付いているボーンと一緒に動かす
    old_positions = [bone.position for bone in bones]

    def move(bone_index, position, rotation):
        if bone_index < 0 or bone_index >= len(bones):
            return _add(position, lifted), rotation
        q = pose.global_rotation[bone_index]
        moved = _add(posing.q_rotate(q, _sub(position, old_positions[bone_index])),
                     pose.global_position[bone_index])
        matrix = mat4.multiply(_quat_matrix(q), _rigid_rotation_matrix(rotation))
        return _add(moved, lifted), _rigid_rotation_euler(matrix)

    for body in model.rigid_bodies:
        body.position, body.rotation = move(body.bone_index, body.position, body.rotation)
    for joint in model.joints:
        anchor = model.rigid_bodies[joint.body_a].bone_index \
            if 0 <= joint.body_a < len(model.rigid_bodies) else -1
        joint.position, joint.rotation = move(anchor, joint.position, joint.rotation)

    # ボーン: 位置・接続先の向き・軸制限・ローカル軸
    for i, bone in enumerate(bones):
        q = pose.global_rotation[i]
        is_root = bone.parent_index < 0 and all(abs(c) < 1e-9 for c in old_positions[i])
        bone.position = old_positions[i] if is_root else _add(pose.global_position[i], lifted)
        if not bone.flags & pmxfile.BONE_TAIL_IS_INDEX:
            bone.tail_offset = posing.q_rotate(q, bone.tail_offset)
        if bone.flags & pmxfile.BONE_FIXED_AXIS:
            bone.fixed_axis = _normalize(posing.q_rotate(q, bone.fixed_axis))
        if bone.flags & pmxfile.BONE_LOCAL_AXIS:
            bone.local_axis_x = _normalize(posing.q_rotate(q, bone.local_axis_x))
            bone.local_axis_z = _normalize(posing.q_rotate(q, bone.local_axis_z))

    # 足の IK は新しい足首・つま先へ。IK 親は床(元の高さ)に残す
    index = {bone.name: i for i, bone in enumerate(bones)}
    for side in ("左", "右"):
        ankle = index.get(side + "足首")
        toe = index.get(side + "つま先")
        for name, source in ((side + "足ＩＫ", ankle), (side + "つま先ＩＫ", toe)):
            if name in index and source is not None:
                bones[index[name]].position = bones[source].position
        parent = index.get(side + "足IK親")
        if parent is not None and ankle is not None:
            floor = old_positions[parent][1]
            bones[parent].position = (bones[ankle].position[0], floor, bones[ankle].position[2])

    for i, q in enumerate(pose.global_rotation):
        if posing.q_angle(q, posing.IDENTITY) > math.radians(0.01):
            report.corrections[i] = q


def normalize(model, log=None, arms=True, legs=True):
    """model の基準姿勢を標準の立ち姿へ直す(model を書き換える)。RestPoseReport を返す。

    人型(左右の腕か脚が標準名で揃っている)でなければ何もしない。
    """
    log = log or (lambda message: None)
    report = RestPoseReport()
    poser = _Poser(model)
    has_arms = all(poser.find(s + n) is not None for s in ("左", "右") for n in ("腕", "ひじ", "手首"))
    has_legs = all(poser.find(s + n) is not None for s in ("左", "右") for n in ("足", "ひざ", "足首"))

    ankles_before = _ankle_heights(poser) if legs and has_legs else []

    if arms and has_arms:
        elevation = (_arm_elevation(poser, "左") + _arm_elevation(poser, "右")) * 0.5
        for side in ("左", "右"):
            _straighten_shoulder(poser, side, report)
        for side in ("左", "右"):
            _straighten_arm(poser, side, elevation, report)
        if report.changes:
            report.changes.insert(0, "腕の下がり角を左右 %.1f 度にそろえる" % elevation)
    if legs and has_legs:
        _level_pelvis(poser, report)
        for side in ("左", "右"):
            _straighten_leg(poser, side, report)

    if not report.changes:
        return report

    # 足首は元の傾きのまま下がるだけなので、足の裏も足首と同じだけ沈む。
    # 頂点ではなくボーンで測るのは、骨格だけを変換するモーション変換でも同じ量になるようにするため
    lift = 0.0
    if ankles_before:
        drops = [before - after for before, after in zip(ankles_before, _ankle_heights(poser))]
        lift = max(drops)
    report.lift = lift
    _bake(model, poser.pose, lift, report)
    for change in report.changes:
        log("  基準姿勢: " + change)
    if abs(lift) > 1e-4:
        log("  基準姿勢: 脚を伸ばしたぶん体を %.3f 持ち上げて足の裏を床に戻しました" % lift)
    return report


def main(argv=None):
    import argparse
    import os
    import sys

    parser = argparse.ArgumentParser(
        description="人型 PMX の基準姿勢を MMD の標準の立ち姿(腕は左右対称の A スタンス、脚はまっすぐ)へ直す")
    parser.add_argument("input", help="直す PMX")
    parser.add_argument("-o", "--output", help="出力する PMX (既定: 元の名前_rest.pmx)")
    parser.add_argument("--no-arms", action="store_true", help="腕・手は直さない")
    parser.add_argument("--no-legs", action="store_true", help="脚は直さない")
    args = parser.parse_args(argv)

    model = pmxfile.read_pmx(args.input)
    report = normalize(model, log=print, arms=not args.no_arms, legs=not args.no_legs)
    if not report.changed:
        print("基準姿勢はすでに標準の立ち姿でした(書き出していません)")
        return 0
    output = args.output or os.path.splitext(args.input)[0] + "_rest.pmx"
    size = pmxfile.write_pmx(model, output)
    print("書き出しました: %s (%.1f KB)" % (output, size / 1024.0))
    return 0


if __name__ == "__main__":
    import sys
    sys.exit(main())
