import json
import subprocess
import sys
import tempfile
from pathlib import Path

base = Path(__file__).resolve().parent / "manual"
commands = (base / "demo.jsonl").read_bytes()
expected = [json.loads(line) for line in (base / "expected.jsonl").read_bytes().splitlines()]
with tempfile.TemporaryDirectory() as data:
    def run(lines):
        proc = subprocess.run([str(Path(sys.argv[1]).resolve()), data], input=lines, stdout=subprocess.PIPE, check=True)
        return [json.loads(line) for line in proc.stdout.splitlines()]

    output = run(commands)
    assert len(output) == len(expected)
    for i, (actual, wanted) in enumerate(zip(output, expected), 1):
        diff = {k: (actual.get(k), v) for k,v in wanted.items() if k not in actual or actual[k]!=v}
        if diff:
            print(i, diff, actual.get("message"))
    assert all(all(k in a and a[k]==v for k,v in w.items()) for a,w in zip(output,expected))
    opened = run(b'{"op":"draft.open","draft_id":"D000001"}\n{"op":"draft.list"}\n')
    assert opened[0]["revision"] == 1 and opened[1]["ids"] == ["D000001"]
    print("PASS 21 manual commands and reopen")
