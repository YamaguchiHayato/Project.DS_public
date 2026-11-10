# -*- coding: utf-8 -*-
"""MMD のポーズ(VPD)で一人称の腕に銃を持たせ、ゲームと同じ計算で見え方を確かめるツール。

ゲーム(PlayerViewModel)は、MMD モデルの腕を画面手前に置き、
  1. 配布されている射撃ポーズの VPD を当てて、体・腕・指の形を決める
  2. 銃は画面の決まった場所(腰だめ / 覗き込み)に置き、揺れ・反動・リロードで動かす
  3. 右手を銃のグリップへ、左手をハンドガード(拳銃なら右手の上)へ IK で吸着させる。
     手首の向きは「VPD で銃を正面へ構えたときの向き」を銃と一緒に回したもの。
     肘の張り方も VPD の肘の向きを使う
銃が揺れても、覗き込んでも、リロードで傾いても、手は VPD の握り方のまま銃から離れない。

このツールはゲームと同じ式で一人称の画面を画像にし、腕だけの PMX を書き出す。

- 持ち方(Rifle / Pistol / Smg / Dual)と使う VPD: Game/Assets/data/player.json の "viewModel"
- 銃ごとの握る場所・照準・マガジン:            Game/Assets/data/weapon.json の "view…"

    python gunpose.py player.pmx --write                 # 腕だけの PMX を書き出す
    python gunpose.py player.pmx --render AssaultRifle   # 一人称の画像(腰だめ / 覗き込み)
    python gunpose.py player.pmx --render all --reload 0.2
    python gunpose.py player.pmx --render AK47 --ads 0 --sprint 1

座標の約束(ゲームと同じ):
- カメラ空間はゲーム単位(cm)。右 +X・上 +Y・前 +Z
- 銃の空間も同じ向き(銃口 +Z)。原点は銃モデルの外接箱の中心、大きさは weapon.json の handLength
- モデル空間は PMX のまま(MMD 単位・正面 -Z)。VPD を当てた目の位置をカメラに合わせ、
  Y 軸まわりに 180 度回して倍率を掛ける(モデルの正面がカメラの前)
"""

from __future__ import annotations

import argparse
import json
import math
import os
import re
import sys
import types

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import pmxfile    # noqa: E402
import posing     # noqa: E402
import restpose   # noqa: E402
import vpdfile    # noqa: E402

TOOL_DIR = os.path.dirname(os.path.abspath(__file__))
GAME_DIR = os.path.normpath(os.path.join(TOOL_DIR, "..", "..", "Game"))

FINGERS = ("人指", "中指", "薬指", "小指")
HAND_BONES = tuple("親指" + d for d in "０１２") + tuple(f + d for f in FINGERS for d in "１２３")

DEFAULT_FOV = 60.0          # 縦の画角(度)。graphicSetting.tsv の fov と同じ
DEFAULT_EYE_HEIGHT = 160.0  # player.json の eyeHeight


# --------------------------------------------------------------------------
# コメント付き JSON
# --------------------------------------------------------------------------

def load_json_with_comments(path):
    """// と /* */ のコメントを読み飛ばして JSON を読む(ゲームの ParameterFile と同じ扱い)。"""
    with open(path, encoding="utf-8-sig") as stream:
        text = stream.read()
    out = []
    i = 0
    in_string = False
    while i < len(text):
        c = text[i]
        if in_string:
            out.append(c)
            if c == "\\" and i + 1 < len(text):
                out.append(text[i + 1])
                i += 2
                continue
            if c == '"':
                in_string = False
            i += 1
            continue
        if c == '"':
            in_string = True
            out.append(c)
            i += 1
        elif text.startswith("//", i):
            end = text.find("\n", i)
            i = len(text) if end < 0 else end
        elif text.startswith("/*", i):
            end = text.find("*/", i + 2)
            i = len(text) if end < 0 else end + 2
        else:
            out.append(c)
            i += 1
    cleaned = re.sub(r",(\s*[}\]])", r"\1", "".join(out))   # 末尾のカンマを許す
    return json.loads(cleaned)


# --------------------------------------------------------------------------
# ベクトル・クォータニオン(posing と同じ規約: Hamilton 積、v' = q v q*)
# --------------------------------------------------------------------------

_sub = restpose._sub
_add = restpose._add
_scale = restpose._scale
_dot = restpose._dot
_cross = restpose._cross
_normalize = restpose._normalize
q_mul = posing.q_mul
q_conj = posing.q_conj
q_rotate = posing.q_rotate
q_norm = posing.q_norm
q_between = restpose.q_between
q_twist = restpose.q_twist
IDENTITY = posing.IDENTITY


def flip(v):
    """モデル空間(正面 -Z)とカメラ空間(前 +Z)の向きの読み替え(Y 軸まわり 180 度)。"""
    return (-v[0], v[1], -v[2])


def q_flip(q):
    """Y 軸まわり 180 度の読み替えを回転に施す(F R F)。"""
    return (-q[0], q[1], -q[2], q[3])


def q_mirror(q):
    """左右(X)を反転した回転。MMD の「反転貼り付け」と同じ。"""
    return (q[0], -q[1], -q[2], q[3])


def q_axis_angle(axis, degrees):
    return posing.q_axis_angle(_normalize(axis), math.radians(degrees))


def gun_angles(pitch, yaw, roll):
    """銃の傾き(度)。pitch は銃口が上、yaw は右、roll は上面が右へ倒れる向きが正。"""
    q_roll = q_axis_angle((0.0, 0.0, -1.0), roll)
    q_pitch = q_axis_angle((-1.0, 0.0, 0.0), pitch)
    q_yaw = q_axis_angle((0.0, 1.0, 0.0), yaw)
    return q_norm(q_mul(q_yaw, q_mul(q_pitch, q_roll)))


def lerp(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def smooth(edge0, edge1, x):
    if edge1 <= edge0:
        return 0.0 if x < edge0 else 1.0
    t = max(0.0, min(1.0, (x - edge0) / (edge1 - edge0)))
    return t * t * (3.0 - 2.0 * t)


def pulse(edge0, edge1, x):
    if x <= edge0 or x >= edge1 or edge1 <= edge0:
        return 0.0
    return math.sin(math.pi * (x - edge0) / (edge1 - edge0))


# --------------------------------------------------------------------------
# 設定
# --------------------------------------------------------------------------

class HoldStyle:
    """持ち方(player.json の viewModel.holds.<名前>)。"""

    def __init__(self, name, node):
        self.name = name
        self.pose = node.get("pose", "")
        self.ads_pose = node.get("adsPose", "") or self.pose
        self.hip_grip = tuple(node.get("hipGrip", (12.0, -17.0, 26.0)))
        self.hip_angle = tuple(node.get("hipAngle", (0.0, 0.0, 0.0)))
        self.eye_offset = tuple(node.get("eyeOffset", (0.0, 0.0, 0.0)))
        self.ads_eye_offset = tuple(node.get("adsEyeOffset", (0.0, 0.0, 0.0)))
        self.right_depth = float(node.get("rightGripDepth", 2.0))
        self.left_depth = float(node.get("leftGripDepth", 2.5))
        self.left_hand = node.get("leftHand", "Gun")
        self.reload_offset_rate = float(node.get("reloadOffsetRate", 1.0))
        self.reload_angle_rate = float(node.get("reloadAngleRate", 1.0))
        self.two_handed = bool(node.get("twoHanded", True))
        self.dual = bool(node.get("dual", False))


class WeaponView:
    """銃ごとの値(weapon.json)。"""

    def __init__(self, name, node):
        self.name = name
        self.model_path = node.get("modelPath", "")
        self.hand_length = float(node.get("handLength", 0.0))
        self.hold = node.get("viewHold", "Rifle")
        self.grip_right = tuple(node.get("viewGripRight", (0.0, -4.0, -12.0)))
        self.grip_left = tuple(node.get("viewGripLeft", (0.0, 3.0, 10.0)))
        self.sight = tuple(node.get("viewSight", (0.0, 8.0, -10.0)))
        self.ads_distance = float(node.get("viewAdsDistance", 12.0))
        self.magazine = tuple(node.get("viewMagazine", (0.0, -8.0, -2.0)))


class ViewConfig:
    def __init__(self, player_json, weapon_json, game_dir):
        player = load_json_with_comments(player_json)
        node = player.get("viewModel", {})
        self.model_path = node.get("modelPath", "")
        self.scale = float(node.get("scale", 0.0))
        self.dual_spread = float(node.get("dualSpread", 12.0))
        self.eye_height = float(player.get("eyeHeight", DEFAULT_EYE_HEIGHT))
        self.holds = {name: HoldStyle(name, value) for name, value in node.get("holds", {}).items()}
        weapons = load_json_with_comments(weapon_json).get("weapons", {})
        self.weapons = {name: WeaponView(name, value) for name, value in weapons.items()}
        self.reload = player.get("reload", {})
        self.vpds = {}
        for style in self.holds.values():
            for path in (style.pose, style.ads_pose):
                if path and path not in self.vpds:
                    self.vpds[path] = vpdfile.read_vpd(os.path.join(game_dir, path.replace("/", os.sep)))


# --------------------------------------------------------------------------
# 腕のリグ(ゲームの PlayerViewModel と同じ計算)
# --------------------------------------------------------------------------

class ArmsRig:
    def __init__(self, model, config):
        self.model = model
        self.config = config
        self.eye_offset = (0.0, 0.0, 0.0)   # 今の持ち方・覗き込みの度合いでの目のずらし(solve が決める)
        self.index = {bone.name: i for i, bone in enumerate(model.bones)}
        rest = {bone.name: bone.position for bone in model.bones}
        self.rest = rest
        eyes = [rest[n] for n in ("左目", "右目") if n in rest]
        rest_eye = tuple(sum(p[k] for p in eyes) / len(eyes) for k in range(3)) if eyes \
            else rest.get("頭", (0.0, 0.0, 0.0))
        # 倍率は基準姿勢の目の高さをゲームの目の高さに合わせる(指定があればそれを使う)
        self.scale = config.scale if config.scale > 0.0 else config.eye_height / max(rest_eye[1], 1e-6)
        self.hands = {}
        for side in ("左", "右"):
            frame = restpose.hand_frame(rest, side)
            if frame is None:
                continue
            _k, _f, n = frame
            knuckles = tuple(sum(rest[side + name + "１"][c] for name in FINGERS) / 4.0
                             for c in range(3))
            self.hands[side] = {"n": n, "knuckles": knuckles, "wrist": rest[side + "手首"]}

    def eye_of(self, pose):
        """VPD を当てた姿勢での両目の真ん中(無ければ頭)。"""
        names = [n for n in ("左目", "右目") if n in self.index]
        if not names:
            return pose.global_position[self.index["頭"]]
        points = [pose.global_position[self.index[n]] for n in names]
        return tuple(sum(p[k] for p in points) / len(points) for k in range(3))

    # 座標の読み替え
    def to_camera(self, p, eye):
        q = flip(_sub(p, eye))
        return _add(_scale(q, self.scale), self.eye_offset)

    def to_model(self, p, eye):
        q = _scale(_sub(p, self.eye_offset), 1.0 / self.scale)
        return _add(eye, flip(q))

    def base_pose(self, vpds, weights):
        """VPD を重みで混ぜた姿勢(IK の前の形)。回転は球面線形、移動は線形で混ぜる。"""
        pose = posing.Pose(self.model)
        rotations = {}
        translations = {}
        total = sum(w for v, w in zip(vpds, weights) if v is not None and w > 0.0)
        if total <= 0.0:
            pose.update()
            return pose
        accumulated = 0.0
        for vpd, weight in zip(vpds, weights):
            if vpd is None or weight <= 0.0:
                continue
            t = weight / (accumulated + weight)
            accumulated += weight
            seen = set()
            for bone in vpd.bones:
                i = self.index.get(bone.name)
                if i is None:
                    continue
                seen.add(i)
                q = q_norm(tuple(bone.rotation))
                rotations[i] = posing.q_slerp(rotations.get(i, IDENTITY), q, t)
                translations[i] = lerp(translations.get(i, (0.0, 0.0, 0.0)), bone.position, t)
            for i in list(rotations):   # この VPD に無いボーンは基準姿勢へ寄せる
                if i not in seen:
                    rotations[i] = posing.q_slerp(rotations[i], IDENTITY, t)
                    translations[i] = lerp(translations[i], (0.0, 0.0, 0.0), t)
        for i, q in rotations.items():
            pose.rotation[i] = q
            pose.translation[i] = translations[i]
        pose.solve()
        return pose

    def set_global(self, pose, name, rotation):
        i = self.index[name]
        parent = self.model.bones[i].parent_index
        parent_rotation = pose.global_rotation[parent] if parent >= 0 else IDENTITY
        inherited = pose.ik_rotation[i]
        local = q_norm(q_mul(q_conj(parent_rotation), rotation))
        pose.rotation[i] = q_norm(q_mul(q_conj(inherited), local))
        pose.update()

    def solve_arm(self, pose, side, wrist_target, hand_rotation, pole):
        """腕・ひじを 2 本の骨の IK で解き、手首の向きを hand_rotation(グローバル)にする。"""
        names = [side + n for n in ("腕", "ひじ", "手首")]
        if not all(n in self.index for n in names):
            return
        iu, il, ie = (self.index[n] for n in names)
        pu = pose.global_position[iu]
        pl = pose.global_position[il]
        pe = pose.global_position[ie]
        a = math.dist(pu, pl)
        b = math.dist(pl, pe)
        to_target = _sub(wrist_target, pu)
        d = math.sqrt(_dot(to_target, to_target))
        if d < 1e-6 or a < 1e-6 or b < 1e-6:
            return
        u = _scale(to_target, 1.0 / d)
        d = max(abs(a - b) + 1e-4, min((a + b) * 0.9999, d))
        x = (a * a + d * d - b * b) / (2.0 * d)
        h = math.sqrt(max(0.0, a * a - x * x))
        bend = _sub(pole, _scale(u, _dot(pole, u)))
        if _dot(bend, bend) < 1e-10:
            bend = (0.0, -1.0, 0.0)
            bend = _sub(bend, _scale(u, _dot(bend, u)))
        bend = _normalize(bend)
        elbow = _add(pu, _add(_scale(u, x), _scale(bend, h)))
        # 上腕: 今のひじの向き → 目標のひじの向き
        delta = q_between(_sub(pl, pu), _sub(elbow, pu))
        self.set_global(pose, names[0], q_mul(delta, pose.global_rotation[iu]))
        # 前腕: 今の手首の向き → 目標の手首の向き
        pl = pose.global_position[il]
        pe = pose.global_position[ie]
        delta = q_between(_sub(pe, pl), _sub(wrist_target, pl))
        self.set_global(pose, names[1], q_mul(delta, pose.global_rotation[il]))
        # 手首: 前腕の軸まわりのひねりは手捩へ、残りを手首へ
        twist_name = side + "手捩"
        elbow_rotation = pose.global_rotation[il]
        local = q_norm(q_mul(q_conj(elbow_rotation), hand_rotation))
        if twist_name in self.index:
            axis = _normalize(_sub(self.rest[side + "手首"], self.rest[side + "ひじ"]))
            twist = q_twist(local, axis)
            self.set_global(pose, twist_name, q_mul(elbow_rotation, twist))
        self.set_global(pose, names[2], hand_rotation)

    def wrist_target(self, side, anchor, hand_rotation, depth):
        """手の基準点(指の付け根の真ん中から手のひら側へ depth(cm))を anchor に置く手首の位置。"""
        hand = self.hands[side]
        reference = _add(hand["knuckles"], _scale(hand["n"], depth / self.scale))
        return _sub(anchor, q_rotate(hand_rotation, _sub(reference, hand["wrist"])))

    def pole_of(self, pose, side):
        """VPD を当てた姿勢での、肩→手首の線から見たひじの向き(IK で肘を張る向き)。"""
        pu, pl, pe = (pose.global_position[self.index[side + n]] for n in ("腕", "ひじ", "手首"))
        line = _normalize(_sub(pe, pu))
        elbow = _sub(pl, pu)
        return _sub(elbow, _scale(line, _dot(elbow, line)))


# --------------------------------------------------------------------------
# 銃の置き方(ゲームの PlayerViewModel と同じ)
# --------------------------------------------------------------------------

def reload_layers(reload_rate):
    """リロードの銃の動き(PlayerCalc::CalcReloadMotion と同じ区切り)。"""
    lower = smooth(0.0, 0.28, reload_rate) - smooth(0.58, 0.96, reload_rate)
    insert = pulse(0.34, 0.52, reload_rate)
    settle = pulse(0.90, 1.0, reload_rate)
    return lower, insert, settle


def reload_left_hand(reload_rate):
    """リロード中の左手: (マガジンへ寄る度合い, 下へ抜き取る度合い)。"""
    to_magazine = smooth(0.02, 0.18, reload_rate) - smooth(0.62, 0.84, reload_rate)
    pull = smooth(0.16, 0.26, reload_rate) - smooth(0.30, 0.44, reload_rate)
    return to_magazine, pull


# 走っている間(と回復中)の構えの解き方。PlayerViewModel.cpp の SPRINT_LOWER_* と同じ値にすること
SPRINT_LOWER_DEGREE = 10.0
SPRINT_LOWER_YAW_DEGREE = 30.0
SPRINT_LOWER_ROLL_DEGREE = 35.0
SPRINT_LOWER_DOWN = 6.0
SPRINT_LOWER_IN = 2.0


def gun_placement(config, style, weapon, ads=0.0, reload_rate=0.0, side=1.0, lower_rate=0.0):
    """カメラ空間での銃の位置(外接箱の中心)と向き。side は二丁持ちの左手ぶんで -1。"""
    params = config.reload
    hip_rotation = gun_angles(style.hip_angle[0], style.hip_angle[1] * side, style.hip_angle[2] * side)
    grip = (weapon.grip_right[0] * side, weapon.grip_right[1], weapon.grip_right[2])
    hip_grip = (style.hip_grip[0] * side, style.hip_grip[1], style.hip_grip[2])
    hip_position = _sub(hip_grip, q_rotate(hip_rotation, grip))
    if style.dual:
        # 二丁持ちは照準を覗けないので、両手を少し前へ突き出して中央へ寄せる
        ads_grip = (config.dual_spread * side, hip_grip[1] + 4.0, hip_grip[2] + 6.0)
        ads_position = _sub(ads_grip, q_rotate(hip_rotation, grip))
        ads_rotation = hip_rotation
    else:
        ads_position = _sub((0.0, 0.0, weapon.ads_distance), weapon.sight)
        ads_rotation = IDENTITY
    position = lerp(hip_position, ads_position, ads)
    rotation = posing.q_slerp(hip_rotation, ads_rotation, ads)

    # リロードの動き(グリップを支点に回す)
    lower, insert, settle = reload_layers(reload_rate)
    pivot = _add(position, q_rotate(rotation, grip))
    # 腕で持つ銃は顔に近いので、持ち方ごとの倍率で動きを抑える(画面の外へ出ないように)
    angle = (-math.degrees(params.get("lowerAngle", 0.5)) * lower
             + math.degrees(params.get("insertAngle", 0.16)) * insert) * style.reload_angle_rate
    roll = math.degrees(params.get("rollAngle", 0.75)) * lower * side * style.reload_angle_rate
    extra = gun_angles(angle, 0.0, -roll)
    move = style.reload_offset_rate
    offset = (-params.get("pullRight", 10.0) * lower * side * move,
              (-params.get("lowerDown", 14.0) * lower + params.get("insertUp", 9.0) * insert
               + params.get("settleUp", 4.0) * settle) * move,
              -params.get("pullBack", 14.0) * lower * move)
    position = _add(_add(pivot, q_rotate(extra, _sub(position, pivot))), offset)
    rotation = q_norm(q_mul(extra, rotation))

    # 走っている間は構えを解く(グリップを支点に銃口を下げ、内側へ向けて倒す)
    if lower_rate > 0.0:
        pivot = _add(position, q_rotate(rotation, grip))
        extra = gun_angles(-SPRINT_LOWER_DEGREE * lower_rate, -SPRINT_LOWER_YAW_DEGREE * lower_rate * side,
                           -SPRINT_LOWER_ROLL_DEGREE * lower_rate * side)
        position = _add(pivot, q_rotate(extra, _sub(position, pivot)))
        rotation = q_norm(q_mul(extra, rotation))
        position = _add(position, (-SPRINT_LOWER_IN * lower_rate * side, -SPRINT_LOWER_DOWN * lower_rate, 0.0))
    return position, rotation


def solve(rig, style, weapon, ads=0.0, reload_rate=0.0, lower_rate=0.0):
    """1 フレームぶん: VPD を混ぜ、銃を置き、両手を IK で銃へ。(姿勢, 目, [(銃の位置, 向き)]) を返す。"""
    config = rig.config
    hip = config.vpds.get(style.pose)
    aim = config.vpds.get(style.ads_pose)
    pose = rig.base_pose([hip, aim], [1.0 - ads, ads])
    if style.dual:
        # 二丁持ちの左手は、右手の握りを左右反転して使う
        for name in HAND_BONES:
            right, left = rig.index.get("右" + name), rig.index.get("左" + name)
            if right is not None and left is not None:
                pose.rotation[left] = q_mirror(pose.rotation[right])
        pose.update()
    eye = rig.eye_of(pose)
    # 腰だめでは腕ごと前へ出して銃を小さく見せ、覗き込みでは VPD どおり頬付けの位置へ戻す
    rig.eye_offset = lerp(style.eye_offset, style.ads_eye_offset, ads)
    # VPD で銃を正面へ構えたときの手首の向きと肘の向き(IK で書き換える前に控える)
    vpd_wrist = {side: pose.global_rotation[rig.index[side + "手首"]] for side in ("右", "左")}
    vpd_wrist_position = {side: pose.global_position[rig.index[side + "手首"]] for side in ("右", "左")}
    poles = {side: rig.pole_of(pose, side) for side in ("右", "左")}
    if style.dual:
        vpd_wrist["左"] = q_mirror(vpd_wrist["右"])
        poles["左"] = (-poles["右"][0], poles["右"][1], poles["右"][2])

    guns = []
    position, rotation = gun_placement(config, style, weapon, ads, reload_rate, 1.0, lower_rate)
    guns.append((position, rotation))
    hand = q_norm(q_mul(q_flip(rotation), vpd_wrist["右"]))
    anchor = rig.to_model(_add(position, q_rotate(rotation, weapon.grip_right)), eye)
    rig.solve_arm(pose, "右", rig.wrist_target("右", anchor, hand, style.right_depth), hand, poles["右"])
    if style.dual:
        left_position, left_rotation = gun_placement(config, style, weapon, ads, reload_rate, -1.0, lower_rate)
        guns.append((left_position, left_rotation))
        grip = (-weapon.grip_right[0], weapon.grip_right[1], weapon.grip_right[2])
        hand = q_norm(q_mul(q_flip(left_rotation), vpd_wrist["左"]))
        anchor = rig.to_model(_add(left_position, q_rotate(left_rotation, grip)), eye)
        rig.solve_arm(pose, "左", rig.wrist_target("左", anchor, hand, style.right_depth), hand, poles["左"])
    elif style.two_handed:
        to_magazine, pull = reload_left_hand(reload_rate)
        # 銃の上の場所へ置く手(ハンドガード → リロードではマガジン)
        base = weapon.magazine if style.left_hand == "Pose" else weapon.grip_left
        grip = lerp(base, weapon.magazine, to_magazine)
        grip = _add(grip, (0.0, -14.0 * pull, -4.0 * pull))
        hand = q_norm(q_mul(q_flip(rotation), vpd_wrist["左"]))
        anchor = rig.to_model(_add(position, q_rotate(rotation, grip)), eye)
        target = rig.wrist_target("左", anchor, hand, style.left_depth)
        if style.left_hand == "Pose":
            # VPD の右手との位置関係のまま(拳銃を両手で包む握り)。リロード中だけ銃の上の場所へ寄せる
            right = rig.index["右手首"]
            moved = q_norm(q_mul(pose.global_rotation[right], q_conj(vpd_wrist["右"])))
            relative = _sub(vpd_wrist_position["左"], vpd_wrist_position["右"])
            pose_target = _add(pose.global_position[right], q_rotate(moved, relative))
            pose_hand = q_norm(q_mul(moved, vpd_wrist["左"]))
            target = lerp(pose_target, target, to_magazine)
            hand = posing.q_slerp(pose_hand, hand, to_magazine)
        rig.solve_arm(pose, "左", target, hand, poles["左"])
    return pose, eye, guns


# --------------------------------------------------------------------------
# 腕だけの PMX
# --------------------------------------------------------------------------

def extract_arms(model, roots=("左腕", "右腕")):
    """腕(roots とその子)に重みが乗った面だけを残した PMX を作る。骨格はそのまま残す。

    一人称では体や頭は画面に入らない。カメラの位置に頭のポリゴンがあると視界を塞ぐので、
    描かない部分は最初から持たない。剛体・ジョイント・モーフは使わないので外す
    (VPD の体の回転は骨格に当たるので、肩の位置は構えどおりになる)。
    """
    index = {bone.name: i for i, bone in enumerate(model.bones)}
    children = {}
    for i, bone in enumerate(model.bones):
        children.setdefault(bone.parent_index, []).append(i)
    keep_bones = set()
    for root in roots:
        stack = [index[root]] if root in index else []
        while stack:
            i = stack.pop()
            keep_bones.add(i)
            stack.extend(children.get(i, []))
    arm_weight = [sum(w for b, w in zip(v.bones, v.weights) if b in keep_bones) for v in model.vertices]

    out = pmxfile.PmxModel(model.name, model.name_en)
    out.comment = model.comment + "\r\n一人称用に腕だけを残したもの(gunpose.py --write)"
    out.comment_en = model.comment_en
    out.bones = model.bones
    remap = {}
    start = 0
    used_textures = {}
    for material in model.materials:
        count = material.surface_count // 3
        faces = model.faces[start:start + count]
        start += count
        kept = [f for f in faces if any(arm_weight[v] > 0.0 for v in f)]
        if not kept:
            continue
        for face in kept:
            for v in face:
                if v not in remap:
                    remap[v] = len(out.vertices)
                    out.vertices.append(model.vertices[v])
            out.faces.append(tuple(remap[v] for v in face))
        copy = pmxfile.PmxMaterial(material.name, material.name_en)
        copy.__dict__.update(material.__dict__)
        copy.surface_count = len(kept) * 3
        if material.texture_index >= 0:
            if material.texture_index not in used_textures:
                used_textures[material.texture_index] = len(out.textures)
                out.textures.append(model.textures[material.texture_index])
            copy.texture_index = used_textures[material.texture_index]
        copy.sphere_index = -1
        copy.toon_index = material.toon_index if material.toon_shared else -1
        out.materials.append(copy)
    return out


# --------------------------------------------------------------------------
# 一人称の画像
# --------------------------------------------------------------------------

def load_gun(weapon, game_dir):
    """銃の tkm をゲームと同じ座標(Z 上を Y 上へ、外接箱の中心を原点、handLength の大きさ)で読む。"""
    import tkconvert
    path = os.path.join(game_dir, weapon.model_path.replace("/", os.sep))
    meshes = tkconvert.read_tkm(path)
    vertices = []
    faces = []
    for mesh in meshes:
        base = len(vertices)
        vertices.extend((v[0][0], v[0][2], -v[0][1]) for v in mesh.vertices)
        for group in mesh.groups:
            for i in range(0, len(group) - 2, 3):
                faces.append((base + group[i], base + group[i + 1], base + group[i + 2]))
    lo = [min(v[k] for v in vertices) for k in range(3)]
    hi = [max(v[k] for v in vertices) for k in range(3)]
    center = [(lo[k] + hi[k]) * 0.5 for k in range(3)]
    longest = max(hi[k] - lo[k] for k in range(3))
    scale = weapon.hand_length / longest if longest > 0.0 and weapon.hand_length > 0.0 else 1.0
    vertices = [tuple((v[k] - center[k]) * scale for k in range(3)) for v in vertices]
    return vertices, faces


def render_view(rig, pose, eye, guns, gun_mesh, path, width=960, fov=DEFAULT_FOV, textures=None,
                markers=()):
    """カメラ(原点・+Z を向く)から見た一人称の画面を描く。"""
    import pmxpreview
    from PIL import Image, ImageDraw

    positions, normals = pose.skinned_vertices()
    ss = pmxpreview.SUPERSAMPLE
    height = width * 9 // 16
    full = width * ss
    focal = (height * 0.5) / math.tan(math.radians(fov) * 0.5) * ss
    offset_y = (full - height * ss) * 0.5
    near = 1.0

    def project(p):
        z = max(p[2], near)
        return (full * 0.5 + p[0] / z * focal, full * 0.5 - p[1] / z * focal, z)

    points = [project(rig.to_camera(p, eye)) for p in positions]
    view_normals = [flip(n) for n in normals]
    vertices = list(rig.model.vertices)
    materials = list(rig.model.materials)
    faces = list(rig.model.faces)
    gun_vertices, gun_faces = gun_mesh
    first_gun_face = len(faces)
    for position, rotation in guns:
        base = len(points)
        for v in gun_vertices:
            points.append(project(_add(position, q_rotate(rotation, v))))
            view_normals.append((0.0, 0.0, -1.0))
            vertices.append(types.SimpleNamespace(uv=(0.0, 0.0)))
        material = pmxfile.PmxMaterial("gun")
        material.diffuse = (0.36, 0.37, 0.40, 1.0)
        material.flags |= pmxfile.MATERIAL_DOUBLE_SIDED
        material.surface_count = len(gun_faces) * 3
        material.texture_index = -1
        materials.append(material)
        faces.extend((a + base, b + base, c + base) for a, b, c in gun_faces)
    for a, b, c in faces[first_gun_face:]:
        pa, pb, pc = points[a], points[b], points[c]
        n = _normalize(_cross(_sub(pb, pa), _sub(pc, pa)))
        for i in (a, b, c):
            view_normals[i] = (n[0], -n[1], -abs(n[2]))
    scene = types.SimpleNamespace(materials=materials, faces=faces, vertices=vertices)
    pixels = pmxpreview._rasterize(scene, points, view_normals, full, textures)
    image = Image.frombytes("RGB", (full, full), bytes(pixels))
    image = image.crop((0, int(offset_y), full, int(offset_y) + height * ss)).reduce(ss)
    draw = ImageDraw.Draw(image)
    draw.line([(width / 2 - 8, height / 2), (width / 2 + 8, height / 2)], fill=(255, 40, 40))
    draw.line([(width / 2, height / 2 - 8), (width / 2, height / 2 + 8)], fill=(255, 40, 40))
    for label, p in markers:
        x, y, _z = project(p)
        x /= ss
        y = (y - offset_y) / ss
        draw.ellipse([x - 3, y - 3, x + 3, y + 3], outline=(0, 160, 255))
        draw.text((x + 5, y - 6), label, fill=(0, 120, 220))
    image.save(path)
    return image


def main(argv=None):
    parser = argparse.ArgumentParser(
        description="VPD で一人称の腕に銃を持たせ、ゲームと同じ計算で見え方を画像にする")
    parser.add_argument("model", help="基準姿勢を直した全身の PMX(腕だけの PMX はここから作る)")
    parser.add_argument("--player-json", default=os.path.join(GAME_DIR, "Assets", "data", "player.json"))
    parser.add_argument("--weapon-json", default=os.path.join(GAME_DIR, "Assets", "data", "weapon.json"))
    parser.add_argument("--game-dir", default=GAME_DIR, help="パスの基準にするゲームのフォルダ")
    parser.add_argument("--write", action="store_true",
                        help="player.json の viewModel.modelPath へ腕だけの PMX を書き出す")
    parser.add_argument("--render", metavar="武器名|all", help="一人称の画像を作る武器")
    parser.add_argument("--ads", type=float, default=None, help="覗き込みの度合い(0〜1)。省略すると 0 と 1")
    parser.add_argument("--reload", type=float, default=None, help="リロードの進み(0〜1)")
    parser.add_argument("--sprint", type=float, default=0.0, help="走りで構えを解いた度合い(0〜1)")
    parser.add_argument("--out", default=".", help="画像の出力先フォルダ")
    parser.add_argument("--no-texture", action="store_true")
    args = parser.parse_args(argv)
    for stream in (sys.stdout, sys.stderr):
        try:
            stream.reconfigure(errors="replace")
        except (AttributeError, ValueError):
            pass

    config = ViewConfig(args.player_json, args.weapon_json, args.game_dir)
    full = pmxfile.read_pmx(args.model)
    arms = extract_arms(full)
    rig = ArmsRig(arms, config)
    print("倍率 %.3f / 持ち方 %s" % (rig.scale, "、".join(config.holds)))

    if args.write:
        model_path = os.path.join(args.game_dir, config.model_path.replace("/", os.sep))
        os.makedirs(os.path.dirname(model_path), exist_ok=True)
        size = pmxfile.write_pmx(arms, model_path)
        print("腕だけの PMX: %s (%.1f KB, 頂点 %d / 面 %d / 材質 %d / テクスチャ %s)" % (
            model_path, size / 1024.0, len(arms.vertices), len(arms.faces), len(arms.materials),
            "、".join(arms.textures)))
        # 使うテクスチャを腕の PMX の隣へ写す(ゲームは PMX のフォルダからテクスチャを読む)
        import shutil
        source_dir = os.path.dirname(os.path.abspath(args.model))
        for texture in arms.textures:
            source = os.path.join(source_dir, texture.replace("\\", os.sep))
            target = os.path.join(os.path.dirname(model_path), texture.replace("\\", os.sep))
            if os.path.isfile(source) and os.path.abspath(source) != os.path.abspath(target):
                os.makedirs(os.path.dirname(target), exist_ok=True)
                shutil.copyfile(source, target)

    if args.render:
        textures = None
        if not args.no_texture:
            import pmxpreview
            textures, missing = pmxpreview.load_textures(arms, os.path.dirname(os.path.abspath(args.model)))
            if missing:
                print("読めなかったテクスチャ: %s" % "、".join(missing))
        names = list(config.weapons) if args.render == "all" else args.render.split(",")
        os.makedirs(args.out, exist_ok=True)
        for name in names:
            weapon = config.weapons[name]
            style = config.holds.get(weapon.hold)
            if style is None:
                print("%s: 持ち方 %s が player.json に無い" % (name, weapon.hold))
                continue
            gun = load_gun(weapon, args.game_dir)
            ads_values = [args.ads] if args.ads is not None else [0.0, 1.0]
            for ads in ads_values:
                reload_rate = args.reload or 0.0
                pose, eye, guns = solve(rig, style, weapon, ads, reload_rate, args.sprint)
                tag = "%s_ads%.1f" % (name, ads) + ("_reload%.2f" % reload_rate if args.reload else "")                     + ("_sprint%.1f" % args.sprint if args.sprint else "")
                path = os.path.join(args.out, "view_%s.png" % tag)
                render_view(rig, pose, eye, guns, gun, path, textures=textures)
                print("描画しました: %s" % path)
    return 0


if __name__ == "__main__":
    sys.exit(main())
