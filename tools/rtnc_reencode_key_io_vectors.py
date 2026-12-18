import hashlib
import json
import subprocess
from pathlib import Path

VALID = Path("src/test/data/key_io_valid.json")
INVALID = Path("src/test/data/key_io_invalid.json")

B58 = "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz"
B32 = "qpzry9x8gf2tvdw0s3jn54khce6mua7l"

BTC = {
    "main":     (0, 5, 128, "bc"),
    "test":     (111, 196, 239, "tb"),
    "testnet4": (111, 196, 239, "tb"),
    "signet":   (111, 196, 239, "tb"),
    "regtest":  (111, 196, 239, "bcrt"),
}

RTNC = {
    "main":     (0x0DC5, 0x0DC2, 0x5280, "rtnc"),
    "test":     (0x1CF3, 0x1CF6, 0x5281, "rtnct"),
    "testnet4": (0x15A2, 0x15A4, 0x5282, "rtnct4"),
    "signet":   (0x1C63, 0x1C66, 0x5283, "rtncs"),
    "regtest":  (0x1BD3, 0x1BD6, 0x5284, "rtncr"),
}

def base58check(payload):
    checksum = hashlib.sha256(
        hashlib.sha256(payload).digest()
    ).digest()[:4]

    raw = payload + checksum
    number = int.from_bytes(raw, "big")
    result = ""

    while number:
        number, remainder = divmod(number, 58)
        result = B58[remainder] + result

    return "1" * (len(raw) - len(raw.lstrip(b"\0"))) + result

def polymod(values):
    generators = [
        0x3B6A57B2,
        0x26508E6D,
        0x1EA119FA,
        0x3D4233DD,
        0x2A1462B3,
    ]

    checksum = 1

    for value in values:
        top = checksum >> 25
        checksum = ((checksum & 0x1FFFFFF) << 5) ^ value

        for i, generator in enumerate(generators):
            if (top >> i) & 1:
                checksum ^= generator

    return checksum

def segwit_address(hrp, version, program):
    data = [version]
    accumulator = 0
    bits = 0

    for byte in program:
        accumulator = (accumulator << 8) | byte
        bits += 8

        while bits >= 5:
            bits -= 5
            data.append((accumulator >> bits) & 31)

    if bits:
        data.append((accumulator << (5 - bits)) & 31)

    expanded = (
        [ord(c) >> 5 for c in hrp] +
        [0] +
        [ord(c) & 31 for c in hrp]
    )

    constant = 1 if version == 0 else 0x2BC830A3

    checksum = polymod(expanded + data + [0] * 6) ^ constant

    return hrp + "1" + "".join(
        B32[v] for v in data +
        [(checksum >> (5 * (5 - i))) & 31 for i in range(6)]
    )

def encode(row, networks, width):
    payload = bytes.fromhex(row[1])
    meta = row[2]

    pkh, sh, wif, hrp = networks[meta["chain"]]

    if meta["isPrivkey"]:
        assert len(payload) == 32

        suffix = b"\x01" if meta["isCompressed"] else b""

        return base58check(
            wif.to_bytes(width, "big") + payload + suffix
        )

    if (
        len(payload) == 25 and
        payload[:3] == bytes.fromhex("76a914") and
        payload[-2:] == bytes.fromhex("88ac")
    ):
        return base58check(
            pkh.to_bytes(width, "big") + payload[3:-2]
        )

    if (
        len(payload) == 23 and
        payload[:2] == bytes.fromhex("a914") and
        payload[-1:] == bytes.fromhex("87")
    ):
        return base58check(
            sh.to_bytes(width, "big") + payload[2:-1]
        )

    opcode = payload[0]

    assert opcode == 0 or 0x51 <= opcode <= 0x60

    version = 0 if opcode == 0 else opcode - 0x50
    program = payload[2:]

    assert payload[1] == len(program)
    assert 2 <= len(program) <= 40

    if version == 0:
        assert len(program) in (20, 32)

    return segwit_address(hrp, version, program)

def upstream(path):
    return json.loads(subprocess.check_output(
        ["git", "show", f"v30.2:{path}"],
        text=True
    ))

original_valid = upstream(VALID.as_posix())
original_invalid = upstream(INVALID.as_posix())

converted = []

for index, row in enumerate(original_valid):
    assert encode(row, BTC, 1) == row[0], (
        f"Independent Bitcoin fixture verification failed: {index}"
    )

    converted.append([
        encode(row, RTNC, 2),
        *row[1:]
    ])

# Preserve the original valid Bitcoin addresses and keys
# as invalid RTNC encodings.
rejection_vectors = list(original_invalid)
seen = {row[0] for row in rejection_vectors}

for row in original_valid:
    if row[0] not in seen:
        rejection_vectors.append([row[0]])
        seen.add(row[0])

# Refuse to overwrite unexpected existing fixture changes.
assert json.loads(VALID.read_text()) in (original_valid, converted)
assert json.loads(INVALID.read_text()) in (
    original_invalid, rejection_vectors
)

assert len(converted) == len(original_valid)

assert all(
    before[1:] == after[1:]
    for before, after in zip(original_valid, converted)
)

VALID.write_text(json.dumps(converted, indent=4) + "\n")
INVALID.write_text(json.dumps(rejection_vectors, indent=4) + "\n")

print("Original Bitcoin fixtures independently verified:", len(original_valid))
print("RTNC valid fixtures generated:", len(converted))
print("RTNC rejection fixtures:", len(rejection_vectors))
print("All original payloads and metadata preserved.")
