#!/usr/bin/env python3
"""Stage an already built candidate, inventory it, and produce checksummed archives."""
import argparse
import hashlib
import json
import pathlib
import platform
import shutil
import subprocess

parser = argparse.ArgumentParser()
parser.add_argument('--build', default='build/release')
parser.add_argument('--output', default='dist')
args = parser.parse_args()
root = pathlib.Path(__file__).resolve().parents[1]
build = (root / args.build).resolve()
out = (root / args.output).resolve()
label = f'SpaceCruise-0.2.0-rc1-{platform.system()}-{platform.machine()}'
stage = out / label
if stage.exists():
    shutil.rmtree(stage)
stage.mkdir(parents=True, exist_ok=True)
subprocess.run(['cmake', '--install', str(build), '--prefix', str(stage)], check=True)
# Include the licenses of fetched static dependencies without guessing license grants.
notices = stage / 'licenses'
notices.mkdir(exist_ok=True)
for dep in (build / '_deps').glob('*-src'):
    for name in ['LICENSE', 'LICENSE.txt', 'LICENSE.TXT', 'license.md', 'COPYING', 'docs/FTL.TXT', 'docs/GPLv2.TXT']:
        path = dep / name
        if path.is_file():
            shutil.copy2(path, notices / (dep.name + '-' + path.name))
# On Linux record/copy copyright notices for every library that was bundled.
if platform.system() == 'Linux':
    for lib in (stage / 'lib').glob('*'):
        if not lib.is_file():
            continue
        search = subprocess.run(['dpkg-query', '-S', '*' + lib.name], capture_output=True, text=True)
        for line in search.stdout.splitlines():
            package = line.split(': ', 1)[0].split(':')[0]
            notice = pathlib.Path('/usr/share/doc') / package / 'copyright'
            if notice.is_file():
                shutil.copy2(notice, notices / (package + '-copyright'))
commit = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=root, text=True).strip()
shutil.copy2(root / 'docs/RELEASE_NOTES.md', stage / 'RELEASE_NOTES.md')
receipt = {
    'version': '0.2.0-rc1', 'commit': commit, 'platform': platform.platform(),
    'sfml': '3.1.0 / 8835b6b955c96fa1ad1278a8dae6f05c4143effc',
    'cmake': subprocess.check_output(['cmake', '--version'], text=True).splitlines()[0],
    'acceptance': 'private candidate; see docs/PROGRESS.md and THIRD_PARTY.md',
    'files': {str(p.relative_to(stage)): hashlib.sha256(p.read_bytes()).hexdigest()
              for p in sorted(stage.rglob('*')) if p.is_file()},
}
(stage / 'BUILD.json').write_text(json.dumps(receipt, indent=2) + '\n')
archive_format = 'zip' if platform.system() == 'Windows' else 'gztar'
archive = pathlib.Path(shutil.make_archive(str(out / label), archive_format, out, label))
checksum = hashlib.sha256(archive.read_bytes()).hexdigest()
(archive.parent / (archive.name + '.sha256')).write_text(f'{checksum}  {archive.name}\n')
print(archive)
