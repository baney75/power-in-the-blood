"""Run the Linux reader offline and exercise a one-bit error in each data set."""
import ast
import subprocess
import sys
import tempfile
from pathlib import Path


if not __debug__:
    raise SystemExit("Run without Python optimization so all checks execute")


def run(path, args, code=0):
    cmd = ["bwrap", "--unshare-net", "--ro-bind", str(path), "/pib", "--chdir", "/",
           "--clearenv", "/pib", *args.split()]
    result = subprocess.run(cmd, capture_output=True, timeout=12)
    assert result.returncode == code, (args, result.returncode, result.stderr[:100])
    return result.stdout


reader = Path(sys.argv[1]).resolve()
john = run(reader, "understand John 3:16")
assert john.index(b"For God so loved") < john.index(b"Reading (summary)") < john.index(b"Chrysostom")
assert b"John 3:16  ->  Romans 5:8" in john and b"See also  Genesis 22:2" in john
assert john.count(b"See also") == 3 and b"See also  Romans 5:8" not in john
guide = run(reader, "organize recover")
for exe in (b"./pib", rb".\pib.exe"):
    assert exe + b" organize check" in guide and exe + b" John 3:16" in guide
assert b"CRC-32" in run(reader, "organize --plain check")
for query in ["organize recover", "understand logos", "understand H7965", "understand --ascii G25"]:
    assert run(reader, query)
for query in ["organize wrong", "understand G1", "understand John 3:999", "understand Matt 17:21"]:
    run(reader, query, 1)

data = reader.read_bytes()
with tempfile.TemporaryDirectory() as tmp:
    for name in ("bible", "links"):
        literal = Path(f"power/{name}.blood").read_text().split(" = ", 1)[1]
        blob = ast.literal_eval(literal)
        assert data.count(blob) == 1
        at = data.index(blob) + len(blob) // 2
        copy = Path(tmp) / name
        copy.write_bytes(data[:at] + bytes([data[at] ^ 1]) + data[at + 1:])
        copy.chmod(0o700)
        assert b"Damaged data" in run(copy, "organize check", 1)
print("Offline commands and both damage tests passed")
