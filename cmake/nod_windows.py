"""nod_windows.py NOD.DLL: lets the DLL take eight functions from ucrtbase.dll, which every Windows has, and not from VCRUNTIME140.dll, which a player may have to install."""
import sys

path = sys.argv[1]
data = open(path, 'rb').read()
old, new = b'VCRUNTIME140.dll\0', b'ucrtbase.dll\0\0\0\0\0'
if data.count(old) != 1:
    sys.exit(f'{path} names VCRUNTIME140.dll {data.count(old)} times, not once: another version of nod. Look at its imports again.')
open(path, 'wb').write(data.replace(old, new))
