"""Assemble and verify the encrypted terrain ZIP. Requires only Python 3."""
from pathlib import Path
import argparse
import hashlib

HERE = Path(__file__).resolve().parent
NAME = "StarCraft-1.5-Terrain.zip"

def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('destination', type=Path, help="Directory outside the project for the joined ZIP")
    args = cli.parse_args()
    target = args.destination.expanduser().resolve() / NAME
    if HERE.parents[1] in target.parents:
        cli.error('Choose an output directory outside Project.')
    if target.exists():
        cli.error('Output already exists. Choose an empty directory.')
    hashes = {}
    for row in (HERE / 'SHA256SUMS').read_text(encoding='ascii').splitlines():
        digest, name = row.split('  ')
        if name in hashes:
            cli.error('Duplicate checksum entry.')
        hashes[name] = digest
    final = hashes.pop(NAME)
    parts = [NAME + '.%03d' % n for n in range(1, len(hashes) + 1)]
    if not parts or set(parts) != hashes.keys():
        cli.error('Invalid list of parts.')
    target.parent.mkdir(parents=True, exist_ok=True)
    total = hashlib.sha256()
    created = False
    try:
        with target.open('xb') as out:
            created = True
            for name in parts:
                part = hashlib.sha256()
                with (HERE / name).open('rb') as source:
                    for data in iter(lambda: source.read(1024 * 1024), b''):
                        part.update(data)
                        total.update(data)
                        out.write(data)
                if part.hexdigest() != hashes[name]:
                    raise ValueError('Checksum mismatch for ' + name)
            if total.hexdigest() != final:
                raise ValueError('Joined archive checksum mismatch.')
    except BaseException:
        if created:
            target.unlink()
        raise
    print('Verified %d parts and the joined archive.' % len(parts))
    print(target)

if __name__ == '__main__':
    main()
