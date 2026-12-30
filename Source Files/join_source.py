"""Join and verify the source ZIP beside this script. No password is required to join."""
from hashlib import sha256
from pathlib import Path
from tempfile import NamedTemporaryFile

HERE = Path(__file__).resolve().parent
ZIP = HERE / "Warcraft-III-v1.31.zip"
EXPECTED = "399b20865d1f23308d5a0b228dd94b9c48984aa81c533e4286d6e5b2316d1423"


def join():
    if ZIP.exists():
        raise SystemExit(f"Move the existing {ZIP.name} before joining.")
    lines = (HERE / "SHA256SUMS").read_text(encoding="ascii").splitlines()
    if len(lines) != 320:
        raise SystemExit("Expected 320 entries in SHA256SUMS.")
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
