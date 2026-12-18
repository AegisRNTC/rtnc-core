import hashlib
import re
from pathlib import Path

ALPHABET = "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz"

EXT_VERSIONS = {
    bytes.fromhex("0488b21e"): bytes.fromhex("02042a35"),
    bytes.fromhex("0488ade4"): bytes.fromhex("020425fb"),
}

LEGACY_VERSIONS = {
    b"\x00": bytes.fromhex("0dc5"),
    b"\x05": bytes.fromhex("0dc2"),
    b"\x80": bytes.fromhex("5280"),
}

def checksum(payload):
    return hashlib.sha256(
        hashlib.sha256(payload).digest()
    ).digest()[:4]

def decode58(encoded):
    number = 0
    for char in encoded:
        number = number * 58 + ALPHABET.index(char)

    zeros = len(encoded) - len(encoded.lstrip("1"))

    return (
        b"\x00" * zeros +
        number.to_bytes((number.bit_length() + 7) // 8, "big")
    )

def encode58(raw):
    number = int.from_bytes(raw, "big")
    result = ""

    while number:
        number, remainder = divmod(number, 58)
        result = ALPHABET[remainder] + result

    return "1" * (len(raw) - len(raw.lstrip(b"\0"))) + result

def translate(encoded, versions, width, malformed=False):
    raw = decode58(encoded)

    assert len(raw) > width + 4

    payload, original_checksum = raw[:-4], raw[-4:]
    version = payload[:width]

    if version not in versions:
        assert malformed, "Unexpected version bytes"
        return None

    expected_checksum = checksum(payload)

    if not malformed:
        assert original_checksum == expected_checksum

    new_payload = versions[version] + payload[width:]
    new_checksum = checksum(new_payload)

    # Retain deliberately corrupted checksums in negative fixtures.
    if malformed:
        new_checksum = bytes(
            new ^ old ^ expected
            for new, old, expected in zip(
                new_checksum, original_checksum, expected_checksum
            )
        )

    converted = encode58(new_payload + new_checksum)

    assert decode58(converted)[:-4] == new_payload

    return converted

# BIP32 valid derivation vectors.
bip_path = Path("src/test/bip32_tests.cpp")
bip = bip_path.read_text()

marker = "const std::vector<std::string> TEST5 = {"

assert bip.count(marker) == 1

valid_section, invalid_section = bip.split(marker, 1)

pattern = re.compile(r'"((?:xpub|xprv)[1-9A-HJ-NP-Za-km-z]+)"')

original_valid = pattern.findall(valid_section)

assert len(original_valid) == 34, "Unexpected BIP32 vector count"

valid_section = pattern.sub(
    lambda m: '"' + translate(m.group(1), EXT_VERSIONS, 4) + '"',
    valid_section
)

end = invalid_section.index("\n};")
original_invalid_section = invalid_section[:end]

original_invalid = re.findall(
    r'"([1-9A-HJ-NP-Za-km-z]+)"',
    original_invalid_section
)

assert len(original_invalid) == 16

converted_invalid = []

for item in original_invalid:
    converted = translate(item, EXT_VERSIONS, 4, malformed=True)

    if converted is not None:
        converted_invalid.append(converted)

assert len(converted_invalid) == 14

# Retain original invalid keys, add equivalent malformed RTNC keys,
# and add original valid Bitcoin extended keys as foreign-key rejection tests.
extra = converted_invalid + original_valid

expanded = original_invalid_section.rstrip().rstrip(",") + ",\n"

expanded += "\n".join(f'    "{item}",' for item in extra)

bip_new = (
    valid_section + marker + expanded +
    invalid_section[end:]
)

# Key tests: preserve the underlying scalars and address hashes.
key_path = Path("src/test/key_tests.cpp")
key_source = key_path.read_text()

names = {
    "strSecret1", "strSecret2",
    "strSecret1C", "strSecret2C",
    "addr1", "addr2", "addr1C", "addr2C",
    "strAddressBad"
}

literal_pattern = re.compile(
    r'static const std::string (\w+) = "([1-9A-HJ-NP-Za-km-z]+)";'
)

found = set()

def replace_key_literal(match):
    name, encoded = match.groups()

    if name not in names:
        return match.group()

    found.add(name)

    converted = translate(encoded, LEGACY_VERSIONS, 1)

    return f'static const std::string {name} = "{converted}";'

key_new = literal_pattern.sub(replace_key_literal, key_source)

assert found == names, "Unexpected key test constants"

# Bloom filter test: preserve the private key and its corresponding public key.
bloom_path = Path("src/test/bloom_tests.cpp")
bloom = bloom_path.read_text()

old_bloom_key = "5Kg1gnAjaLfKiwhhPpGS3QfRg2m6awQvaj98JCZBZQ5SuS2F15C"

assert bloom.count(old_bloom_key) == 1

bloom_new = bloom.replace(
    old_bloom_key,
    translate(old_bloom_key, LEGACY_VERSIONS, 1),
    1
)

# Only write after every validation check has passed.
bip_path.write_text(bip_new)
key_path.write_text(key_new)
bloom_path.write_text(bloom_new)

print("BIP32 valid vectors converted:", len(original_valid))
print("Original BIP32 malformed vectors retained:", len(original_invalid))
print("RTNC malformed BIP32 variants added:", len(converted_invalid))
print("Foreign Bitcoin extended-key rejection vectors added:", len(original_valid))
print("Key test fixtures converted:", len(found))
print("Bloom filter private key converted: 1")
print("Underlying cryptographic payloads preserved.")
