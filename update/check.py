"""Exercise the real helper and launcher against an isolated release directory."""
from hashlib import sha256
from pathlib import Path
from tempfile import TemporaryDirectory
import os, subprocess, sys, shutil

windows = os.name == "nt"
target = "power-windows-x64.exe" if windows else "power-mac-arm64"
root = Path.cwd()
with TemporaryDirectory(prefix="pib 'test' ") as folder:
    d = Path(folder)
    os.chdir(d)
    shutil.copytree(root / "update", "update")
    exe = d / ("pib.exe" if windows else "pib")
    previous = Path(str(exe)+".previous")
    candidate, meta = Path(target), Path(target+".release")
    # Replace only the transport. No production environment or URL override.
    if windows:
        path = Path("update/windows.ps1")
        s = path.read_text()
        path.write_text(s[:s.index("function Fetch")] +
            'function Fetch($name,$limit) { return ,([IO.File]::ReadAllBytes((Join-Path $pwd $name))) }\n' +
            s[s.index("function Hash"):])
    else:
        Path("curl").write_text('''#!/bin/sh
while [ "$1" != -o ]; do shift; done
if [ "$2" = - ]; then cat "${3##*/}"; else cp "${3##*/}" "$2"; fi
''')
        Path("curl").chmod(0o755)
        os.environ["PATH"] = folder + os.pathsep + os.environ["PATH"]
    Path("test.c").write_text('''#include "update.c"
int main(int argc, char **argv) {
  if (!strcmp(argv[1], "--build")) return pib_update(0);
  if (!strcmp(argv[1], "john")) return PIB_BAD;
  return pib_update(argc == 2 ? 2 : 1);
}
''')
    def make(dest, version, bad=0):
        subprocess.run([sys.executable, "update/embed.py", target, str(version), "release.h"], check=True)
        subprocess.run(["clang" if windows else "cc", "-Os", "-DPIB_HOST", f"-DPIB_BAD={bad}",
                        "-I.", "-I"+str(root/"native"), "test.c", "-o", dest], check=True)
    def run(*args, ok=True):
        result = subprocess.run([exe, "update", *args], capture_output=True, text=True, timeout=30)
        output = result.stdout + result.stderr
        if not windows or args:
            assert (result.returncode == 0) == ok, output
        elif ok:
            assert "Installed build" in output or "Already up to date" in output, output
        else:
            assert "Installed build" not in output, output
        return output
    def release(build, data):
        meta.write_bytes(f"{build} {target} {sha256(data).hexdigest()}\n".encode())
    make(exe, 11)
    old = exe.read_bytes()
    release(11, old)
    assert "Already up to date" in run()
    for version in [10, 11]:
        release(version, b"other")
        run("--check", ok=False)
    meta.write_bytes(b"garbage")
    run("--check", ok=False)
    release(12, b"other")
    assert "available" in run("--check")
    run(ok=False)  # missing download
    candidate.write_bytes(b"short")
    run(ok=False)
    make(candidate, 13)
    release(12, candidate.read_bytes())
    run(ok=False)  # valid digest, wrong build
    make(candidate, 12, 1)
    release(12, candidate.read_bytes())
    run(ok=False)  # candidate cannot read
    assert exe.read_bytes() == old and not previous.exists()
    make(candidate, 12)
    release(12, candidate.read_bytes())
    lock = Path(str(exe)+".update-lock")
    lock.mkdir()
    run(ok=False)
    assert exe.read_bytes() == old and not previous.exists()
    lock.rmdir()
    previous.mkdir()
    run(ok=False)
    assert exe.read_bytes() == old
    previous.rmdir()
    run()
    assert exe.read_bytes() == candidate.read_bytes() and previous.read_bytes() == old
    assert "Already up to date" in run()
    assert not lock.exists()
    print("Update checks passed", target)
    os.chdir(root)
