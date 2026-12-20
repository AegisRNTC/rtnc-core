// Copyright (c) 2016-present The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <compressor.h>
#include <consensus/amount.h>
#include <consensus/issuance.h>
#include <consensus/tx_check.h>
#include <consensus/validation.h>
#include <primitives/transaction.h>
#include <script/script.h>
#include <policy/feerate.h>
#include <node/issuance_record.h>
#include <streams.h>

#include <initializer_list>
#include <limits>

#include <boost/test/unit_test.hpp>

BOOST_AUTO_TEST_SUITE(amount_tests)

BOOST_AUTO_TEST_CASE(MoneyRangeTest)
{
    BOOST_CHECK_EQUAL(MoneyRange(CAmount(-1)), false);
    BOOST_CHECK_EQUAL(MoneyRange(CAmount(0)), true);
    BOOST_CHECK_EQUAL(MoneyRange(CAmount(1)), true);
    BOOST_CHECK_EQUAL(MoneyRange(MAX_MONEY), true);
    BOOST_CHECK_EQUAL(MoneyRange(MAX_MONEY + CAmount(1)), false);
}

BOOST_AUTO_TEST_CASE(GetFeeTest)
{
    CFeeRate feeRate, altFeeRate;

    feeRate = CFeeRate(0);
    // Must always return 0
    BOOST_CHECK_EQUAL(feeRate.GetFee(0), CAmount(0));
    BOOST_CHECK_EQUAL(feeRate.GetFee(1e5), CAmount(0));

    feeRate = CFeeRate(1000);
    // Must always just return the arg
    BOOST_CHECK_EQUAL(feeRate.GetFee(0), CAmount(0));
    BOOST_CHECK_EQUAL(feeRate.GetFee(1), CAmount(1));
    BOOST_CHECK_EQUAL(feeRate.GetFee(121), CAmount(121));
    BOOST_CHECK_EQUAL(feeRate.GetFee(999), CAmount(999));
    BOOST_CHECK_EQUAL(feeRate.GetFee(1e3), CAmount(1e3));
    BOOST_CHECK_EQUAL(feeRate.GetFee(9e3), CAmount(9e3));

    feeRate = CFeeRate(-1000);
    // Must always just return -1 * arg
    BOOST_CHECK_EQUAL(feeRate.GetFee(0), CAmount(0));
    BOOST_CHECK_EQUAL(feeRate.GetFee(1), CAmount(-1));
    BOOST_CHECK_EQUAL(feeRate.GetFee(121), CAmount(-121));
    BOOST_CHECK_EQUAL(feeRate.GetFee(999), CAmount(-999));
    BOOST_CHECK_EQUAL(feeRate.GetFee(1e3), CAmount(-1e3));
    BOOST_CHECK_EQUAL(feeRate.GetFee(9e3), CAmount(-9e3));

    feeRate = CFeeRate(123);
    // Rounds up the result, if not integer
    BOOST_CHECK_EQUAL(feeRate.GetFee(0), CAmount(0));
    BOOST_CHECK_EQUAL(feeRate.GetFee(8), CAmount(1)); // Special case: returns 1 instead of 0
    BOOST_CHECK_EQUAL(feeRate.GetFee(9), CAmount(2));
    BOOST_CHECK_EQUAL(feeRate.GetFee(121), CAmount(15));
    BOOST_CHECK_EQUAL(feeRate.GetFee(122), CAmount(16));
    BOOST_CHECK_EQUAL(feeRate.GetFee(999), CAmount(123));
    BOOST_CHECK_EQUAL(feeRate.GetFee(1e3), CAmount(123));
    BOOST_CHECK_EQUAL(feeRate.GetFee(9e3), CAmount(1107));

    feeRate = CFeeRate(-123);
    // Truncates the result, if not integer
    BOOST_CHECK_EQUAL(feeRate.GetFee(0), CAmount(0));
    BOOST_CHECK_EQUAL(feeRate.GetFee(8), CAmount(-1)); // Special case: returns -1 instead of 0
    BOOST_CHECK_EQUAL(feeRate.GetFee(9), CAmount(-1));

    // check alternate constructor
    feeRate = CFeeRate(1000);
    altFeeRate = CFeeRate(feeRate);
    BOOST_CHECK_EQUAL(feeRate.GetFee(100), altFeeRate.GetFee(100));

    // Check full constructor
    BOOST_CHECK(CFeeRate(CAmount(-1), 0) == CFeeRate(0));
    BOOST_CHECK(CFeeRate(CAmount(0), 0) == CFeeRate(0));
    BOOST_CHECK(CFeeRate(CAmount(1), 0) == CFeeRate(0));
    BOOST_CHECK(CFeeRate(CAmount(1), -1000) == CFeeRate(0));
    // default value
    BOOST_CHECK(CFeeRate(CAmount(-1), 1000) == CFeeRate(-1));
    BOOST_CHECK(CFeeRate(CAmount(0), 1000) == CFeeRate(0));
    BOOST_CHECK(CFeeRate(CAmount(1), 1000) == CFeeRate(1));
    // Previously, precision was limited to three decimal digits
    // due to only supporting satoshis per kB, so CFeeRate(CAmount(1), 1001) was equal to CFeeRate(0)
    // Since #32750, higher precision is maintained.
    BOOST_CHECK(CFeeRate(CAmount(1), 1001) > CFeeRate(0) && CFeeRate(CAmount(1), 1001) < CFeeRate(1));
    BOOST_CHECK(CFeeRate(CAmount(2), 1001) > CFeeRate(1) && CFeeRate(CAmount(2), 1001) < CFeeRate(2));
    // some more integer checks
    BOOST_CHECK(CFeeRate(CAmount(26), 789) > CFeeRate(32) && CFeeRate(CAmount(26), 789) < CFeeRate(33));
    BOOST_CHECK(CFeeRate(CAmount(27), 789) > CFeeRate(34) && CFeeRate(CAmount(27), 789) < CFeeRate(35));
    // Maximum size in bytes, should not crash
    CFeeRate(MAX_MONEY, std::numeric_limits<int32_t>::max()).GetFeePerK();

    // check multiplication operator
    // check multiplying by zero
    feeRate = CFeeRate(1000);
    BOOST_CHECK(0 * feeRate == CFeeRate(0));
    BOOST_CHECK(feeRate * 0 == CFeeRate(0));
    // check multiplying by a positive integer
    BOOST_CHECK(3 * feeRate == CFeeRate(3000));
    BOOST_CHECK(feeRate * 3 == CFeeRate(3000));
    // check multiplying by a negative integer
    BOOST_CHECK(-3 * feeRate == CFeeRate(-3000));
    BOOST_CHECK(feeRate * -3 == CFeeRate(-3000));
    // check commutativity
    BOOST_CHECK(2 * feeRate == feeRate * 2);
    // check with large numbers
    int largeNumber = 1000000;
    BOOST_CHECK(largeNumber * feeRate == feeRate * largeNumber);
    // check boundary values
    int maxInt = std::numeric_limits<int>::max();
    feeRate = CFeeRate(maxInt);
    BOOST_CHECK(feeRate * 2 == CFeeRate(static_cast<int64_t>(maxInt) * 2));
    BOOST_CHECK(2 * feeRate == CFeeRate(static_cast<int64_t>(maxInt) * 2));
    // check with zero fee rate
    feeRate = CFeeRate(0);
    BOOST_CHECK(feeRate * 5 == CFeeRate(0));
    BOOST_CHECK(5 * feeRate == CFeeRate(0));
}

BOOST_AUTO_TEST_CASE(BinaryOperatorTest)
{
    CFeeRate a, b;
    a = CFeeRate(1);
    b = CFeeRate(2);
    BOOST_CHECK(a < b);
    BOOST_CHECK(b > a);
    BOOST_CHECK(a == a);
    BOOST_CHECK(a <= b);
    BOOST_CHECK(a <= a);
    BOOST_CHECK(b >= a);
    BOOST_CHECK(b >= b);
    // a should be 0.00000002 BTC/kvB now
    a += a;
    BOOST_CHECK(a == b);
}

BOOST_AUTO_TEST_CASE(ToStringTest)
{
    CFeeRate feeRate;
    feeRate = CFeeRate(1);
    BOOST_CHECK_EQUAL(feeRate.ToString(), "0.00000001 BTC/kvB");
    BOOST_CHECK_EQUAL(feeRate.ToString(FeeEstimateMode::BTC_KVB), "0.00000001 BTC/kvB");
    BOOST_CHECK_EQUAL(feeRate.ToString(FeeEstimateMode::SAT_VB), "0.001 sat/vB");
}


BOOST_AUTO_TEST_CASE(rtnc_amount_boundaries)
{
    static_assert(COIN == 100'000'000);
    static_assert(MAX_MONEY == 1'000'000'000'000'000'000LL);
    static_assert(MAX_MONEY <= std::numeric_limits<CAmount>::max() / 2);

    BOOST_CHECK(MoneyRange(21'000'001LL * COIN));
    BOOST_CHECK(MoneyRange(MAX_MONEY - 1));
    BOOST_CHECK(MoneyRange(MAX_MONEY));
    BOOST_CHECK(!MoneyRange(MAX_MONEY + 1));
    BOOST_CHECK(!MoneyRange(-1));
    BOOST_CHECK(!MoneyRange(std::numeric_limits<CAmount>::min()));
    BOOST_CHECK(!MoneyRange(std::numeric_limits<CAmount>::max()));
}

BOOST_AUTO_TEST_CASE(rtnc_transaction_amount_boundaries)
{
    const auto check = [](std::initializer_list<CAmount> amounts,
                          bool valid, const char* reason) {
        CMutableTransaction tx;
        tx.vin.resize(1);
        tx.vin[0].scriptSig = CScript{} << OP_0 << OP_0;
        for (const auto amount : amounts) {
            tx.vout.emplace_back(amount, CScript{} << OP_TRUE);
        }
        TxValidationState state;
        BOOST_CHECK_EQUAL(CheckTransaction(CTransaction{tx}, state), valid);
        BOOST_CHECK_EQUAL(state.GetRejectReason(), reason);
    };

    // Context-free checks only: these do not authorize coinbase issuance.
    check({21'000'000LL * COIN + 1}, true, "");
    check({21'000'000LL * COIN, 256}, true, "");
    check({MAX_MONEY}, true, "");
    check({MAX_MONEY - 1, 1}, true, "");
    check({MAX_MONEY / 2, MAX_MONEY / 2}, true, "");
    check({MAX_MONEY + 1}, false, "bad-txns-vout-toolarge");
    check({-1}, false, "bad-txns-vout-negative");
    check({MAX_MONEY, 1}, false, "bad-txns-txouttotal-toolarge");
    check({MAX_MONEY, MAX_MONEY}, false, "bad-txns-txouttotal-toolarge");
}

BOOST_AUTO_TEST_CASE(rtnc_large_amount_compression)
{
    // Reference values computed with unlimited-size integer arithmetic.
    const struct {
        uint64_t amount;
        uint64_t compressed;
    } vectors[] = {
        {0ULL, 0ULL},
        {1ULL, 1ULL},
        {100000000ULL, 9ULL},
        {2100000000000000ULL, 21000000ULL},
        {999999999999999990ULL, 899999999999999992ULL},
        {999999999999999999ULL, 8999999999999999991ULL},
        {1000000000000000000ULL, 10000000000ULL},
    };
    for (const auto& vector : vectors) {
        BOOST_CHECK_EQUAL(CompressAmount(vector.amount), vector.compressed);
        BOOST_CHECK_EQUAL(DecompressAmount(vector.compressed), vector.amount);
    }
    for (CAmount value = MAX_MONEY - 4096; value <= MAX_MONEY; ++value) {
        BOOST_CHECK_EQUAL(
            DecompressAmount(CompressAmount(static_cast<uint64_t>(value))),
            static_cast<uint64_t>(value));
    }
}

BOOST_AUTO_TEST_CASE(rtnc_large_fee_arithmetic)
{
    const CFeeRate rate{MAX_MONEY, 2'000'000'000};
    BOOST_CHECK_EQUAL(rate.GetFee(2'000'000'000), MAX_MONEY);
    BOOST_CHECK_EQUAL(rate.GetFeePerK(), 500'000'000'000LL);
    BOOST_CHECK(rate > CFeeRate(MAX_MONEY - 1, 2'000'000'000));
    BOOST_CHECK_EQUAL(CFeeRate(MAX_MONEY, 3).GetFee(1),
                      333'333'333'333'333'334LL);
    BOOST_CHECK_EQUAL(CFeeRate(MAX_MONEY - 1, 1000).GetFee(1),
                      1'000'000'000'000'000LL);
}


BOOST_AUTO_TEST_CASE(rtnc_primary_issuance_accounting)
{
    using Consensus::NextPrimaryIssuance;
    const CAmount parent = 100 * COIN;
    const CAmount subsidy = 50 * COIN;
    const CAmount fees = 3 * COIN;
    const CAmount reward = 53 * COIN;

    const auto next = NextPrimaryIssuance(parent, subsidy, fees, reward);
    BOOST_REQUIRE(next.has_value());
    BOOST_CHECK_EQUAL(*next, 150 * COIN);

    // Even a one-atomic-unit discrepancy is invalid.
    BOOST_CHECK(!NextPrimaryIssuance(parent, subsidy, fees, reward - 1));
    BOOST_CHECK(!NextPrimaryIssuance(parent, subsidy, fees, reward + 1));

    const auto final_unit = NextPrimaryIssuance(MAX_MONEY - 1, 1, 0, 1);
    BOOST_REQUIRE(final_unit.has_value());
    BOOST_CHECK_EQUAL(*final_unit, MAX_MONEY);
    BOOST_CHECK(!NextPrimaryIssuance(MAX_MONEY, 1, 0, 1));

    // Fee-only blocks do not increase primary issuance.
    const auto fee_only = NextPrimaryIssuance(MAX_MONEY, 0, COIN, COIN);
    BOOST_REQUIRE(fee_only.has_value());
    BOOST_CHECK_EQUAL(*fee_only, MAX_MONEY);

    BOOST_CHECK(!NextPrimaryIssuance(-1, 0, 0, 0));
    BOOST_CHECK(!NextPrimaryIssuance(MAX_MONEY + 1, 0, 0, 0));
    BOOST_CHECK(!NextPrimaryIssuance(0, -1, 0, 0));
    BOOST_CHECK(!NextPrimaryIssuance(0, 0, -1, 0));
    BOOST_CHECK(!NextPrimaryIssuance(0, 0, 0, -1));
    BOOST_CHECK(!NextPrimaryIssuance(0, 0, 0, MAX_MONEY + 1));
    BOOST_CHECK(!NextPrimaryIssuance(0, 1, MAX_MONEY, MAX_MONEY));
    BOOST_CHECK(!NextPrimaryIssuance(
        std::numeric_limits<CAmount>::max(), 1, 0, 1));
    BOOST_CHECK(!NextPrimaryIssuance(
        0, std::numeric_limits<CAmount>::max(), 0, 0));

    // Independent candidate branches derive from the same unchanged parent.
    const auto branch_a = NextPrimaryIssuance(parent, 20 * COIN, 0, 20 * COIN);
    const auto branch_b = NextPrimaryIssuance(parent, 40 * COIN, 0, 40 * COIN);
    BOOST_REQUIRE(branch_a.has_value());
    BOOST_REQUIRE(branch_b.has_value());
    BOOST_CHECK_EQUAL(*branch_a, 120 * COIN);
    BOOST_CHECK_EQUAL(*branch_b, 140 * COIN);
    BOOST_CHECK_EQUAL(parent, 100 * COIN);
}


BOOST_AUTO_TEST_CASE(rtnc_issuance_record_codec)
{
    const uint256 block{"0000000000000000000000000000000000000000000000000000000000000002"};
    const uint256 parent{"0000000000000000000000000000000000000000000000000000000000000001"};
    node::IssuanceRecord unknown;
    BOOST_CHECK(!unknown.IsValid());

    for (const auto& state : {Consensus::PrimaryMoneyState{0, 0},
                             Consensus::PrimaryMoneyState{1, 1},
                             Consensus::PrimaryMoneyState{Consensus::PRIMARY_ISSUANCE_LIMIT, MAX_MONEY}}) {
        const node::IssuanceRecord original{block, parent, state};
        DataStream encoded;
        encoded << original;
        node::IssuanceRecord decoded;
        encoded >> decoded;
        BOOST_CHECK(encoded.empty());
        BOOST_CHECK(decoded.Matches(block, parent));
        BOOST_CHECK_EQUAL(decoded.primary_issued, state.primary_issued);
        BOOST_CHECK_EQUAL(decoded.outstanding, state.outstanding);
        BOOST_CHECK(!decoded.Matches(parent, block));
    }

    // Construct malformed bytes independently of the validated serializer.
    const auto reject = [&](uint32_t version, CAmount primary, CAmount outstanding) {
        DataStream encoded;
        encoded << version << block << parent << primary << outstanding;
        node::IssuanceRecord decoded;
        BOOST_CHECK_THROW(encoded >> decoded, std::ios_base::failure);
    };
    reject(0, 0, 0);
    reject(1, 0, 0);
    reject(3, 0, 0);
    reject(2, -1, 0);
    reject(2, Consensus::PRIMARY_ISSUANCE_LIMIT + 1, 0);
    reject(2, std::numeric_limits<CAmount>::max(), 0);
    reject(2, 0, -1);
    reject(2, 0, MAX_MONEY + 1);
    reject(2, 0, std::numeric_limits<CAmount>::max());

    // Exact old version-1 encoding must not turn a missing counter into zero.
    DataStream legacy;
    legacy << uint32_t{1} << block << parent << CAmount{0};
    node::IssuanceRecord decoded;
    BOOST_CHECK_THROW(legacy >> decoded, std::ios_base::failure);
    DataStream truncated;
    truncated << uint32_t{2} << block << parent << CAmount{0};
    BOOST_CHECK_THROW(truncated >> decoded, std::ios_base::failure);

    const node::IssuanceRecord null_block{uint256{}, parent, {0, 0}};
    const node::IssuanceRecord self_parent{block, block, {0, 0}};
    BOOST_CHECK(!null_block.IsValid());
    BOOST_CHECK(!self_parent.IsValid());
}

BOOST_AUTO_TEST_SUITE_END()
