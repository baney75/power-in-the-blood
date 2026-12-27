"""Exercise the real helper and launcher against an isolated release directory."""
from contextlib import chdir
from hashlib import sha256
from pathlib import Path
from tempfile import TemporaryDirectory
import os, subprocess, sys, shutil, time

windows = os.name == "nt"
target = "power-windows-x64.exe" if windows else "power-mac-arm64"
root = Path.cwd()
with TemporaryDirectory(prefix="pib 'test' ") as folder, chdir(folder):
    d = Path(folder)
    shutil.copytree(root / "update", "update")
    exe = d / ("pib.exe" if windows else "pib")
    previous = Path(str(exe)+".previous")
    candidate, meta = Path(target), Path(target+".release")
    # Replace only the transport. No production environment or URL override.
    if windows:
        path = Path("update/windows.ps1")
        s = path.read_text()
        path.write_text(s[:s.index("function Fetch")] +
            """function Fetch($name,$limit) {
        if ([IO.File]::Exists('pause') -and ($limit -gt 256 -or [IO.File]::Exists('swap-mode'))) {
            [IO.File]::WriteAllText('entered','')
            while ([IO.File]::Exists('pause')) { [Threading.Thread]::Sleep(20) }
        }
        return ,([IO.File]::ReadAllBytes($name))
    }
    """ +
            s[s.index("function Hash"):])
    else:
        path = Path("update/unix.sh")
        path.write_text(path.read_text().replace("PATH=/usr/bin", "PATH=.:/usr/bin").replace(
            'mv -f "$lock/old" "$exe.previous"', 'mv -f "$lock/old" "$exe.previous"\nif [ -f change ]; then cp change "$exe"; fi'))
        Path("curl").write_text('''#!/bin/sh
while [ "$1" != -o ]; do shift; done
if [ "${3##*.}" != release ] && [ -f pause ]; then touch entered; while [ -f pause ]; do sleep .02; done; fi
if [ -f truncate ] && [ "${3##*.}" != release ]; then head -c 100 "${3##*/}"; exit 18; fi
cat "${3##*/}"
''')
        Path("curl").chmod(0o755)
    Path("test.c").write_text('''#include "update.c"
int main(int argc, char **argv) {
  if (!strcmp(argv[1], "--build")) { pib_update(0); if (PIB_BAD==3) pib_update(0); return PIB_BAD == 2; }
  if (!strcmp(argv[1], "john")) { puts("For God so loved the world"); return PIB_BAD == 1; }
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
    def test_rejected_update(reason):
        output = run(ok=False)
        assert reason in output, output
        assert exe.read_bytes() == old and not previous.exists()
        assert not Path(str(exe)+".update-lock").exists()
        assert not list(d.glob("pib.exe.*.exe"))
    release(11, old)
    assert "Already up to date" in run()
    for version in [10, 11]:
        release(version, b"other")
        run("--check", ok=False)
    meta.write_bytes(b"garbage")
    run("--check", ok=False)
    release(12, b"other")
    valid = meta.read_bytes()
    for malformed in [valid.replace(target.encode(), b"power-other"), valid + b"\n", valid + valid]:
        meta.write_bytes(malformed)
        run("--check", ok=False)
    meta.write_bytes(valid)
    assert "available" in run("--check")
    run(ok=False)  # missing download
    candidate.write_bytes(b"short")
    test_rejected_update("Download checksum mismatch")
    make(candidate, 13)
    release(12, candidate.read_bytes())
    run(ok=False)  # valid digest, wrong build
    make(candidate, 12, 2)
    release(12, candidate.read_bytes())
    run(ok=False)  # correct identity printed, failing exit
    make(candidate, 12, 3)
    release(12, candidate.read_bytes())
    test_rejected_update("Wrong reader")  # duplicated identity
    if not windows:
        candidate.write_bytes(b'#!/bin/sh\ntouch ran\necho "12 power-mac-arm64"\n')
        release(12, candidate.read_bytes())
        test_rejected_update("Wrong executable format")
        assert not Path("ran").exists()
        candidate.write_bytes(b"x"*8388610)
        release(12, candidate.read_bytes())
        run(ok=False)
        meta.write_bytes(b"x"*1000)
        run("--check", ok=False)
    make(candidate, 12, 1)
    release(12, candidate.read_bytes())
    run(ok=False)  # candidate cannot read
    assert exe.read_bytes() == old and not previous.exists()
    make(candidate, 12)
    release(12, candidate.read_bytes())
    if not windows:
        Path("truncate").touch()
        run(ok=False)
        Path("truncate").unlink()
        assert exe.read_bytes() == old and not previous.exists()
    lock = Path(str(exe)+".update-lock")
    lock.mkdir()
    run(ok=False)
    assert exe.read_bytes() == old and not previous.exists()
    lock.rmdir()
    previous.mkdir()
    run(ok=False)
    assert exe.read_bytes() == old
    previous.rmdir()
    if windows:
        # Withhold activation until a replacement has changed the on-disk identity.
        swap = Path("swap.exe")
        make(swap, 11, 1)
        Path("swap-mode").touch()
        Path("pause").touch()
        started = subprocess.Popen([exe, "update"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        try:
            assert started.wait(timeout=15) == 0
            replacement = swap.read_bytes()
            os.replace(swap, exe)
        finally:
            Path("pause").unlink()
        Path("swap-mode").unlink()
        assert b"Installation changed" in started.communicate(timeout=30)[0]
        assert exe.read_bytes() == replacement != old and not previous.exists()
        exe.write_bytes(old)
        Path("entered").unlink(missing_ok=True)
    else:
        Path("change").write_bytes(b"intervening installation")
        run(ok=False)
        assert exe.read_bytes() == Path("change").read_bytes()
        Path("change").unlink()
        exe.write_bytes(old)
    # Hold the first helper inside its locked download while a second tries to enter.
    Path("pause").touch()
    first = subprocess.Popen([exe, "update"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    try:
        for _ in range(500):
            if Path("entered").exists(): break
            time.sleep(.02)
        assert Path("entered").exists()
        run(ok=False)
        assert exe.read_bytes() == old
    finally:
        Path("pause").unlink()
        output = first.communicate(timeout=30)[0]
    assert b"Installed build" in output, output
    assert exe.read_bytes() == candidate.read_bytes() and previous.read_bytes() == old
    assert "Already up to date" in run()
    assert not lock.exists()
    print("Update checks passed", target)
