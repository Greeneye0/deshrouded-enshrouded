# findsig.py <exe> <hex with ?? wildcards>...: rvas of every match in the exe's code section (offline)
import sys, re, struct
sys.path.insert(0, __import__("os").path.dirname(__import__("os").path.abspath(__file__)))
from disasm import image
img = image(sys.argv[1]); d, secs = img
for pat in sys.argv[2:]:
    rx = re.compile(b''.join(b'.' if t == '??' else re.escape(bytes.fromhex(t)) for t in pat.split()), re.S)
    hits = []
    for name, va, vs, raw, rs in secs:
        if name != b'.text': continue
        for m in rx.finditer(d, raw, raw + rs): hits.append(va + m.start() - raw)
    print(pat[:40], '->', ' '.join('%x' % h for h in hits[:8]), '(%d)' % len(hits))
