#!/usr/bin/env python3
# Copyright 2026, Beezer contributors.
# Distributed under the terms of the MIT License.
"""Writes an LHA archive with stored (-lh0-) files and level-2 headers.

The lha of Linux distributions is lhasa, which cannot make archives; the
tests of Beezer's lha archiver take libbeezer/tests/data/archive.lzh instead,
made by this script from the files of libbeezer/libbeezer/Archiver.test.cpp (kFiles)
with their date there (2023-07-12 08:32 in Europe/Berlin):

    python3 libbeezer/tests/data/make-lzh.py libbeezer/tests/data/archive.lzh 1689143520 \
        a.txt=<file> dir/b.c=<file> dir/sub/c.png=<file>

Usage: make-lzh.py <archive> <unix time> <path in archive>=<file> ...
"""
import struct, sys, time

def crc16(data):
    crc = 0
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return crc

def entry(path, data, mtime):
    # level-2 header: 24 bytes, then the extended headers, each "type, data, size of the next"
    directory, _, name = path.rpartition("/")
    exts = [(0x00, b"\0\0"), (0x01, name.encode())]                          # header CRC, name
    if directory:
        exts.append((0x02, directory.encode().replace(b"/", b"\xff") + b"\xff"))  # directory
    body = bytearray()
    body += struct.pack("<H", 3 + len(exts[0][1]))
    for i, (kind, value) in enumerate(exts):
        following = 3 + len(exts[i + 1][1]) if i + 1 < len(exts) else 0
        body += bytes([kind]) + value + struct.pack("<H", following)
    total = 24 + len(body)
    hdr = bytearray(struct.pack("<H", total) + b"-lh0-" + struct.pack("<III", len(data), len(data), int(mtime))
                    + bytes([0x20, 2]) + struct.pack("<H", crc16(data)) + b"U") + body
    assert len(hdr) == total, (len(hdr), total)
    crc_at = 24 + 2 + 1                                                       # data of the CRC header
    hdr[crc_at:crc_at + 2] = struct.pack("<H", crc16(bytes(hdr)))
    return bytes(hdr) + data


def main():
    out, mtime = sys.argv[1], int(sys.argv[2])
    files = [a.split("=", 1) for a in sys.argv[3:]]
    blob = b"".join(entry(p, open(src, "rb").read(), mtime) for p, src in files) + b"\0"
    open(out, "wb").write(blob)

main()
