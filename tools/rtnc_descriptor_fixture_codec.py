import hashlib
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path("test/functional").resolve()))

from test_framework.descriptors import descsum_create, descsum_check

B58 = "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz"

VERSIONS = {
    bytes.fromhex("0488b21e"): bytes.fromhex("02042a35"),
    bytes.fromhex("0488ade4"): bytes.fromhex("020425fb"),
    bytes.fromhex("043587cf"): bytes.fromhex("02042a35"),
}

def checksum(payload):
    return hashlib.sha256(
        hashlib.sha256(payload).digest()
    ).digest()[:4]

def decode58(encoded):
    number = 0

    for char in encoded:
        number = number * 58 + B58.index(char)

    zeros = len(encoded) - len(encoded.lstrip("1"))

    return (
        bytes(zeros) +
        number.to_bytes((number.bit_length() + 7) // 8, "big")
    )

def encode58(raw):
    number = int.from_bytes(raw, "big")
    result = ""

    while number:
        number, remainder = divmod(number, 58)
        result = B58[remainder] + result

    return "1" * (len(raw) - len(raw.lstrip(b"\0"))) + result

def convert_extended(encoded):
    raw = decode58(encoded)

    assert len(raw) == 82

    payload, original_checksum = raw[:-4], raw[-4:]

    assert checksum(payload) == original_checksum
    assert payload[:4] in VERSIONS

    new_payload = VERSIONS[payload[:4]] + payload[4:]

    return encode58(new_payload + checksum(new_payload))

def convert_descriptor(desc):
    pattern = r"(?:xpub|xprv|tpub)[1-9A-HJ-NP-Za-km-z]+"

    has_checksum = "#" in desc

    if has_checksum:
        assert descsum_check(desc), "Original descriptor checksum invalid"
        body = desc.rsplit("#", 1)[0]
    else:
        body = desc

    result = re.sub(
        pattern,
        lambda m: convert_extended(m.group()),
        body
    )

    assert result != body

    return descsum_create(result) if has_checksum else result

def main():
    psbt_path = Path("src/wallet/test/psbt_wallet_tests.cpp")
    load_path = Path("src/wallet/test/walletload_tests.cpp")

    psbt = psbt_path.read_text()
    walletload = load_path.read_text()

    # Preserve transaction data and all existing PSBT expectations.
    old_keys = re.findall(
        r"xprv[1-9A-HJ-NP-Za-km-z]+",
        psbt
    )

    assert len(old_keys) == 5
    assert len(set(old_keys)) == 1

    psbt_new = psbt.replace(
        old_keys[0],
        convert_extended(old_keys[0])
    )

    # Keep the unknown-descriptor and incorrect-descriptor-ID tests.
    # Both now use valid RTNC extended key payloads.
    found = set()

    def replace_descriptor(match):
        name, desc = match.groups()
        found.add(name)

        return f'std::string {name} = "{convert_descriptor(desc)}";'

    walletload_new = re.sub(
        r'std::string (unknown_desc|desc) = "([^"]+)";',
        replace_descriptor,
        walletload
    )

    assert found == {"unknown_desc", "desc"}

    psbt_path.write_text(psbt_new)
    load_path.write_text(walletload_new)

    print("PSBT extended-key occurrences converted:", len(old_keys))
    print("Wallet-load descriptors converted:", len(found))
    print("Descriptor checksums independently recalculated.")
    print("Original transaction and PSBT payloads preserved.")

if __name__ == "__main__":
    main()
