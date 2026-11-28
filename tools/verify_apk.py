#!/usr/bin/env python3
"""Verify APK signature, native/asset contents and 16-KiB ELF/zip alignment."""
import argparse
import pathlib
import struct
import subprocess
import zipfile

p = argparse.ArgumentParser()
p.add_argument('apk', type=pathlib.Path)
p.add_argument('--sdk', required=True, type=pathlib.Path)
a = p.parse_args()
tools = a.sdk / 'build-tools/36.0.0'
subprocess.run([str(tools / 'apksigner'), 'verify', '--verbose', str(a.apk)], check=True)
subprocess.run([str(tools / 'zipalign'), '-c', '-P', '16', '4', str(a.apk)], check=True)
with zipfile.ZipFile(a.apk) as apk:
    names = set(apk.namelist())
    required = {'assets/icons/rocketship.png', 'assets/icons/planet2_medium.png', 'assets/fonts/roboto_mono/static/RobotoMono-Medium.ttf',
                'lib/arm64-v8a/libspace-cruise.so', 'lib/arm64-v8a/libc++_shared.so'}
    if not required <= names:
        raise SystemExit('Missing native libraries or packaged assets')
    for name in sorted(n for n in names if n.endswith('.so')):
        data = apk.read(name)
        if data[:6] != b'\x7fELF\x02\x01':
            raise SystemExit(f'{name}: expected ELF64 little-endian')
        offset = struct.unpack_from('<Q', data, 32)[0]
        size, count = struct.unpack_from('<HH', data, 54)
        headers = [struct.unpack_from('<IIQQQQQQ', data, offset+i*size) for i in range(count)]
        loads = [h for h in headers if h[0] == 1]
        if not loads or any(h[7] < 16384 for h in loads):
            raise SystemExit(f'{name}: LOAD alignment below 16 KiB')
        for h in (h for h in headers if h[0] == 0x6474e552):
            end = h[3]+h[6]
            containing = [load for load in loads if load[3] <= h[3] < load[3]+load[6]]
            if end % 16384 and any(load[3]+load[6] != end for load in containing):
                raise SystemExit(f'{name}: RELRO shares unaligned trailing writable data')
        print(f'{name}: 16-KiB LOAD/RELRO checked')
print('APK artifact checks passed; physical-device verification remains pending')
