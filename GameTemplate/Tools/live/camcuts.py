"""カメラの VMD のカット(1フレームで大きく飛ぶ所)と、カットごとのカメラの高さを出す。
使い方: python camcuts.py camera.vmd fps 始まり(秒) 終わり(秒)"""
import sys, io
HERE = __import__('os').path.dirname(__import__('os').path.abspath(__file__))
exec(io.open(HERE + '/camclip.py', encoding='utf-8').read().split("if __name__")[0])
ks = cam_keys(sys.argv[1]); fps = float(sys.argv[2]); t0, t1 = float(sys.argv[3]), float(sys.argv[4])
cuts = []
for a, b in zip(ks, ks[1:]):
    if b[0] - a[0] <= 1:
        dp = sum((a[2][i]-b[2][i])**2 for i in range(3)) ** 0.5
        if dp > 5: cuts.append(b[0] / fps)
sel = [c for c in cuts if t0 < c < t1]
print('cuts', [round(c, 2) for c in sel])
for s, e in zip(sel, sel[1:]):
    ys = [eye_at(ks, f)[0][1] for f in range(int(s*fps), int(e*fps))]
    print('%.2f-%.2f  eye y min %.1f max %.1f' % (s, e, min(ys), max(ys)))
