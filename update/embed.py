"""Embed a local helper in each executable. No script is fetched at runtime."""
from pathlib import Path
import json, re, sys

target, build, header = sys.argv[1:]
assert re.fullmatch(r'power-[a-z0-9-]+(\.exe)?', target)
assert re.fullmatch(r'0|[1-9][0-9]{0,11}', build)
windows = target.endswith('.exe')
script = Path('update/windows.ps1' if windows else 'update/unix.sh').read_text()
if windows:
    # PowerShell receives one quoted command argument from _wspawnl.
    assert '"' not in script
    script = '"' + script + '"'
Path(header).write_text(f'#define PIB_BUILD "{build}"\n#define PIB_TARGET "{target}"\n'
                        + '#define PIB_SCRIPT ' + ('L' if windows else '') + json.dumps(script) + '\n')
