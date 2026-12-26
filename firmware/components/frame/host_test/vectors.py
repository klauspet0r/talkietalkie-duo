"""Second implementation of the frame, used to make and check the vectors in docs/PROTOCOL.md.
Needs the package `cryptography`. Run without arguments; it fails if the document differs."""

import struct
import sys
from pathlib import Path

from cryptography.hazmat.primitives.ciphers.aead import AESGCM
from cryptography.hazmat.primitives.hashes import SHA256
from cryptography.hazmat.primitives.kdf.hkdf import HKDF

SECRET = bytes(range(32))
SIZES = {"a2b": 32, "b2a": 32, "topic": 16, "radio": 8, "lan": 8, "pair": 4}
keys = {info: HKDF(SHA256(), size, b"talkietalkie-duo/1", info.encode()).derive(SECRET)
        for info, size in SIZES.items()}


def seal(kind, sender, message_id, nonce, body):
    header = struct.pack("<4sBcHQ", b"TTD1", kind, sender, 0, message_id) + nonce
    return header + AESGCM(keys["a2b" if sender == b"a" else "b2a"]).encrypt(nonce, body, header)


vectors = {info: key.hex() for info, key in keys.items()}
vectors["voice from a"] = seal(1, b"a", 1, bytes(range(12)), bytes.fromhex("0100000004000000" "7788")).hex()
vectors["confirmation from b"] = seal(2, b"b", 1, bytes(range(12, 24)), b"").hex()

document = (Path(__file__).parents[4] / "docs/PROTOCOL.md").read_text(encoding="utf-8")
missing = [name for name, value in vectors.items() if f"`{value}`" not in document]
for name, value in vectors.items():
    print(f"| {name} | `{value}` |")
if missing:
    sys.exit(f"Not in docs/PROTOCOL.md: {', '.join(missing)}")
