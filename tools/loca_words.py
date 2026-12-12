# loca_words.py: the game's own words in every language (offline, from the .dat content files). Writes loca_tables.pkl
# once (every language's table) and prints the short English texts that match the arguments, with all translations.
import sys, os, struct, pickle
sys.path.insert(0, r'C:\mods\enshrouded\UnlockMapMarkers\tools\resources')
import kfclib as K
cache = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'loca_tables.pkl')
if not os.path.exists(cache):
    tables = []
    for k, (off, flags, ci) in K.content_index().items():
        size = struct.unpack_from('<I', k, 0)[0]
        if size < 200000: continue
        f = open(os.path.join(K.game_dir, 'enshrouded_%03d.dat' % ci), 'rb'); f.seek(off); head = f.read(8)
        if len(head) < 8: continue
        a, n = struct.unpack('<II', head)
        if a != 8 or not 10000 <= n <= 40000: continue
        f.seek(off); d = f.read(size); t = {}
        for i in range(n):
            e = 8 + i * 24
            key, rel, ln = struct.unpack_from('<III', d, e)
            t[key] = d[e + 4 + rel: e + 4 + rel + ln].decode('utf-8', 'replace')
        tables.append(t)
    pickle.dump(tables, open(cache, 'wb'))
tables = pickle.load(open(cache, 'rb'))
LEG = 0
# the language of a table: its word for a known English text (Legendary)
en = next(t for t in tables if 'Crown Crusher' in t.values())
legkey = next(k for k, v in en.items() if v == 'Legendary')
names = {}
for i, t in enumerate(tables): names[i] = t.get(legkey, '?')
want = [w.lower() for w in sys.argv[1:]]
for key, v in en.items():
    if len(v) <= 40 and any(w == v.lower() or (w.endswith('*') and v.lower().startswith(w[:-1])) for w in want):
        print('%08x %r' % (key, v))
        for i, t in enumerate(tables):
            if t is en: continue
            print('     %-14s %s' % (names[i][:14], t.get(key, '-')))
