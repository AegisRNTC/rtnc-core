// Distributed under the MIT software license; see COPYING.
#ifndef RTNC_CONSENSUS_PRIMARY_ACCOUNTING_H
#define RTNC_CONSENSUS_PRIMARY_ACCOUNTING_H

#include <consensus/amount.h>
#include <consensus/rtnc_subsidy.h>

#include <algorithm>
#include <cstdint>
#include <optional>

namespace Consensus {

/** Numeric state only; valid ranges are not proof of validated ancestry.
 * The caller must supply verified state for this block's own parent.
 * Outstanding includes reserve holdings and immature miner rewards.
 */
struct PrimaryMoneyState {
    CAmount primary_issued{0};
    CAmount outstanding{0};
};

inline bool PrimaryMoneyRange(const PrimaryMoneyState& state)
{
    return MoneyRange(state.primary_issued) &&
        state.primary_issued <= PRIMARY_ISSUANCE_LIMIT && MoneyRange(state.outstanding);
}

struct PrimaryRewardAllowance {
    CAmount subsidy{0};
    CAmount coinbase_limit{0};
};

/** Primary component only: no reserve withdrawals or residual issuance.
 * Missing parent state is unknown and must never become a verified zero.
 * Genesis initialization is separate; this transition accepts heights >0.
 */
inline std::optional<PrimaryRewardAllowance> GetPrimaryRewardAllowance(
    const std::optional<PrimaryMoneyState>& verified_parent,
    std::int64_t height, CAmount fees)
{
    if (!verified_parent || !PrimaryMoneyRange(*verified_parent) ||
        height <= 0 || !MoneyRange(fees) || fees > verified_parent->outstanding) {
        return std::nullopt;
    }
    const auto scheduled = GetPrimaryBlockSubsidy(height);
    if (!scheduled) return std::nullopt;
    const auto& parent = *verified_parent;
    const CAmount subsidy = std::min({*scheduled,
        PRIMARY_ISSUANCE_LIMIT - parent.primary_issued,
        MAX_MONEY - parent.outstanding});
    // fees <= parent.outstanding and subsidy <= MAX_MONEY-parent.outstanding
    // prove that this addition is within MAX_MONEY before it is evaluated.
    return PrimaryRewardAllowance{subsidy, fees + subsidy};
}

struct PrimaryRewardTransition {
    PrimaryMoneyState next;
    CAmount allowed_subsidy{0};
    CAmount claimed_subsidy{0};
    CAmount claimed_fees{0};
    CAmount unclaimed_fees{0};
};

/** Evaluate without mutation. Fees are attributed first when underclaimed.
 * Fees omitted from the coinbase leave circulation; an unclaimed subsidy was
 * never issued. Unclaimed subsidies do not shift/restart the height schedule.
 * All coinbase output values count, regardless of maturity or destination.
 * Explicit recovery burns and reserve/residual support are separate rules.
 */
inline std::optional<PrimaryRewardTransition> EvaluatePrimaryReward(
    const std::optional<PrimaryMoneyState>& verified_parent,
    std::int64_t height, CAmount fees, CAmount coinbase_total)
{
    if (!MoneyRange(coinbase_total)) return std::nullopt;
    const auto allowance = GetPrimaryRewardAllowance(verified_parent, height, fees);
    if (!allowance || coinbase_total > allowance->coinbase_limit) return std::nullopt;

    const auto& parent = *verified_parent;
    const CAmount claimed_fees = std::min(fees, coinbase_total);
    const CAmount claimed_subsidy = coinbase_total - claimed_fees;
    const CAmount unclaimed_fees = fees - claimed_fees;
    // Bounds above prove both additions safe. Subtract omitted existing fees
    // before adding new coins; accepted parent holdings are otherwise intact.
    const PrimaryMoneyState next{
        parent.primary_issued + claimed_subsidy,
        (parent.outstanding - unclaimed_fees) + claimed_subsidy};
    if (!PrimaryMoneyRange(next)) return std::nullopt;
    return PrimaryRewardTransition{next, allowance->subsidy,
        claimed_subsidy, claimed_fees, unclaimed_fees};
}

} // namespace Consensus
#endif // RTNC_CONSENSUS_PRIMARY_ACCOUNTING_H
