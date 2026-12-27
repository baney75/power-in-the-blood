"""Run the Linux reader offline and exercise a one-bit error in each data set."""
import ast
import subprocess
import sys
import tempfile
from pathlib import Path


def run(path, args, code=0):
    cmd = ["bwrap", "--unshare-net", "--ro-bind", str(path), "/pib", "--chdir", "/",
           "--clearenv", "/pib", *args.split()]
    result = subprocess.run(cmd, capture_output=True, timeout=12)
    assert result.returncode == code, (args, result.returncode, result.stderr[:100])
    return result.stdout


reader = Path(sys.argv[1]).resolve()
assert b"Chrysostom" in run(reader, "understand John 3:16")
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
