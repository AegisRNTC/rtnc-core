#!/usr/bin/env python3
"""Two-node opt-in RTNC monetary synchronization and restart test."""

from decimal import Decimal
from pathlib import Path
import sys

from test_framework.test_framework import BitcoinTestFramework
from test_framework.util import assert_equal

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from rtnc_issuance_frozen_reference import Schedule


def atomic(value):
    amount = Decimal(str(value)) * 100_000_000
    assert_equal(amount, amount.to_integral_value())
    return int(amount)


class RTNCMonetarySyncTest(BitcoinTestFramework):
    def set_test_params(self):
        self.setup_clean_chain = True
        self.num_nodes = 2
        self.extra_args = [["-rtncmonetarytest=1"] for _ in range(2)]

    def check_agreement(self, height):
        self.sync_all()
        tips = []
        fingerprints = []
        for node in self.nodes:
            assert_equal(node.getblockcount(), height)
            tip = node.getbestblockhash()
            tips.append(tip)
            stats = node.gettxoutsetinfo()
            assert_equal(stats["bestblock"], tip)
            assert_equal(atomic(stats["total_amount"]),
                         self.reference.total(height))
            assert_equal(stats["txouts"], height)
            fingerprint = stats.get("hash_serialized_3") or stats.get("muhash")
            assert_equal(bool(fingerprint), True)
            fingerprints.append(fingerprint)
            template = node.getblocktemplate({"rules": ["segwit"]})
            assert_equal(template["height"], height + 1)
            assert_equal(template["coinbasevalue"],
                         self.reference.reward(height + 1))
            for h in range(1, height + 1):
                block = node.getblock(node.getblockhash(h), 2)
                assert_equal(len(block["tx"]), 1)
                outputs = block["tx"][0]["vout"]
                assert_equal(sum(atomic(v["value"]) for v in outputs),
                             self.reference.reward(h))
            assert_equal(node.verifychain(4, 0), True)
        assert_equal(tips[0], tips[1])
        assert_equal(fingerprints[0], fingerprints[1])
        self.log.info("Both nodes agree at height %d; supply %d atomic units",
                      height, self.reference.total(height))

    def run_test(self):
        self.reference = Schedule()
        descriptor = self.nodes[0].getdescriptorinfo("raw(51)")["descriptor"]

        self.log.info("Node 0 mines; node 1 receives and validates")
        self.generatetodescriptor(self.nodes[0], 3, descriptor)
        self.check_agreement(3)

        self.log.info("Node 1 mines; node 0 receives and validates")
        self.generatetodescriptor(self.nodes[1], 2, descriptor)
        self.check_agreement(5)

        self.log.info("Node 1 goes offline while node 0 mines")
        saved_tip = self.nodes[1].getbestblockhash()
        self.stop_node(1)
        self.generatetodescriptor(
            self.nodes[0], 4, descriptor, sync_fun=self.no_op)

        self.log.info("Restart node 1, verify its saved tip, then reconnect")
        self.start_node(1)
        assert_equal(self.nodes[1].getblockcount(), 5)
        assert_equal(self.nodes[1].getbestblockhash(), saved_tip)
        self.connect_nodes(0, 1)
        self.check_agreement(9)

        self.log.info("Restarted node mines blocks accepted by its peer")
        self.generatetodescriptor(self.nodes[1], 2, descriptor)
        self.check_agreement(11)

        self.log.info("Disconnect nodes and mine competing branches")
        self.disconnect_nodes(0, 1)
        for node in self.nodes:
            assert_equal(len(node.getpeerinfo()), 0)
        common_tip = self.nodes[0].getbestblockhash()
        assert_equal(self.nodes[1].getbestblockhash(), common_tip)

        losing_blocks = self.generatetodescriptor(
            self.nodes[0], 2, descriptor, sync_fun=self.no_op)
        other_descriptor = self.nodes[1].getdescriptorinfo("raw(52)")["descriptor"]
        winning_blocks = self.generatetodescriptor(
            self.nodes[1], 3, other_descriptor, sync_fun=self.no_op)

        assert_equal(self.nodes[0].getblockcount(), 13)
        assert_equal(self.nodes[1].getblockcount(), 14)
        assert_equal(self.nodes[0].getblockhash(11), common_tip)
        assert_equal(self.nodes[1].getblockhash(11), common_tip)
        assert_equal(losing_blocks[0] != winning_blocks[0], True)

        losing_txids = [
            self.nodes[0].getblock(block_hash, 2)["tx"][0]["txid"]
            for block_hash in losing_blocks
        ]
        losing_work = int(self.nodes[0].getblockheader(losing_blocks[-1])["chainwork"], 16)
        winning_work = int(self.nodes[1].getblockheader(winning_blocks[-1])["chainwork"], 16)
        assert_equal(winning_work > losing_work, True)

        self.log.info("Reconnect and verify reorganization to the higher-work branch")
        self.connect_nodes(0, 1)
        self.check_agreement(14)
        for node in self.nodes:
            assert_equal(node.getbestblockhash(), winning_blocks[-1])
            for txid in losing_txids:
                assert_equal(node.gettxout(txid, 0, True), None)

        self.log.info("Restart the reorganized node and verify monetary recovery")
        self.restart_node(0)
        assert_equal(self.nodes[0].getbestblockhash(), winning_blocks[-1])
        self.connect_nodes(0, 1)
        self.check_agreement(14)


if __name__ == "__main__":
    RTNCMonetarySyncTest(__file__).main()
