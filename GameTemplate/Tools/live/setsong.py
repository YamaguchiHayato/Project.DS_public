"""winningLive.local.json の "song" を書き換える(撮影で曲を切り替える)。
使い方: python setsong.py Assets/data/winningLive.local.json "Assets/local/曲のフォルダ"
"""
import sys, re, io
p = sys.argv[1]; song = sys.argv[2]
s = io.open(p, encoding='utf-8-sig').read()
s2, n = re.subn(r'"song":\s*"[^"]*"', '"song": "%s"' % song, s)
assert n == 1
io.open(p, 'w', encoding='utf-8', newline='').write(s2)
print("song ->", song)
