#!/usr/bin/env python3
"""Make sure that every installed version can unpack a Windows release zip.

Up to 1.6.25 the updater in the game gives up on a zip when a file fills its 64 KB
output buffer exactly as a 64 KB input block ends. Whether that happens depends on the
compressed bytes, so a zip that would fail is packed again with another compression level.

Usage: updatable_zip.py windows-x64-GeneralsXZH.zip
"""
import os
import struct
import sys
import zipfile
import zlib

BLOCK = 1 << 16


def failing_entries(path):
    """Names of the entries that the old updater cannot unpack."""
    failing = []
    with zipfile.ZipFile(path) as archive, open(path, "rb") as raw:
        for info in archive.infolist():
            if info.compress_type != zipfile.ZIP_DEFLATED:
                continue
            raw.seek(info.header_offset)
            header = raw.read(30)
            name_size, extra_size = struct.unpack("<HH", header[26:30])
            raw.seek(info.header_offset + 30 + name_size + extra_size)
            if not _old_updater_unpacks(raw, info.compress_size):
                failing.append(info.filename)
    return failing


def _old_updater_unpacks(raw, left):
    inflate = zlib.decompressobj(-zlib.MAX_WBITS)
    while left > 0 and not inflate.eof:
        data = raw.read(min(left, BLOCK))
        if not data:
            return False
        left -= len(data)
        while True:
            out = inflate.decompress(data, BLOCK)
            if not out and not data and not inflate.eof:
                return False  # zlib answers Z_BUF_ERROR here
            data = inflate.unconsumed_tail
            if len(out) < BLOCK or inflate.eof:
                break
    return True


def repack(source, target, level):
    with zipfile.ZipFile(source) as old, zipfile.ZipFile(target, "w") as new:
        for info in old.infolist():
            entry = zipfile.ZipInfo(info.filename, info.date_time)
            entry.external_attr = info.external_attr
            entry.compress_type = info.compress_type
            new.writestr(entry, old.read(info), compresslevel=level)


def main():
    path = sys.argv[1]
    failing = failing_entries(path)
    if not failing:
        print(f"{path}: every version can unpack it")
        return 0
    print(f"{path}: old versions cannot unpack {', '.join(failing)}, packing it again")
    candidate = path + ".repacked"
    for level in range(9, 0, -1):
        repack(path, candidate, level)
        if not failing_entries(candidate):
            os.replace(candidate, path)
            print(f"{path}: packed again with level {level}")
            return 0
    os.remove(candidate)
    print(f"{path}: no compression level works", file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main())
