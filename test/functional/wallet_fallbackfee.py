#!/usr/bin/env python3
# Copyright (c) 2017-2022 The Bitcoin Core developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Test wallet replace-by-fee capabilities in conjunction with the fallbackfee."""

from decimal import Decimal

from test_framework.blocktools import COINBASE_MATURITY
from test_framework.test_framework import BitcoinTestFramework
from test_framework.util import assert_equal, assert_raises_rpc_error

class WalletRBFTest(BitcoinTestFramework):
    def set_test_params(self):
        self.num_nodes = 1
        self.setup_clean_chain = True

    def skip_test_if_missing_module(self):
        self.skip_if_no_wallet()

    def run_test(self):
        # Exercise the binary default, without the framework's fallback override.
        self.stop_node(0)
        config = self.nodes[0].bitcoinconf
        text = config.read_text()
        override = "fallbackfee=0.0002\n"
        assert text.count(override) == 1
        config.write_text(text.replace(override, "", 1))
        self.start_node(0)

        expected_rate = Decimal("0.00001000")
        assert_equal(self.nodes[0].getmempoolinfo()["minrelaytxfee"], expected_rate)
        assert_equal(self.nodes[0].getmininginfo()["blockmintxfee"], expected_rate)

        self.generate(self.nodes[0], COINBASE_MATURITY + 1)
        assert "errors" in self.nodes[0].estimatesmartfee(6)

        # sending a transaction without fee estimations must be possible by default on regtest
        txid = self.nodes[0].sendtoaddress(self.nodes[0].getnewaddress(), 1)
        tx = self.nodes[0].gettransaction(txid)
        decoded = self.nodes[0].decoderawtransaction(tx["hex"])
        expected_fee = Decimal(decoded["vsize"]) * expected_rate / 1000
        assert_equal(-tx["fee"], expected_fee)

        # test sending a tx with disabled fallback fee (must fail)
        self.restart_node(0, extra_args=["-fallbackfee=0"])
        assert_raises_rpc_error(-6, "Fee estimation failed", lambda: self.nodes[0].sendtoaddress(self.nodes[0].getnewaddress(), 1))
        assert_raises_rpc_error(-4, "Fee estimation failed", lambda: self.nodes[0].fundrawtransaction(self.nodes[0].createrawtransaction([], {self.nodes[0].getnewaddress(): 1})))
        assert_raises_rpc_error(-6, "Fee estimation failed", lambda: self.nodes[0].sendmany("", {self.nodes[0].getnewaddress(): 1}))

if __name__ == '__main__':
    WalletRBFTest(__file__).main()
