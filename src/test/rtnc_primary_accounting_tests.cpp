// Distributed under the MIT software license; see COPYING.
#include <consensus/rtnc_primary_accounting.h>

#include <boost/test/unit_test.hpp>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <optional>

BOOST_AUTO_TEST_SUITE(rtnc_primary_accounting_tests)

using Consensus::EvaluatePrimaryReward;
using Consensus::GetPrimaryRewardAllowance;
using Consensus::PrimaryMoneyState;

BOOST_AUTO_TEST_CASE(full_claim_and_parent_immutability)
{
    const PrimaryMoneyState parent{100 * COIN, 100 * COIN};
    const auto scheduled = Consensus::GetPrimaryBlockSubsidy(1);
    BOOST_REQUIRE(scheduled.has_value());
    const auto result = EvaluatePrimaryReward(parent, 1, 3 * COIN, *scheduled + 3 * COIN);
    BOOST_REQUIRE(result.has_value());
    BOOST_CHECK_EQUAL(result->claimed_subsidy, *scheduled);
    BOOST_CHECK_EQUAL(result->claimed_fees, 3 * COIN);
    BOOST_CHECK_EQUAL(result->unclaimed_fees, 0);
    BOOST_CHECK_EQUAL(result->next.primary_issued, parent.primary_issued + *scheduled);
    BOOST_CHECK_EQUAL(result->next.outstanding, parent.outstanding + *scheduled);
    BOOST_CHECK_EQUAL(parent.primary_issued, 100 * COIN);
    BOOST_CHECK_EQUAL(parent.outstanding, 100 * COIN);
}

BOOST_AUTO_TEST_CASE(underclaims_and_existing_fee_conservation)
{
    const PrimaryMoneyState parent{100 * COIN, 100 * COIN};
    const auto below_fees = EvaluatePrimaryReward(parent, 1, 3 * COIN, 2 * COIN);
    BOOST_REQUIRE(below_fees.has_value());
    BOOST_CHECK_EQUAL(below_fees->claimed_subsidy, 0);
    BOOST_CHECK_EQUAL(below_fees->claimed_fees, 2 * COIN);
    BOOST_CHECK_EQUAL(below_fees->unclaimed_fees, COIN);
    BOOST_CHECK_EQUAL(below_fees->next.primary_issued, 100 * COIN);
    BOOST_CHECK_EQUAL(below_fees->next.outstanding, 99 * COIN);

    const auto fees_only = EvaluatePrimaryReward(parent, 1, 3 * COIN, 3 * COIN);
    BOOST_REQUIRE(fees_only.has_value());
    BOOST_CHECK_EQUAL(fees_only->next.primary_issued, 100 * COIN);
    BOOST_CHECK_EQUAL(fees_only->next.outstanding, 100 * COIN);

    const auto partial = EvaluatePrimaryReward(parent, 1, 3 * COIN, 5 * COIN);
    BOOST_REQUIRE(partial.has_value());
    BOOST_CHECK_EQUAL(partial->claimed_subsidy, 2 * COIN);
    BOOST_CHECK_EQUAL(partial->next.primary_issued, 102 * COIN);
    BOOST_CHECK_EQUAL(partial->next.outstanding, 102 * COIN);

    const auto zero = EvaluatePrimaryReward(parent, 1, 3 * COIN, 0);
    BOOST_REQUIRE(zero.has_value());
    BOOST_CHECK_EQUAL(zero->next.primary_issued, 100 * COIN);
    BOOST_CHECK_EQUAL(zero->next.outstanding, 97 * COIN);
}

BOOST_AUTO_TEST_CASE(primary_budget_clipping_and_overclaims)
{
    const CAmount limit = Consensus::PRIMARY_ISSUANCE_LIMIT;
    const PrimaryMoneyState parent{limit - 1, limit - 1};
    const auto allowance = GetPrimaryRewardAllowance(parent, 1, COIN);
    BOOST_REQUIRE(allowance.has_value());
    BOOST_CHECK_EQUAL(allowance->subsidy, 1);
    BOOST_CHECK_EQUAL(allowance->coinbase_limit, COIN + 1);
    const auto last = EvaluatePrimaryReward(parent, 1, COIN, COIN + 1);
    BOOST_REQUIRE(last.has_value());
    BOOST_CHECK_EQUAL(last->next.primary_issued, limit);
    BOOST_CHECK_EQUAL(last->next.outstanding, limit);
    BOOST_CHECK(!EvaluatePrimaryReward(parent, 1, COIN, COIN + 2));
    const auto exhausted = GetPrimaryRewardAllowance(last->next, 2, COIN);
    BOOST_REQUIRE(exhausted.has_value());
    BOOST_CHECK_EQUAL(exhausted->subsidy, 0);
}

BOOST_AUTO_TEST_CASE(outstanding_cap_includes_all_holdings)
{
    // Numeric boundary fixtures, not claims about a reachable pre-launch history.
    // Maturity and reserve destinations cannot create exceptions to this total.
    const PrimaryMoneyState parent{Consensus::PRIMARY_ISSUANCE_LIMIT - COIN, MAX_MONEY - 1};
    const auto allowance = GetPrimaryRewardAllowance(parent, 1, 0);
    BOOST_REQUIRE(allowance.has_value());
    BOOST_CHECK_EQUAL(allowance->subsidy, 1);
    const auto final_unit = EvaluatePrimaryReward(parent, 1, 0, 1);
    BOOST_REQUIRE(final_unit.has_value());
    BOOST_CHECK_EQUAL(final_unit->next.outstanding, MAX_MONEY);
    BOOST_CHECK(!EvaluatePrimaryReward(parent, 1, 0, 2));

    const auto full = GetPrimaryRewardAllowance(final_unit->next, 2, COIN);
    BOOST_REQUIRE(full.has_value());
    BOOST_CHECK_EQUAL(full->subsidy, 0);
    const auto fees = EvaluatePrimaryReward(final_unit->next, 2, COIN, COIN);
    BOOST_REQUIRE(fees.has_value());
    BOOST_CHECK_EQUAL(fees->next.outstanding, MAX_MONEY);
    BOOST_CHECK(!EvaluatePrimaryReward(final_unit->next, 2, COIN, COIN + 1));
}

BOOST_AUTO_TEST_CASE(final_height_and_no_later_primary_recovery)
{
    const PrimaryMoneyState parent{100 * COIN, 100 * COIN};
    const auto final = EvaluatePrimaryReward(parent, Consensus::PRIMARY_END_HEIGHT, 0, 75'000'000);
    BOOST_REQUIRE(final.has_value());
    BOOST_CHECK_EQUAL(final->claimed_subsidy, 75'000'000);
    BOOST_CHECK(!EvaluatePrimaryReward(parent, Consensus::PRIMARY_END_HEIGHT, 0, 75'000'001));
    for (const auto height : {Consensus::PRIMARY_END_HEIGHT + 1,
                             std::numeric_limits<std::int64_t>::max()}) {
        const auto later = EvaluatePrimaryReward(parent, height, COIN, COIN);
        BOOST_REQUIRE(later.has_value());
        BOOST_CHECK_EQUAL(later->claimed_subsidy, 0);
        BOOST_CHECK_EQUAL(later->next.primary_issued, parent.primary_issued);
        BOOST_CHECK_EQUAL(later->next.outstanding, parent.outstanding);
        BOOST_CHECK(!EvaluatePrimaryReward(parent, height, COIN, COIN + 1));
    }
}

BOOST_AUTO_TEST_CASE(missing_invalid_and_impossible_inputs)
{
    const PrimaryMoneyState zero{};
    BOOST_CHECK(!EvaluatePrimaryReward(std::nullopt, 1, 0, 0));
    BOOST_CHECK(!EvaluatePrimaryReward(zero, 0, 0, 0));
    BOOST_CHECK(!EvaluatePrimaryReward(zero, -1, 0, 0));
    BOOST_CHECK(!EvaluatePrimaryReward(zero, std::numeric_limits<std::int64_t>::min(), 0, 0));
    BOOST_CHECK(!EvaluatePrimaryReward(zero, 1, -1, 0));
    BOOST_CHECK(!EvaluatePrimaryReward(zero, 1, 0, -1));
    BOOST_CHECK(!EvaluatePrimaryReward(zero, 1, 1, 0));
    BOOST_CHECK(!EvaluatePrimaryReward(zero, 1, MAX_MONEY + 1, 0));
    BOOST_CHECK(!EvaluatePrimaryReward(zero, 1, 0, MAX_MONEY + 1));
    BOOST_CHECK(!EvaluatePrimaryReward(PrimaryMoneyState{-1, 0}, 1, 0, 0));
    BOOST_CHECK(!EvaluatePrimaryReward(PrimaryMoneyState{0, -1}, 1, 0, 0));
    BOOST_CHECK(!EvaluatePrimaryReward(PrimaryMoneyState{Consensus::PRIMARY_ISSUANCE_LIMIT + 1, 0}, 1, 0, 0));
    BOOST_CHECK(!EvaluatePrimaryReward(PrimaryMoneyState{0, MAX_MONEY + 1}, 1, 0, 0));
    BOOST_CHECK(!EvaluatePrimaryReward(PrimaryMoneyState{std::numeric_limits<CAmount>::max(), 0}, 1, 0, 0));

    // Verified zero is usable for the first non-genesis block.
    const auto first = EvaluatePrimaryReward(zero, 1, 0, 1);
    BOOST_REQUIRE(first.has_value());
    BOOST_CHECK_EQUAL(first->next.primary_issued, 1);
    BOOST_CHECK_EQUAL(first->next.outstanding, 1);
}

BOOST_AUTO_TEST_CASE(large_fee_addition_is_bounded_before_evaluation)
{
    const CAmount primary = Consensus::PRIMARY_ISSUANCE_LIMIT;
    const PrimaryMoneyState parent{primary, MAX_MONEY};
    const auto result = EvaluatePrimaryReward(parent, 1, MAX_MONEY, MAX_MONEY);
    BOOST_REQUIRE(result.has_value());
    BOOST_CHECK_EQUAL(result->claimed_subsidy, 0);
    BOOST_CHECK_EQUAL(result->next.primary_issued, primary);
    BOOST_CHECK_EQUAL(result->next.outstanding, MAX_MONEY);
}

BOOST_AUTO_TEST_CASE(conservation_across_varied_full_and_partial_claims)
{
    // Deterministic numeric fixtures; the generator does not model a chain.
    std::uint64_t sequence{1};
    const auto next = [&sequence]() {
        sequence = sequence * 6364136223846793005ULL + 1442695040888963407ULL;
        return sequence;
    };
    for (int i = 0; i < 4096; ++i) {
        const CAmount primary = static_cast<CAmount>(next() % (Consensus::PRIMARY_ISSUANCE_LIMIT + 1));
        const CAmount outstanding = static_cast<CAmount>(next() % (primary + 1));
        const PrimaryMoneyState parent{primary, outstanding};
        const CAmount fees = static_cast<CAmount>(next() % (outstanding + 1));
        const auto height = static_cast<std::int64_t>(1 + next() % (Consensus::PRIMARY_END_HEIGHT + 10));
        const auto allowed = GetPrimaryRewardAllowance(parent, height, fees);
        BOOST_REQUIRE(allowed.has_value());
        const CAmount claimed = static_cast<CAmount>(next() % (allowed->coinbase_limit + 1));
        const auto result = EvaluatePrimaryReward(parent, height, fees, claimed);
        BOOST_REQUIRE(result.has_value());
        BOOST_CHECK_EQUAL(result->next.outstanding - parent.outstanding, claimed - fees);
        BOOST_CHECK_EQUAL(result->next.primary_issued - parent.primary_issued,
                          result->claimed_subsidy);
        BOOST_CHECK_EQUAL(result->claimed_subsidy + result->claimed_fees, claimed);
        BOOST_CHECK_EQUAL(result->claimed_fees + result->unclaimed_fees, fees);
        BOOST_CHECK(result->claimed_subsidy <= allowed->subsidy);
        BOOST_CHECK(Consensus::PrimaryMoneyRange(result->next));
        BOOST_CHECK(!EvaluatePrimaryReward(parent, height, fees, allowed->coinbase_limit + 1));
    }
}

BOOST_AUTO_TEST_SUITE_END()
