#!/usr/bin/env python3
"""Small repository sanity check; never prints secret values."""
import pathlib
import subprocess
import sys
import yaml
root=pathlib.Path(__file__).resolve().parents[1]
for workflow in (root/'.github/workflows').glob('*.yml'):
    data=yaml.safe_load(workflow.read_text())
    assert data.get('jobs'), f'{workflow}: missing jobs'
    # PyYAML YAML 1.1 parses GitHub's `on` token as true.
    assert data.get('on',data.get(True)), f'{workflow}: missing trigger'
    print(f'{workflow.name}: parsed')
files=subprocess.check_output(['git','ls-files','--cached','--others','--exclude-standard'],cwd=root,text=True).splitlines()
for name in files:
    if name.endswith(('.jks','.keystore','.pem','.p12')):
        raise SystemExit(f'Unexpected credential file tracked: {name}')
print('No signing credential files tracked')
