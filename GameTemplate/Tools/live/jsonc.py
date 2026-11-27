"""コメント(/* */ と //)と末尾のカンマ入りの JSON を、ゲームと同じように読めるか確かめる。
使い方: python jsonc.py file.json [file.json ...]"""
import sys, re, json, io
BS = chr(92)
for p in sys.argv[1:]:
    s = io.open(p, encoding='utf-8-sig').read(); out = []; i = 0; ins = False
    while i < len(s):
        c = s[i]
        if ins:
            out.append(c)
            if c == BS: out.append(s[i+1]); i += 2; continue
            if c == '"': ins = False
            i += 1; continue
        if c == '"': ins = True; out.append(c); i += 1; continue
        if s.startswith('/*', i): i = s.index('*/', i + 2) + 2; continue
        if s.startswith('//', i):
            j = s.find('\n', i); i = len(s) if j < 0 else j; continue
        out.append(c); i += 1
    json.loads(re.sub(r',(\s*[}\]])', r'\1', ''.join(out))); print('ok', p)
