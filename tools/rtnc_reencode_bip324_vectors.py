import ast
import hashlib
import importlib.util
import json
import re
import subprocess
from pathlib import Path

reference_repo = Path.home() / "RTNC/bip324-reference"
reference_file = reference_repo / "bip-0324/reference.py"

expected_revision = "01b72c1d9261c9c8fef2708387824180c217ee4f"
expected_hash = "cb074b4e64bcb096ff4a2f1ee3a0580c383bb1d02662b7dccdd4968bc6b7af4f"

revision = subprocess.check_output(
    ["git", "-C", str(reference_repo), "rev-parse", "HEAD"],
    text=True
).strip()

assert revision == expected_revision

assert hashlib.sha256(
    reference_file.read_bytes()
).hexdigest() == expected_hash

spec = importlib.util.spec_from_file_location(
    "bip324_reference",
    reference_file
)

ref = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ref)

BTC_MAGIC = bytes.fromhex("f9beb4d9")
RTNC_MAGIC = bytes.fromhex("52544e43")

assert ref.NETWORK_MAGIC == BTC_MAGIC

p = Path("src/test/bip324_tests.cpp")
source = p.read_text()

upstream = subprocess.check_output(
    ["git", "show", "v30.2:src/test/bip324_tests.cpp"],
    text=True
)

assert source == upstream, "Unexpected existing test changes."

pattern = re.compile(
    r"^    TestBIP324PacketVector\(\s*(.*?)\);",
    re.MULTILINE | re.DOTALL
)

matches = list(pattern.finditer(source))

assert matches, "No packet vectors found."

def calculate(args, network_magic):
    (
        index,
        private_key,
        ellswift_ours,
        ellswift_theirs,
        initiating,
        contents,
        multiplier,
        aad,
        ignore,
    ) = args[:9]

    ref.NETWORK_MAGIC = network_magic

    secret = ref.v2_ecdh(
        bytes.fromhex(private_key),
        bytes.fromhex(ellswift_theirs),
        bytes.fromhex(ellswift_ours),
        initiating
    )

    peer = ref.initialize_v2_transport(
        secret, initiating
    )

    # Reproduce the original packet sequence.
    for _ in range(index):
        ref.v2_enc_packet(
            peer, b"", b"", ignore=True
        )

    ciphertext = ref.v2_enc_packet(
        peer,
        bytes.fromhex(contents) * multiplier,
        bytes.fromhex(aad),
        ignore
    )

    return (
        peer["send_garbage_terminator"].hex(),
        peer["recv_garbage_terminator"].hex(),
        peer["session_id"].hex(),
        ciphertext.hex() if args[12] else "",
        ciphertext[-len(bytes.fromhex(args[13])):].hex()
            if args[13] else "",
    )

def format_arg(value):
    if isinstance(value, bool):
        return "true" if value else "false"

    if isinstance(value, int):
        return str(value)

    return json.dumps(value)

replacements = []
total = len(matches)

print("Reference revision:", revision, flush=True)
print("Bitcoin network magic:", BTC_MAGIC.hex(), flush=True)
print("RTNC network magic:", RTNC_MAGIC.hex(), flush=True)
print("Packet vectors found:", total, flush=True)

for number, match in enumerate(matches, 1):
    arguments = re.sub(
        r"\b(true|false)\b",
        lambda m: "True" if m[0] == "true" else "False",
        match[1]
    )

    args = ast.literal_eval("(" + arguments + ")")

    assert len(args) == 14

    original = tuple(args[9:])

    # Verify the independent implementation against Bitcoin.
    bitcoin_result = calculate(args, BTC_MAGIC)

    assert bitcoin_result == original, (
        f"Bitcoin reference mismatch in vector {number}"
    )

    # Independently generate RTNC's expected results.
    rtnc_result = calculate(args, RTNC_MAGIC)

    assert rtnc_result != original

    assert all(
        len(old) == len(new)
        for old, new in zip(original, rtnc_result)
    )

    updated = tuple(args[:9]) + rtnc_result

    replacement = (
        "    TestBIP324PacketVector(\n        " +
        ",\n        ".join(
            format_arg(value) for value in updated
        ) +
        ");"
    )

    replacements.append(replacement)

    print(
        f"Vector {number}/{total}: "
        "Bitcoin verified | RTNC generated",
        flush=True
    )

# Update fixtures only after every original vector passes.
iterator = iter(replacements)

updated_source = pattern.sub(
    lambda match: next(iterator),
    source
)

old_comment = (
    "    // BIP324 key derivation uses network magic in the HKDF process. "
    "We use mainnet params here\n"
    "    // as that is what the test vectors are written for."
)

new_comment = (
    "    // BIP324 key derivation includes RTNC mainnet network magic.\n"
    "    // Original Bitcoin vectors independently verified before conversion.\n"
    f"    // BIP324 reference revision: {revision}\n"
    "    // Generator: tools/rtnc_reencode_bip324_vectors.py"
)

assert updated_source.count(old_comment) == 1

updated_source = updated_source.replace(
    old_comment, new_comment, 1
)

p.write_text(updated_source)

print()
print("Original Bitcoin vectors verified:", total)
print("RTNC packet vectors generated:", total)
print("All original encryption inputs preserved.")
print("All tampering and decryption assertions preserved.")
print("Production encryption code unchanged.")
print("VECTOR GENERATION PASSED")
