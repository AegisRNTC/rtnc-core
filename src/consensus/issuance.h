// Distributed under the MIT software license; see COPYING.
#ifndef RTNC_CONSENSUS_ISSUANCE_H
#define RTNC_CONSENSUS_ISSUANCE_H

#include <consensus/amount.h>
#include <optional>

namespace Consensus {

/**
 * Calculate the next cumulative primary issuance from validated parent state.
 * Fees are existing coins; only subsidy advances primary issuance.
 * This helper does not validate allocations, burns, recycled issuance,
 * outstanding supply, or the subsidy curve. It performs no state mutation.
 */
inline std::optional<CAmount> NextPrimaryIssuance(
    CAmount parent_primary, CAmount subsidy,
    CAmount fees, CAmount coinbase_total)
{
    if (!MoneyRange(parent_primary) || !MoneyRange(subsidy) ||
        !MoneyRange(fees) || !MoneyRange(coinbase_total)) {
        return std::nullopt;
    }

    // Subtraction-based bounds checks precede addition.
    if (subsidy > MAX_MONEY - parent_primary) return std::nullopt;
    if (fees > MAX_MONEY - subsidy) return std::nullopt;
    if (coinbase_total != subsidy + fees) return std::nullopt;

    return parent_primary + subsidy;
}

} // namespace Consensus
#endif // RTNC_CONSENSUS_ISSUANCE_H
