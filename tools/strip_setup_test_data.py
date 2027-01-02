#!/usr/bin/env python3
"""Remove memory-card and save-state data from player setup kits."""
import hashlib
import os
from pathlib import Path
import sys
import tempfile
import zipfile

CARD_SUFFIXES = ('.mcd', '.mcr', '.psxstate', '.pst')


def forbidden(name):
    return name.rstrip('/').lower().endswith(CARD_SUFFIXES)


def inventory(path):
    with zipfile.ZipFile(path) as archive:
        names = archive.namelist()
        if len(names) != len(set(names)):
            raise RuntimeError('Duplicate setup member names')
        bad = archive.testzip()
        if bad:
            raise RuntimeError('Damaged setup member: ' + bad)
        return {entry.filename: hashlib.sha256(archive.read(entry)).hexdigest()
                for entry in archive.infolist() if not entry.is_dir()}


def clean(path):
    path = Path(path)
    before = inventory(path)
    with zipfile.ZipFile(path) as archive:
        remove = [name for name in archive.namelist() if forbidden(name)]
    if not remove:
        print('Setup payload verified: 0 card/state members removed; {} other files unchanged'.format(len(before)))
        return
    expected = {name: digest for name, digest in before.items() if not forbidden(name)}
    descriptor, temporary = tempfile.mkstemp(prefix=path.name + '.', suffix='.zip', dir=path.parent)
    os.close(descriptor)
    try:
        with zipfile.ZipFile(path) as source, zipfile.ZipFile(temporary, 'w') as target:
            target.comment = source.comment
            for entry in source.infolist():
                if not forbidden(entry.filename):
                    target.writestr(entry, source.read(entry))
        after = inventory(temporary)
        with zipfile.ZipFile(temporary) as archive:
            if any(forbidden(name) for name in archive.namelist()):
                raise RuntimeError('Memory-card or save-state data remain in setup kit')
        if after != expected:
            raise RuntimeError('Setup files changed while removing card/state data')
        os.chmod(temporary, path.stat().st_mode)
        os.replace(temporary, path)
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)
    print('Setup payload verified: {} card/state members removed; {} other files unchanged'.format(len(remove), len(after)))


if __name__ == '__main__':
    clean(Path(sys.argv[1]))
