from hashlib import sha256
from pathlib import Path
root = Path(__file__).resolve().parents[1]
for line in (root/'PROTECTED-AUDIO-SHA256.txt').read_text().splitlines():
    digest, file = line.split()
    if sha256((root/file).read_bytes()).hexdigest() != digest:
        raise SystemExit('Protected source mismatch: '+file)
    print('OK: '+file)
