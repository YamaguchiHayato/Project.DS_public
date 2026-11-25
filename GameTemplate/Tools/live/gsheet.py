"""撮ったコマ(ファイル名が曲の時刻)を、時刻の範囲で一覧の画像に並べる。
使い方: python gsheet.py コマのフォルダ 出力.jpg 始まり(秒) 終わり(秒) [列の数] [1コマの幅]"""
import glob, os, sys
from PIL import Image, ImageDraw
# gsheet.py <dir> <out> <t0> <t1> [cols] [w]
d, out, t0, t1 = sys.argv[1], sys.argv[2], float(sys.argv[3]), float(sys.argv[4])
cols = int(sys.argv[5]) if len(sys.argv) > 5 else 6; W = int(sys.argv[6]) if len(sys.argv) > 6 else 200
H = int(W * 0.514)
fs = []
for f in sorted(glob.glob(os.path.join(d, '*.jpg'))):
    n = os.path.basename(f)[:-4]; t = float(n.split('_')[0])
    if '_end' in n: t = t + float(n.split('_end')[1]) / 1000 + 0.0001
    if t0 <= t <= t1: fs.append((n, f))
rows = (len(fs) + cols - 1) // cols
im = Image.new('RGB', (cols * W, rows * (H + 12))); dr = ImageDraw.Draw(im)
for i, (n, f) in enumerate(fs):
    x, y = (i % cols) * W, (i // cols) * (H + 12)
    im.paste(Image.open(f).convert('RGB').resize((W, H)), (x, y)); dr.text((x + 2, y + H), n, fill=(0, 255, 255))
im.save(out, quality=88); print(len(fs))
