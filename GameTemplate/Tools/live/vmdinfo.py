"""VMD の中身(モデル名・各キー数・最初と最後のフレーム)と wav の長さを出す。"""
import struct, sys, wave, os

def vmd_info(path):
    with open(path, 'rb') as f:
        d = f.read()
    off = 30
    model = d[off:off + 20].split(b'\0')[0].decode('cp932', 'replace'); off += 20
    res = {'model': model}
    def rng(frames):
        return (min(frames), max(frames)) if frames else None
    n = struct.unpack_from('<I', d, off)[0]; off += 4
    frames = [struct.unpack_from('<I', d, off + 15 + i * 111)[0] for i in range(n)]
    res['bone'] = (n, rng(frames)); off += n * 111
    if off + 4 <= len(d):
        n = struct.unpack_from('<I', d, off)[0]; off += 4
        frames = [struct.unpack_from('<I', d, off + 15 + i * 23)[0] for i in range(n)]
        res['morph'] = (n, rng(frames)); off += n * 23
    if off + 4 <= len(d):
        n = struct.unpack_from('<I', d, off)[0]; off += 4
        frames = [struct.unpack_from('<I', d, off + i * 61)[0] for i in range(n)]
        res['camera'] = (n, rng(frames)); off += n * 61
    return res

for p in sys.argv[1:]:
    name = os.path.basename(p)
    if p.lower().endswith('.wav'):
        with wave.open(p) as w:
            print(f'{name}: wav {w.getnframes() / w.getframerate():.2f}s {w.getframerate()}Hz ch={w.getnchannels()}')
    else:
        print(f'{name}: {vmd_info(p)}')
