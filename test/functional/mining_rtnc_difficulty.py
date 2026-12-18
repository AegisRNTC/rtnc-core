#!/usr/bin/env python3
# Distributed under the MIT software license; see COPYING.
"""Check current RTNC regtest difficulty rules using integer arithmetic."""

from test_framework.test_framework import BitcoinTestFramework
from test_framework.util import assert_equal


def decode_target(bits):
    size = bits >> 24
    value = bits & 0x7fffff
    return value >> (8 * (3 - size)) if size <= 3 else value << (8 * (size - 3))


def encode_target(value):
    size = (value.bit_length() + 7) // 8
    compact = value << (8 * (3 - size)) if size <= 3 else value >> (8 * (size - 3))
    if compact & 0x800000:
        compact >>= 8
        size += 1
    return compact | (size << 24)


def expected_retarget(first, last):
    # Independent unlimited-size arithmetic; current regtest parameters.
    elapsed = max(86400 // 4, min(last["time"] - first["time"], 86400 * 4))
    target = decode_target(int(last["bits"], 16)) * elapsed // 86400
    return f"{encode_target(min(target, (1 << 255) - 1)):08x}"


class RTNCDifficultyTest(BitcoinTestFramework):
    def set_test_params(self):
        self.setup_clean_chain = True
        self.num_nodes = 1

    def run_test(self):
        node = self.nodes[0]
        address = node.get_deterministic_priv_key().address

        def header(height):
            return node.getblockheader(node.getblockhash(height))

        def mine_at(timestamp, count=1):
            node.setmocktime(timestamp)
            hashes = self.generatetoaddress(
                node, count, address, sync_fun=self.no_op)
            assert_equal(len(hashes), count)
            return node.getblockheader(hashes[-1])

        genesis = header(0)
        assert_equal(genesis["bits"], "207fffff")
        assert_equal(encode_target(decode_target(0x207fffff)), 0x207fffff)

        self.log.info("First boundary: fast mining makes difficulty four times harder")
        last = mine_at(genesis["time"] + 600, 143)
        assert_equal(last["height"], 143)
        hard = mine_at(last["time"])
        assert_equal(hard["height"], 144)
        assert_equal(hard["bits"], expected_retarget(genesis, last))
        assert_equal(hard["bits"], "201fffff")

        self.log.info("Exactly 1200 seconds does not permit minimum difficulty")
        exact = mine_at(hard["time"] + 1200)
        assert_equal(exact["bits"], hard["bits"])

        self.log.info("1201 seconds permits minimum difficulty")
        special = mine_at(exact["time"] + 1201)
        assert_equal(special["bits"], "207fffff")

        self.log.info("A prompt block restores the previous normal target")
        restored = mine_at(special["time"] + 1)
        assert_equal(restored["bits"], hard["bits"])

        self.log.info("Second boundary: sustained slow mining eases difficulty")
        last = restored
        while last["height"] < 287:
            last = mine_at(last["time"] + 1200)
            assert_equal(last["bits"], hard["bits"])
        slower = mine_at(last["time"] + 600)
        assert_equal(slower["height"], 288)
        assert_equal(slower["bits"], expected_retarget(hard, last))
        assert decode_target(int(hard["bits"], 16)) < decode_target(int(slower["bits"], 16))
        assert decode_target(int(slower["bits"], 16)) < decode_target(0x207fffff)

        self.log.info("Third boundary: long elapsed time saturates at the target limit")
        delayed = mine_at(slower["time"] + 4 * 86400 + 600)
        assert_equal(delayed["bits"], "207fffff")
        last = mine_at(delayed["time"], 142)
        assert_equal(last["height"], 431)
        assert_equal(last["bits"], slower["bits"])
        assert last["time"] - slower["time"] > 4 * 86400
        capped = mine_at(last["time"] + 1)
        assert_equal(capped["height"], 432)
        assert_equal(capped["bits"], expected_retarget(slower, last))
        assert_equal(capped["bits"], "207fffff")

        self.log.info("Verify the complete chain and preserve its tip across restart")
        assert node.verifychain(4, 0)
        tip = node.getbestblockhash()
        self.restart_node(0)
        assert_equal(node.getblockcount(), 432)
        assert_equal(node.getbestblockhash(), tip)
        assert_equal(header(432)["bits"], "207fffff")
        assert node.verifychain(4, 0)


if __name__ == "__main__":
    RTNCDifficultyTest(__file__).main()
