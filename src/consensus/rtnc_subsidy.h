// Distributed under the MIT software license; see COPYING.
#ifndef RTNC_CONSENSUS_SUBSIDY_H
#define RTNC_CONSENSUS_SUBSIDY_H

#include <consensus/amount.h>
#include <cstdint>
#include <optional>

namespace Consensus {

inline constexpr std::int64_t PRIMARY_END_HEIGHT{42'076'800};
inline constexpr CAmount PRIMARY_ISSUANCE_LIMIT{9'999'000'000LL * COIN};
inline constexpr CAmount FINAL_PRIMARY_SUBSIDY{75'000'000};

/** Scheduled primary subsidy, in atomic units, for an absolute block height.
 * Negative heights return nullopt; genesis and post-primary heights return zero.
 * This is an allowance, not a record of coins actually claimed by a miner.
 * Fees, reserves, residual issuance and outstanding-supply clipping are separate.
 * No active mining or validation call site is changed by adding this helper.
 */
std::optional<CAmount> GetPrimaryBlockSubsidy(std::int64_t height);

} // namespace Consensus
#endif // RTNC_CONSENSUS_SUBSIDY_H
