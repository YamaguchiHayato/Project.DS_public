# -*- coding: utf-8 -*-
"""MMD のポーズファイル(VPD)の読み書き。

VPD は 1 つの姿勢(ボーンごとの移動・回転と、表情モーフの重み)を書いた
Shift-JIS のテキスト。MMD の「ポーズデータ読込/保存」で使う形式。

    Vocaloid Pose Data file

    model.osm;          // 親ファイル名
    2;                  // 総ポーズボーン数

    Bone0{右腕
      0.000000,0.000000,0.000000;            // trans x,y,z
      0.000000,0.000000,0.130526,0.991445;   // Quaternion x,y,z,w
    }

    Morph0{まばたき
      1.000000;                              // weight
    }

回転は VMD と同じく、PMX の座標系(左手系・Y 上)のままのクォータニオン (x, y, z, w)。
移動は親からの相対で、基準姿勢からの差分。
"""

from __future__ import annotations

import re

VPD_SIGNATURE = "Vocaloid Pose Data file"

_BLOCK = re.compile(r"(Bone|Morph)\d+\{([^\r\n]*)\r?\n(.*?)\}", re.S)
_NUMBER = re.compile(r"[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?")


class VpdBone:
    __slots__ = ("name", "position", "rotation")

    def __init__(self, name, position=(0.0, 0.0, 0.0), rotation=(0.0, 0.0, 0.0, 1.0)):
        self.name = name
        self.position = tuple(position)
        self.rotation = tuple(rotation)   # クォータニオン (x, y, z, w)


class VpdPose:
    def __init__(self, model_name="model"):
        self.model_name = model_name
        self.bones = []      # [VpdBone]
        self.morphs = []     # [(名前, 重み)]

    def bone_map(self):
        """{ボーン名: VpdBone}。同じ名前が重なっていれば後のものを使う(MMD と同じ)。"""
        return {bone.name: bone for bone in self.bones}


def _strip_comment(line):
    index = line.find("//")
    return line if index < 0 else line[:index]


def _numbers(body):
    """ブロックの中身から、コメントを除いた数値を順に取り出す。"""
    text = "\n".join(_strip_comment(line) for line in body.splitlines())
    return [float(value) for value in _NUMBER.findall(text)]


def parse_vpd(text):
    """VPD の文字列(デコード済み)を VpdPose にする。"""
    lines = text.splitlines()
    if not lines or not lines[0].strip().startswith(VPD_SIGNATURE):
        raise ValueError("VPD ファイルではありません(先頭が %r ではない)" % VPD_SIGNATURE)
    pose = VpdPose()
    for line in lines[1:]:
        content = _strip_comment(line).strip()
        if content.endswith(";") and ".osm" in content.lower():
            pose.model_name = content[:-1].strip()
            if pose.model_name.lower().endswith(".osm"):
                pose.model_name = pose.model_name[:-4]
            break
    for kind, name, body in _BLOCK.findall(text):
        values = _numbers(body)
        name = name.strip()
        if kind == "Bone":
            if len(values) < 7:
                raise ValueError("ボーン %s の値が足りません(移動 3 + 回転 4 が要る)" % name)
            pose.bones.append(VpdBone(name, values[0:3], values[3:7]))
        else:
            pose.morphs.append((name, values[0] if values else 0.0))
    return pose


def read_vpd(path):
    with open(path, "rb") as stream:
        raw = stream.read()
    # MMD は Shift-JIS で書く。UTF-8 で保存し直されたものも読めるようにしておく
    for encoding in ("cp932", "utf-8-sig"):
        try:
            return parse_vpd(raw.decode(encoding))
        except UnicodeDecodeError:
            continue
    return parse_vpd(raw.decode("cp932", errors="replace"))


def format_vpd(pose):
    """VpdPose を MMD と同じ書式の文字列にする(改行は CRLF)。"""
    out = [VPD_SIGNATURE, "", "%s.osm;\t\t// 親ファイル名" % pose.model_name,
           "%d;\t\t\t\t// 総ポーズボーン数" % len(pose.bones), ""]
    for index, bone in enumerate(pose.bones):
        out.append("Bone%d{%s" % (index, bone.name))
        out.append("  %.6f,%.6f,%.6f;\t\t\t\t// trans x,y,z" % tuple(bone.position))
        out.append("  %.6f,%.6f,%.6f,%.6f;\t\t// Quaternion x,y,z,w" % tuple(bone.rotation))
        out.append("}")
        out.append("")
    for index, (name, weight) in enumerate(pose.morphs):
        out.append("Morph%d{%s" % (index, name))
        out.append("  %.6f;\t\t\t\t// weight" % weight)
        out.append("}")
        out.append("")
    return "\r\n".join(out)


def write_vpd(pose, path):
    data = format_vpd(pose).encode("cp932", errors="replace")
    with open(path, "wb") as stream:
        stream.write(data)
    return len(data)
