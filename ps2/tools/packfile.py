"""(build 216) A pack: many files in one, as src/core/packfile.h reads it.

"PS2P", the count, then each file -- its path's length with the NUL (two
bytes), the path and its NUL, its size (four), its bytes and a NUL --
little-endian. tools/make_pack.py writes the one `make dist` links into the
game; the game's first start writes assets/art.pack, the pictures step's
files (assets/art/) in one (docs/first_start.md, "The pictures in one
file"), which the tools that list or check a game's files read here.
"""
import struct
from pathlib import Path

PICTURES = "art.pack"           # under assets/, in place of assets/art/


def pack_bytes(files):
    """The pack of FILES, (path, bytes) each, in their order."""
    files = list(files)
    blob = bytearray(b"PS2P")
    blob += struct.pack("<I", len(files))
    for path, data in files:
        name = path.encode("utf-8") + b"\0"
        blob += struct.pack("<H", len(name)) + name
        blob += struct.pack("<I", len(data)) + data + b"\0"
    return bytes(blob)


def unpack_bytes(blob):
    """{path: bytes} of a pack; ValueError when it is not a whole one."""
    if blob[:4] != b"PS2P" or len(blob) < 8:
        raise ValueError("not a pack")
    out = {}
    at = 8
    try:
        for _ in range(struct.unpack_from("<I", blob, 4)[0]):
            n, = struct.unpack_from("<H", blob, at)
            path = blob[at + 2:at + 1 + n].decode("utf-8")
            at += 2 + n
            size, = struct.unpack_from("<I", blob, at)
            at += 4
            if at + size + 1 > len(blob):
                raise ValueError("cut short")
            out[path] = bytes(blob[at:at + size])
            at += size + 1
    except struct.error:
        raise ValueError("cut short") from None
    return out


def pictures(assets):
    """{"assets/art/...": bytes} of the picture pack under ASSETS; empty
    when its pictures are files."""
    path = Path(assets) / PICTURES
    return unpack_bytes(path.read_bytes()) if path.is_file() else {}
