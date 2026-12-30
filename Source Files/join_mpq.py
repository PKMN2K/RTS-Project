"""Join and verify the converted MPQ ZIP beside this script. No password is required to join."""
from hashlib import sha256
from pathlib import Path
from tempfile import NamedTemporaryFile

HERE = Path(__file__).resolve().parent
ZIP = HERE / "Warcraft-III-MPQ.zip"
EXPECTED = "bbc362c6b4d4f83e7a12f1f9f959d2a5bb643f8a08fa246515d5a6157160b197"


def join():
    if ZIP.exists():
        raise SystemExit(f"Move the existing {ZIP.name} before joining.")
    lines = (HERE / "MPQSUMS").read_text(encoding="ascii").splitlines()
    if len(lines) != 252:
        raise SystemExit("Expected 252 entries in MPQSUMS.")
    digest = sha256()
    tmp = None
    try:
        with NamedTemporaryFile(dir=HERE, suffix=".partial", delete=False) as out:
            tmp = Path(out.name)
            for i, line in enumerate(lines, 1):
                expected, name = line.split()
                if name != f"{ZIP.name}.{i:03d}":
                    raise SystemExit(f"Unexpected filename on line {i}.")
                data = (HERE / name).read_bytes()
                if sha256(data).hexdigest() != expected:
                    raise SystemExit(f"Checksum mismatch for {name}. Download that part again.")
                out.write(data)
                digest.update(data)
        if digest.hexdigest() != EXPECTED:
            raise SystemExit("Combined archive checksum mismatch.")
        tmp.rename(ZIP)
        print(f"Verified {ZIP.name} ({ZIP.stat().st_size:,} bytes)")
    finally:
        if tmp is not None:
            tmp.unlink(missing_ok=True)


if __name__ == "__main__":
    join()
