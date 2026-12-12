"""Packs the release zip: dist/Deshrouded-<version>.zip.

Everything goes into the game folder (and, for the timer and fast travel on a dedicated server, the server's folder):
the Greeneye Loader (dbgcore.dll), greeneye/deshrouded/ (the release DLL from build.bat, mod.json, voice/), the readme,
the license and greeneye/linux/. deshrouded.ini is not in the zip: it is built into the DLL, which writes it on first
start, so an update never resets the player's settings. Run build.bat first, then: python -I tools/package.py
"""
import json
import os
import sys
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
# the released loader build (GREENEYE_LOADER), else GreeneyeLoader\bin's, which may be a later unreleased build
LOADER = os.environ.get('GREENEYE_LOADER') or os.path.join(ROOT, '..', 'GreeneyeLoader', 'bin', 'dbgcore.dll')
MOD = 'greeneye/deshrouded/'

version = json.load(open(os.path.join(ROOT, 'mod.json')))['version']
dll = os.path.join(ROOT, 'bin', 'loader', 'deshrouded.dll')
code = open(dll, 'rb').read()
for mark in (b'dev mouse', b'fxkill', b'song-test'):  # dev build test aids
    if mark in code:
        sys.exit('bin\\loader holds a dev build; run build.bat')
sources = [os.path.join(ROOT, 'src', f) for f in os.listdir(os.path.join(ROOT, 'src'))] + [os.path.join(ROOT, 'deshrouded.ini')]
if os.path.getmtime(dll) < max(os.path.getmtime(f) for f in sources):
    sys.exit('bin\\loader\\deshrouded.dll is older than the source; run build.bat')
if version.encode() not in code:
    sys.exit('the DLL does not carry version %s; run build.bat' % version)
if open(os.path.join(ROOT, 'deshrouded.ini'), 'rb').read() not in code:
    sys.exit('the DLL does not carry deshrouded.ini as it is now; run build.bat')
readme = open(os.path.join(ROOT, 'dist', 'README.txt'), encoding='utf-8').read()
if version not in readme.splitlines()[0]:
    sys.exit('dist/README.txt names another version than %s' % version)
files = [
    (LOADER, 'dbgcore.dll'),
    (dll, MOD + 'deshrouded.dll'),
    (os.path.join(ROOT, 'mod.json'), MOD + 'mod.json'),
    (os.path.join(ROOT, 'assets', 'voice', 'song.wav'), MOD + 'voice/song.wav'),
    (os.path.join(ROOT, 'dist', 'README.txt'), 'README.txt'),
    (os.path.join(ROOT, 'LICENSE'), 'LICENSE'),
]
sys.path.insert(0, os.path.join(ROOT, '..', 'GreeneyeLoader', 'tools'))
import linux_files  # noqa: E402
files += linux_files.entries()
out = os.path.join(ROOT, 'dist', f'Deshrouded-{version}.zip')
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
    for src, arc in files:
        z.write(src, arc)
print(out, os.path.getsize(out), 'bytes,', len(files), 'files')
