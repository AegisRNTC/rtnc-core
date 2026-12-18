import hashlib
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path("test/functional").resolve()))
from test_framework.descriptors import descsum_create

p = Path("src/test/descriptor_tests.cpp")
source = p.read_text()

B58 = "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz"
B32 = "qpzry9x8gf2tvdw0s3jn54khce6mua7l"

STR = re.compile(r'"([^"\\]*(?:\\.[^"\\]*)*)"')
TOKEN = re.compile(
    r'(?<![A-Za-z0-9])[1-9A-HJ-NP-Za-km-z]{26,120}(?![A-Za-z0-9])'
)
ID = re.compile(
    r'/\*op_desc_id=\*/\s*uint256\{"([0-9a-f]{64})"\}'
)
DESC = re.compile(r'^[a-z0-9_]+\(')

versions = {
    0: 0x0DC5,
    5: 0x0DC2,
    128: 0x5280,
    0x0488B21E: 0x02042A35,
    0x0488ADE4: 0x020425FB,
}

def checksum(payload):
    return hashlib.sha256(
        hashlib.sha256(payload).digest()
    ).digest()[:4]

def decode58(token):
    n = 0
    for c in token:
        n = n * 58 + B58.index(c)
    return (
        b"\0" * (len(token) - len(token.lstrip("1"))) +
        n.to_bytes((n.bit_length() + 7) // 8, "big")
    )

def encode58(raw):
    n = int.from_bytes(raw, "big")
    out = ""
    while n:
        n, r = divmod(n, 58)
        out = B58[r] + out
    return "1" * (len(raw) - len(raw.lstrip(b"\0"))) + out

def convert_token(match):
    token = match[0]
    raw = decode58(token)

    allowed = {
        25: (0, 5),
        37: (128,),
        38: (128,),
        82: (0x0488B21E, 0x0488ADE4),
    }

    if len(raw) not in allowed:
        return token

    k = 4 if len(raw) == 82 else 1
    version = int.from_bytes(raw[:k], "big")

    if version not in allowed[len(raw)]:
        return token

    # Preserve deliberate checksum corruption.
    delta = bytes(
        a ^ b for a, b in zip(checksum(raw[:-4]), raw[-4:])
    )

    if any(delta) and not (
        token.startswith(("xpub", "xprv")) or
        (
            len(raw) in (37, 38) and
            token.startswith(("5", "K", "L"))
        )
    ):
        return token

    payload = (
        versions[version].to_bytes(4 if k == 4 else 2, "big") +
        raw[k:-4]
    )

    new_checksum = bytes(
        a ^ b for a, b in zip(checksum(payload), delta)
    )

    return encode58(payload + new_checksum)

def polymod(values):
    chk = 1
    generators = (
        0x3b6a57b2, 0x26508e6d, 0x1ea119fa,
        0x3d4233dd, 0x2a1462b3
    )

    for v in values:
        top = chk >> 25
        chk = ((chk & 0x1ffffff) << 5) ^ v
        for i, g in enumerate(generators):
            if (top >> i) & 1:
                chk ^= g
    return chk

def expand(hrp):
    return (
        [ord(c) >> 5 for c in hrp] +
        [0] +
        [ord(c) & 31 for c in hrp]
    )

def convert_bech32(match):
    values = [B32.index(c) for c in match[0][3:]]
    constant = 1 if values[0] == 0 else 0x2bc830a3

    assert polymod(expand("bc") + values) == constant

    data = values[:-6]
    result = polymod(
        expand("rtnc") + data + [0] * 6
    ) ^ constant

    return "rtnc1" + "".join(
        B32[x] for x in data + [
            (result >> (5 * (5 - i))) & 31
            for i in range(6)
        ]
    )

def convert_body(body):
    body = re.sub(
        r'(?<![A-Za-z0-9])bc1[qpzry9x8gf2tvdw0s3jn54khce6mua7l]{6,87}(?![A-Za-z0-9])',
        convert_bech32,
        body
    )
    return TOKEN.sub(convert_token, body)

def csum(body):
    return descsum_create(body).rsplit("#", 1)[1]

def descriptor_id(body):
    return hashlib.sha256(
        descsum_create(body).encode()
    ).digest()[::-1].hex()

start = source.index("BOOST_AUTO_TEST_CASE(descriptor_test)")
head, tail = source[:start], source[start:]

# Verify original valid checksums.
known = {}

for match in STR.finditer(tail):
    value = match[1]

    if DESC.match(value) and value.count("#") == 1:
        body, supplied = value.split("#")

        if (
            len(supplied) == 8 and
            body.isascii() and
            all(c in B32 for c in supplied) and
            csum(body) == supplied
        ):
            known[supplied] = csum(convert_body(body))

# Independently verify every original descriptor ID.
idmap = {}
idcount = 0

for match in ID.finditer(tail):
    a = tail.rfind("\n    Check(", 0, match.start())
    z = tail.find("\n    Check", match.end())

    assert a >= 0

    found = set()

    for value in STR.findall(
        tail[a:z if z != -1 else len(tail)]
    ):
        if not DESC.match(value):
            continue

        body = value.split("#")[0]

        variants = {
            body,
            body.replace("'", "h"),
            re.sub(
                r"(?<=[0-9*])h(?=[/\],)>;])",
                "'",
                body
            ),
        }

        for candidate in variants:
            if descriptor_id(candidate) == match[1]:
                found.add(candidate)

    assert len(found) == 1, (
        "Unverified descriptor ID", match[1]
    )

    idmap[match[1]] = descriptor_id(
        convert_body(found.pop())
    )
    idcount += 1

assert idcount == 35
assert len(known) == 6

def convert_string(match):
    value = match[1]
    body, separator, supplied = value.partition("#")

    if DESC.match(body) and separator:
        new_body = convert_body(body)

        if new_body == body:
            return match[0]

        if value.count("#") == 1 and len(supplied) == 8:
            old = csum(body)
            expected = csum(new_body)

            if supplied == old:
                supplied = expected

            elif supplied in known:
                supplied = known[supplied]

            elif all(c in B32 for c in supplied):
                supplied = "".join(
                    B32[
                        B32.index(a) ^
                        B32.index(o) ^
                        B32.index(n)
                    ]
                    for a, o, n in zip(
                        supplied, old, expected
                    )
                )

            if value.split("#")[1] != old:
                assert supplied != expected

        return '"' + new_body + separator + supplied + '"'

    return '"' + convert_body(value) + '"'

# Preserve and independently check expected checksum errors.
error_pattern = re.compile(
    r"Provided checksum '([^']+)' does not match computed checksum '([^']+)'"
)

lines = []
errors = 0

for line in tail.splitlines(keepends=True):
    error = error_pattern.search(line)
    updated = STR.sub(convert_string, line)

    if error:
        public = STR.findall(line)[1]
        body, supplied = public.rsplit("#", 1)

        assert (supplied, csum(body)) == error.groups()

        public = STR.findall(updated)[1]
        body, supplied = public.rsplit("#", 1)
        expected = csum(body)

        assert supplied != expected

        updated = error_pattern.sub(
            f"Provided checksum '{supplied}' does not match "
            f"computed checksum '{expected}'",
            updated
        )

        errors += 1

    lines.append(updated)

tail = "".join(lines)

tail = ID.sub(
    lambda m: m[0].replace(m[1], idmap[m[1]]),
    tail
)

assert errors == 3
assert head.count('desc.find("xpub",') == 2
assert head.count('xpub_regex("xpub') == 1

head = head.replace(
    'desc.find("xpub",',
    'desc.find("Rpub",'
).replace(
    'xpub_regex("xpub',
    'xpub_regex("Rpub'
)

# Write only after all verification checks succeed.
p.write_text(head + tail)

print("Verified descriptor ID assertions:", idcount)
print("Verified distinct descriptor checksums:", len(known))
print("Preserved checksum-error cases:", errors)
print("RTNC descriptor fixtures successfully converted.")
