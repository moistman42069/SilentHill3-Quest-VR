#!/usr/bin/env python3
"""SH3 Quest VR: the PC VR release zip (Windows, OpenXR), from the PC build (tools/build_pc.bat).

Usage: package_pc.py VERSION [OUT_DIR]   ->  OUT_DIR/SH3QuestVR-VERSION-PC.zip (OUT_DIR: build/pc-release)

The zip holds SH3QuestVR.exe (build/pc/sh3.exe renamed: the game's own sh3.exe sits in the game folder), sh3.pdb (its
names for crash reports), SDL2.dll, the Khronos OpenXR loader (openxr_loader.dll), README-PC.txt, NOTICE, CREDITS.md
and the licenses. Prints each file's size and the zip's SHA-256.
"""
import hashlib
import os
import sys
import zipfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
LOADER = 'C:/RACQuest/b/openxr-windows-1.1.63'   # the Khronos OpenXR SDK 1.1.63 (Windows), its x64 loader
SDL2_SRC = 'C:/SH3Quest/deps/SDL2-2.32.10'


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    version = sys.argv[1]
    out_dir = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, 'build', 'pc-release')
    os.makedirs(out_dir, exist_ok=True)
    top = 'SH3QuestVR-%s-PC' % version
    files = [
        (os.path.join(ROOT, 'build', 'pc', 'sh3.exe'), 'SH3QuestVR.exe'),
        (os.path.join(ROOT, 'build', 'pc', 'sh3.pdb'), 'sh3.pdb'),
        (os.path.join(ROOT, 'build', 'pc', 'SDL2.dll'), 'SDL2.dll'),
        (os.path.join(LOADER, 'x64', 'bin', 'openxr_loader.dll'), 'openxr_loader.dll'),
        (os.path.join(ROOT, 'docs', 'README-PC.txt'), 'README-PC.txt'),
        (os.path.join(ROOT, 'NOTICE'), 'NOTICE.txt'),
        (os.path.join(ROOT, 'CREDITS.md'), 'CREDITS.md'),
        (os.path.join(ROOT, 'docs', 'CONTROLS.md'), 'CONTROLS.md'),
        (os.path.join(LOADER, 'share', 'doc', 'openxr', 'LICENSE'), 'licenses/OpenXR-loader-LICENSE.txt'),
        (os.path.join(SDL2_SRC, 'LICENSE.txt'), 'licenses/SDL2-LICENSE.txt'),
    ]
    for src, _ in files:
        if not os.path.isfile(src):
            print('missing: %s' % src)
            return 1
    zpath = os.path.join(out_dir, top + '.zip')
    if os.path.exists(zpath):
        print('%s exists: remove it first' % zpath)
        return 1
    with zipfile.ZipFile(zpath, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for src, name in files:
            z.write(src, top + '/' + name)
            print('%-40s %12d bytes' % (name, os.path.getsize(src)))
    h = hashlib.sha256()
    with open(zpath, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    print('%s: %d bytes, SHA-256 %s' % (zpath, os.path.getsize(zpath), h.hexdigest()))
    return 0


if __name__ == '__main__':
    sys.exit(main())
